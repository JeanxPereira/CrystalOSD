// The Browser's 3D icon microprogram on VU1, run as the console runs it: the DMA chains of the draw,
// the VIF1 codes they carry, the VU1 microprogram they load, and the GIF path-1 packets it kicks.
// HDD OSD 1.10U addresses first; ROM 2.30 in brackets (the program bytes are the same on both).
//
// The EE side (func_002567D0 0x002567D0 [0x0022C0D8]) sends three chains per icon, in this order:
//   func_0023A478 [0x00236AB8]  chain 0x002A5A40 [0x00274BC0]  REF the view-projection matrix B (VU 0..3)
//   func_0023A580 [0x00236BC0]  chain 0x002A5A60 [0x00274BE0]  REF the light colour (VU 8..11) and direction (VU 12..15) matrices
//   func_0023A7F8 [0x00236E38]  the slot chain at table[slot] (table 0x00426C84 [0x00392C54]): REF texture (DIRECTHL),
//                               REF program (MPG), REF slot block (UNPACK the world matrix A to VU 4..7, UNPACK the weights and
//                               the header float to VU 20..27, MSCAL 0, BASE, OFFSET), REF vertex packet (chunks of UNPACK, MSCNT), END
// with the DMA channel in chain mode and TTE set (CHCR 0x145), so the upper half of every tag is two VIF codes too.
//
// The microprogram (S shapes: 1 at 0x002A6B14 [0x00275C94], 2 at 0x002A6ED4, 4 at 0x002A7314, 6 at 0x002A7764, 8 at 0x002A7B44)
// is interpreted here instruction by instruction, not modelled by hand: every upper and lower instruction it contains is executed
// with the VU's arithmetic. Only the instructions the five programs contain are implemented; any other stops the run.
//
// VU arithmetic. A denormal operand reads as a signed zero, infinity and NaN read as the largest single; every FMAC result is cut
// toward zero with no denormals (ee-float.mjs add, sub, mul: the EE's operations). A multiply-add is the product cut, then the
// sum cut. FTOI0 and FTOI4 truncate toward zero and saturate. DIV is the quotient cut toward zero.
// Pipeline. An FMAC result is written four cycles after it issues and an instruction that reads it sooner waits; the MAC flags of
// an FMAC instruction reach FMAND four cycles after it issues, without waiting; Q is written seven cycles after DIV, without
// waiting. The registers and the data memory survive from one run to the next: the cull test of a chunk's first triangle reads the
// vertices of the chunk before. An integer branch reads a register the instruction before it wrote as it was before that instruction
// (the ALU result lands after the branch reads), except one FMAND wrote: IADDI vi10 then IBNE vi10 runs the loop n+1 times.
// Taint: the model records which memory words were written since the VU was created; a kicked packet is marked tainted when its run
// began from registers no completed run had written, or the run (or the one before it) read a word never written.
import { add, sub, mul, div, toInt, floatBits, asFloat, flushIn, MAX } from '../lib/ee-float.mjs';

const FMAC_LATENCY = 4;
const Q_LATENCY = 7;
const ACC = -1;

// The VU's reading of a register: a denormal is a signed zero, infinity and NaN are the largest single.
const operand = (bits) => {
  if ((bits & 0x7f800000) === 0x7f800000) return (bits >>> 31) === 1 ? -MAX : MAX;
  return flushIn(asFloat(bits));
};

// The lanes a dest field selects: bit 3 is x.
const lanesOf = (dest) => [0, 1, 2, 3].filter((k) => ((dest >>> (3 - k)) & 1) === 1);

// ---- upper instructions -------------------------------------------------------------------------------------------------

const FAMILY = ['ADD', 'SUB', 'MADD', 'MSUB', 'MAX', 'MINI', 'MUL'];

export function decodeUpper(word) {
  const dest = (word >>> 21) & 15, ft = (word >>> 16) & 31, fs = (word >>> 11) & 31, fd = (word >>> 6) & 31, op = word & 63;
  const base = { dest, ft, fs, immediate: (word >>> 31) === 1, end: ((word >>> 30) & 1) === 1 };
  if (op < 0x1c) return { ...base, kind: 'fmac', fn: FAMILY[op >> 2], second: 'lane', lane: op & 3, target: fd };
  if (op === 0x1c) return { ...base, kind: 'fmac', fn: 'MUL', second: 'q', target: fd };
  if (op === 0x1f) return { ...base, kind: 'fmac', fn: 'MINI', second: 'i', target: fd };
  if (op === 0x2a) return { ...base, kind: 'fmac', fn: 'MUL', second: 'vf', target: fd };
  if (op === 0x2c) return { ...base, kind: 'fmac', fn: 'SUB', second: 'vf', target: fd };
  if (op === 0x2e) return { ...base, kind: 'opmsub', target: fd };
  if (op < 0x3c) throw new Error(`upper op 0x${op.toString(16)} is not in the icon programs`);
  const ext = (fd << 2) | (word & 3);
  if (ext >= 0x08 && ext < 0x0c) return { ...base, kind: 'fmac', fn: 'MADD', second: 'lane', lane: ext & 3, target: ACC };
  if (ext >= 0x18 && ext < 0x1c) return { ...base, kind: 'fmac', fn: 'MUL', second: 'lane', lane: ext & 3, target: ACC };
  if (ext === 0x14) return { ...base, kind: 'ftoi', scale: 1, target: ft };
  if (ext === 0x15) return { ...base, kind: 'ftoi', scale: 16, target: ft };
  if (ext === 0x2e) return { ...base, kind: 'opmula', target: ACC };
  if (ext === 0x2f) return { ...base, kind: 'nop' };
  throw new Error(`upper ext 0x${ext.toString(16)} is not in the icon programs`);
}

// ---- lower instructions -------------------------------------------------------------------------------------------------

export function decodeLower(word, pc) {
  const op = word >>> 25;
  const dest = (word >>> 21) & 15, ft = (word >>> 16) & 31, fs = (word >>> 11) & 31, fd = (word >>> 6) & 31;
  const imm11 = ((word & 0x7ff) << 21) >> 21;
  const imm15 = ((word >>> 10) & 0x7800) | (word & 0x7ff);
  const base = { dest, ft, fs, fd, imm11, imm15, target: pc + 1 + imm11 };
  switch (op) {
    case 0x00: return { ...base, name: 'LQ' };
    case 0x01: return { ...base, name: 'SQ' };
    case 0x05: return { ...base, name: 'ISW' };
    case 0x08: return { ...base, name: 'IADDIU' };
    case 0x1a: return { ...base, name: 'FMAND', mask: ((word >>> 10) & 0x800) | (word & 0x7ff) };
    case 0x20: return { ...base, name: 'B' };
    case 0x21: return { ...base, name: 'BAL' };
    case 0x24: return { ...base, name: 'JR' };
    case 0x29: return { ...base, name: 'IBNE' };
    case 0x40: break;
    default: throw new Error(`lower op 0x${op.toString(16)} is not in the icon programs`);
  }
  const low = word & 63;
  if (low === 0x32) return { ...base, name: 'IADDI', imm5: (fd << 27) >> 27 };
  if (low === 0x34) return { ...base, name: 'IAND' };
  if (low < 0x3c) throw new Error(`lower function 0x${low.toString(16)} is not in the icon programs`);
  const ext = (fd << 2) | (word & 3);
  const fsf = (word >>> 21) & 3, ftf = (word >>> 23) & 3;
  switch (ext) {
    case 0x30: return { ...base, name: 'MOVE' };
    case 0x34: return { ...base, name: 'LQI' };
    case 0x35: return { ...base, name: 'SQI' };
    case 0x38: return { ...base, name: 'DIV', fsf, ftf };
    case 0x3e: return { ...base, name: 'ILWR' };
    case 0x68: return { ...base, name: 'XTOP' };
    case 0x6c: return { ...base, name: 'XGKICK' };
    default: throw new Error(`lower ext 0x${ext.toString(16)} is not in the icon programs`);
  }
}

// ---- the VU ---------------------------------------------------------------------------------------------------------------

export class Vu1 {
  /** `junk` fills the registers and the data memory with values the run cannot know before the capture began. */
  constructor(junk = 0) {
    this.vf = new Uint32Array(128);
    this.acc = new Uint32Array(4);
    this.vi = new Array(16).fill(0);
    this.memory = new Uint32Array(4096);
    this.low = new Uint32Array(2048);
    this.high = new Uint32Array(2048);
    this.decoded = new Array(2048).fill(null);
    this.q = 0;
    this.i = 0;
    this.pending = null;
    this.macQueue = [];
    this.mac = 0;
    this.ready = new Array(32).fill(0);
    this.cycle = 0;
    this.tpc = 0;
    this.top = 0;
    this.kicks = [];
    this.written = null;
    this.writtenBefore = null;
    this.valid = new Uint8Array(4096);
    this.taint = true;
    this.unwrittenRead = false;
    this.kickedInRun = false;
    if (junk !== 0) {
      let seed = junk;
      // Any sign, any exponent from 2^-8 to 2^23: the registers the capture does not hold may hold what the console computed, of any size.
      const next = () => {
        seed ^= seed << 13; seed >>>= 0; seed ^= seed >>> 17; seed ^= seed << 5; seed >>>= 0;
        return (seed & 0x807fffff) | ((((seed >>> 23) & 31) + 119) << 23);
      };
      for (let k = 0; k < this.vf.length; k++) this.vf[k] = next();
      for (let k = 0; k < 4; k++) this.acc[k] = next();
      for (let k = 1; k < 16; k++) this.vi[k] = next() & 0xffff;
      for (let k = 0; k < this.memory.length; k++) this.memory[k] = next();
      this.q = next();
    }
    this.vf.set([0, 0, 0, 0x3f800000], 0);
  }

  loadProgram(address, words) {
    for (let k = 0; k < words.length / 2; k++) {
      this.low[(address + k) & 2047] = words[2 * k];
      this.high[(address + k) & 2047] = words[2 * k + 1];
      this.decoded[(address + k) & 2047] = null;
    }
  }

  writeMemory(address, lane, bits) { this.valid[((address & 1023) << 2) + lane] = 1; this.memory[((address & 1023) << 2) + lane] = bits; }
  readMemory(address, lane) {
    if (this.valid[((address & 1023) << 2) + lane] === 0) this.unwrittenRead = true;
    return this.memory[((address & 1023) << 2) + lane];
  }

  // The registers an instruction reads, to wait for the results in flight.
  static sources(upper, lower) {
    const list = [];
    if (upper.kind === 'fmac') list.push(upper.fs, ...(upper.second === 'lane' || upper.second === 'vf' ? [upper.ft] : []));
    else if (upper.kind === 'ftoi') list.push(upper.fs);
    else if (upper.kind === 'opmsub' || upper.kind === 'opmula') list.push(upper.fs, upper.ft);
    if (lower !== null && (lower.name === 'SQ' || lower.name === 'SQI' || lower.name === 'MOVE')) list.push(lower.fs);
    if (lower !== null && lower.name === 'DIV') list.push(lower.fs, lower.ft);
    return list;
  }

  macNow() {
    while (this.macQueue.length > 0 && this.macQueue[0].at <= this.cycle) this.mac = this.macQueue.shift().value;
    return this.mac;
  }

  qNow() {
    if (this.pending !== null && this.pending.at <= this.cycle) { this.q = this.pending.value; this.pending = null; }
    return this.q;
  }

  /** Run from `pc` to the end bit and the instruction after it; `top` is what XTOP reads. */
  run(pc, top) {
    this.top = top;
    this.unwrittenRead = false;
    this.kickedInRun = false;
    // The VIF starts a program when the one before has finished: everything in flight has landed.
    this.ready.fill(0);
    this.cycle = 0;
    if (this.macQueue.length > 0) this.mac = this.macQueue[this.macQueue.length - 1].value;
    this.macQueue = [];
    if (this.pending !== null) { this.q = this.pending.value; this.pending = null; }
    let delay = null, tail = -1;
    for (let guard = 0; guard < 50000; guard++) {
      if (this.decoded[pc] === null) {
        const upper = decodeUpper(this.high[pc]);
        this.decoded[pc] = { upper, lower: upper.immediate ? null : decodeLower(this.low[pc], pc), immediate: this.low[pc] };
      }
      const pair = this.decoded[pc];
      for (const reg of Vu1.sources(pair.upper, pair.lower)) if (this.ready[reg] > this.cycle) this.cycle = this.ready[reg];
      this.writtenBefore = this.written;
      this.written = null;
      const written = this.executeUpper(pair.upper);
      let branch = null;
      if (pair.upper.immediate) this.i = pair.immediate;
      else branch = this.executeLower(pair.lower, pc);
      this.commit(pair.upper, written);
      this.cycle += 1;
      let next = pc + 1;
      if (delay !== null) { next = delay; delay = null; }
      if (branch !== null) delay = branch;
      if (tail === 1) {
        this.tpc = next;
        if (this.kickedInRun) this.taint = this.unwrittenRead;
        return;
      }
      if (pair.upper.end) tail = 1;
      pc = next;
    }
    throw new Error('the microprogram does not end');
  }

  // Upper: what an instruction computes, from the registers as they are now; `commit` writes it.
  executeUpper(u) {
    if (u.kind === 'nop') return null;
    const vf = this.vf;
    const lanes = lanesOf(u.dest);
    const a = (k) => operand(vf[u.fs * 4 + k]);
    const second = (k) => operand(vf[u.ft * 4 + k]);
    const out = [];
    if (u.kind === 'ftoi') {
      for (const k of lanes) out.push([k, toInt(mul(a(k), u.scale)) >>> 0]);
      return { out, flags: false };
    }
    if (u.kind === 'fmac') {
      const b = (k) => (u.second === 'vf' ? second(k) : u.second === 'lane' ? second(u.lane) : u.second === 'q' ? operand(this.qNow()) : operand(this.i));
      for (const k of lanes) {
        const x = a(k), y = b(k), accumulated = operand(this.acc[k]);
        let r;
        switch (u.fn) {
          case 'SUB': r = sub(x, y); break;
          case 'MUL': r = mul(x, y); break;
          case 'MADD': r = add(accumulated, mul(x, y)); break;
          case 'MAX': r = x > y ? x : y; break;
          case 'MINI': r = x < y ? x : y; break;
          default: throw new Error(u.fn);
        }
        out.push([k, floatBits(r)]);
      }
      return { out, flags: true };
    }
    // OPMULA / OPMSUB: the cross product, lanes x y z.
    const product = [mul(a(1), second(2)), mul(a(2), second(0)), mul(a(0), second(1))];
    for (const k of lanes.filter((lane) => lane < 3)) out.push([k, floatBits(u.kind === 'opmula' ? product[k] : sub(operand(this.acc[k]), product[k]))]);
    return { out, flags: true };
  }

  commit(u, written) {
    if (written === null) return;
    let mac = 0;
    for (const [k, bits] of written.out) {
      if (written.flags) {
        if ((bits & 0x7fffffff) === 0) mac |= 1 << (3 - k);
        if ((bits >>> 31) === 1) mac |= 1 << (7 - k);
      }
      if (u.target === ACC) this.acc[k] = bits;
      else if (u.target !== 0) this.vf[u.target * 4 + k] = bits;
    }
    if (u.target !== ACC) this.ready[u.target] = this.cycle + FMAC_LATENCY;
    if (written.flags) this.macQueue.push({ at: this.cycle + FMAC_LATENCY, value: mac });
  }

  load(l, reg, address) {
    for (const k of lanesOf(l.dest)) this.vf[reg * 4 + k] = this.readMemory(address, k);
    this.ready[reg] = this.cycle + 1;
  }

  store(l, reg, address) {
    for (const k of lanesOf(l.dest)) this.writeMemory(address, k, this.vf[reg * 4 + k]);
  }

  // Lower: the branch target when the instruction branches.
  executeLower(l, pc) {
    const vi = this.vi;
    const set = (reg, value, flags = false) => {
      if (reg === 0) return;
      this.written = { reg, old: vi[reg], flags };
      vi[reg] = value & 0xffff;
    };
    // A branch reads an integer register as it was before the instruction right before it wrote it (the ALU result lands the cycle
    // after the branch reads), except a register FMAND wrote.
    const branchRead = (reg) => (this.writtenBefore !== null && this.writtenBefore.reg === reg && !this.writtenBefore.flags ? this.writtenBefore.old : vi[reg]);
    switch (l.name) {
      case 'LQ': this.load(l, l.ft, vi[l.fs] + l.imm11); return null;
      case 'SQ': this.store(l, l.fs, vi[l.ft] + l.imm11); return null;
      case 'LQI': { const address = vi[l.fs]; set(l.fs, address + 1); this.load(l, l.ft, address); return null; }
      case 'SQI': { const address = vi[l.ft]; set(l.ft, address + 1); this.store(l, l.fs, address); return null; }
      case 'ISW': for (const k of lanesOf(l.dest)) this.writeMemory(vi[l.fs] + l.imm11, k, vi[l.ft]); return null;
      case 'ILWR': for (const k of lanesOf(l.dest)) set(l.ft, this.readMemory(vi[l.fs], k)); return null;
      case 'IADDIU': set(l.ft, vi[l.fs] + l.imm15); return null;
      case 'IADDI': set(l.ft, vi[l.fs] + l.imm5); return null;
      case 'IAND': set(l.fd, vi[l.fs] & vi[l.ft]); return null;
      case 'FMAND':
        if ((l.mask & 0xff00) !== 0) throw new Error('FMAND tests the overflow or underflow flags, which are not modelled');
        set(l.ft, this.macNow() & vi[l.fs], true);
        return null;
      case 'MOVE':
        for (const k of lanesOf(l.dest)) this.vf[l.ft * 4 + k] = this.vf[l.fs * 4 + k];
        this.ready[l.ft] = this.cycle + 1;
        return null;
      case 'DIV':
        this.pending = { at: this.cycle + Q_LATENCY, value: floatBits(div(operand(this.vf[l.fs * 4 + l.fsf]), operand(this.vf[l.ft * 4 + l.ftf]))) };
        return null;
      case 'XTOP': set(l.ft, this.top); return null;
      case 'XGKICK': this.kick(vi[l.fs]); return null;
      case 'B': return l.target;
      case 'BAL': set(l.ft, pc + 2); return l.target;
      case 'JR': return vi[l.fs];
      case 'IBNE': return branchRead(l.ft) !== branchRead(l.fs) ? l.target : null;
      default: throw new Error(l.name);
    }
  }

  /** XGKICK: the GIF packet that starts at a quadword of VU memory, up to the end of its last tag. */
  kick(address) {
    const words = [];
    let at = address & 1023;
    for (let guard = 0; guard < 1024; guard++) {
      const w0 = this.readMemory(at, 0), w1 = this.readMemory(at, 1);
      const loops = w0 & 0x7fff, end = (w0 >>> 15) & 1, flag = (w1 >>> 26) & 3, registers = (w1 >>> 28) || 16;
      const data = flag === 0 ? loops * registers : flag === 1 ? Math.ceil((loops * registers) / 2) : loops;
      for (let k = 0; k < (1 + data) * 4; k++) words.push(this.memory[((at & 1023) << 2) + k]);
      at += 1 + data;
      if (end === 1) break;
    }
    const packet = Uint32Array.from(words);
    packet.tainted = this.taint || this.unwrittenRead;
    this.kickedInRun = true;
    this.kicks.push(packet);
  }
}

// ---- VIF1 and the DMA chains -----------------------------------------------------------------------------------------------

export class Vif1 {
  constructor(vu) {
    this.vu = vu;
    this.base = 0;
    this.offset = 0;
    this.tops = 0;
    this.flip = 0;
    this.cl = 0;
    this.wl = 0;
  }

  /** The words the DMA channel (chain mode, TTE) puts on the VIF1 bus: each tag's upper half, then its data. */
  static words(read, tadr) {
    const words = [];
    for (let guard = 0; guard < 64; guard++) {
      const tag = read(tadr, 16);
      const count = tag.readUInt32LE(0) & 0xffff, id = (tag.readUInt32LE(0) >>> 28) & 7, address = tag.readUInt32LE(4);
      words.push(tag.readUInt32LE(8), tag.readUInt32LE(12));
      if (count > 0) {
        const data = read(address, count * 16);
        for (let k = 0; k < count * 4; k++) words.push(data.readUInt32LE(k * 4));
      }
      if (id === 7) return words;
      if (id !== 3) throw new Error(`DMA tag id ${id} is not in the icon chains`);
      tadr += 16;
    }
    throw new Error('the chain does not end');
  }

  // MSCAL and MSCNT: TOP takes the buffer the unpacks filled, TOPS moves to the other one.
  start(pc) {
    const top = this.tops;
    this.tops = this.flip === 0 ? this.base + this.offset : this.base;
    this.flip ^= 1;
    this.vu.run(pc, top);
  }

  /** Feed the words of a chain through VIF1. */
  feed(words) {
    const vu = this.vu;
    for (let at = 0; at < words.length; at++) {
      const code = words[at], command = (code >>> 24) & 0x7f, number = (code >>> 16) & 0xff, immediate = code & 0xffff;
      if (command === 0x00 || command === 0x10 || command === 0x11) continue;
      if (command === 0x01) { this.cl = immediate & 0xff; this.wl = immediate >>> 8; continue; }
      if (command === 0x02) { this.offset = immediate & 0x3ff; this.flip = 0; this.tops = this.base; continue; }
      if (command === 0x03) { this.base = immediate & 0x3ff; continue; }
      if (command === 0x14) { this.start(immediate); continue; }
      if (command === 0x17) { this.start(vu.tpc); continue; }
      if (command === 0x4a) {
        const count = number === 0 ? 256 : number;
        vu.loadProgram(immediate, words.slice(at + 1, at + 1 + count * 2));
        at += count * 2;
        continue;
      }
      if (command === 0x51) { at += (immediate === 0 ? 65536 : immediate) * 4; continue; }
      if ((command & 0x60) === 0x60) {
        // UNPACK V4-32 into VU data memory, one quadword per write cycle (cl == wl); FLG adds TOPS.
        if ((command & 0x1f) !== 0x0c || this.cl !== this.wl) throw new Error(`UNPACK 0x${command.toString(16)} cl ${this.cl} wl ${this.wl} is not in the icon chains`);
        const address = (immediate & 0x3ff) + ((immediate & 0x8000) !== 0 ? this.tops : 0);
        const count = number === 0 ? 256 : number;
        for (let k = 0; k < count * 4; k++) vu.writeMemory(address + (k >> 2), k & 3, words[at + 1 + k]);
        at += count * 4;
        continue;
      }
      throw new Error(`VIF code 0x${code.toString(16)} is not in the icon chains`);
    }
  }

  chain(read, tadr) { this.feed(Vif1.words(read, tadr)); }
}
