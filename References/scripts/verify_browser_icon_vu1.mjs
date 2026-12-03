// The Browser's 3D icons on VU1: the GIF path-1 packets of every icon draw, recomputed bit for bit from what the EE had in memory
// when it started the draw, by running the microprogram instruction by instruction (../model/browser_icon_vu1.mjs).
//
// The draw (func_002567D0 HDD OSD 1.10U 0x002567D0, ROM 2.30 0x0022C0D8) sends three DMA chains: the view-projection matrix B
// (func_0023A478 0x0023A478 [0x00236AB8], chain 0x002A5A40 [0x00274BC0]), the light matrices (func_0023A580 0x0023A580
// [0x00236BC0], chain 0x002A5A60 [0x00274BE0]) and the slot chain (func_0023A7F8 0x0023A7F8 [0x00236E38]: texture, program, slot
// block, vertex packet). The verifier probes the slot kick, rebuilds the three chains from the memory the probe holds (the
// vertex packet and the texture from the load of the slot, func_0023B08C 0x0023B08C [0x00237680]), feeds them through VIF1 into
// VU1 and compares the packets the microprogram kicks with the PATH1 packets the capture holds after the kick:
//   header qword (NLOOP, EOP, PRE, PRIM, FLG, NREG, REGS), then per vertex ST, RGBAQ and XYZF2 (its w word is 15 or, with the
//   ADC bit, 0x8000), every 32-bit word.
// VU1 keeps its registers and its data memory from one chunk and one draw to the next; the model carries them. The capture begins in
// the middle of the console's run and holds the vertex packets of only some draws (a draw whose packet is not probed loses the state:
// it is marked and the next run starts from unknown registers). The cull of a chunk's first two vertices (ADC words 15 and 27 of the
// chunk) reads the window of the vertices before them, and the last iteration of a chunk reads one vertex past its end (the loop runs
// n+1 times: IADDI vi10 is read by IBNE as it was before). That vertex is VU memory the capture never wrote until a larger chunk
// has been uploaded. The run is done from 24 different junk states; the model marks a packet "tainted" when its run began from
// registers never written in the capture or read VU memory never written in it. A word of a tainted packet on which the junk
// states disagree, and that is one of those two ADC words, is not compared (it is counted); any other disagreement, and any
// disagreement in an untainted packet, is a failure.
//
// node verify_browser_icon_vu1.mjs <trace.jsonl>     (CLOCK_BUILD=hdd|rom)
import { readTraceFor, pick, range, pc, BUILD_NAME } from '../lib/index.mjs';
import { Vu1, Vif1 } from '../model/browser_icon_vu1.mjs';

const A = pick({
  rom: {
    kick: 0x00236e38, load: 0x00237680, light: 0x00236d34,
    chainB: 0x00274bc0, chainLight: 0x00274be0, desc: 0x00274c00, table: 0x00392c54,
    slotBlocks: 0x00277230, matrixB: 0x002770b0, lights: 0x00277100, programs: 0x00275c90,
    loadRanges: [[0x0040e780, 0x8], [0x0040e7d0, 0x8], [0x0038ae84, 0xb0], [0x0038af34, 0x7d20], [0x00392c54, 0xb0], [0x00274c00, 0xdc0], [0x00277280, 0x2680], [0x0029b380, 0x28],
      [0x00bdc000, 0x10000], [0x00bec000, 0xd000], [0x00c24000, 0x10000], [0x00c34000, 0xd000], [0x00c6c000, 0x10000], [0x00c7c000, 0xd000], [0x00cb4000, 0x10000], [0x00cc4000, 0xd000],
      [0x00a50000, 0x8050], [0x00a59000, 0x8050], [0x00a62000, 0x8050], [0x00a6b000, 0x8050]],
    lightRanges: [[0x00277108, 0x40], [0x00277150, 0x40]],
    windowRanges: [[0x00bdc000, 0x9000], [0x00c24000, 0x9000], [0x00c6c000, 0x9000], [0x00cb4000, 0x9000], [0x00a50000, 0x8050], [0x00a59000, 0x8050], [0x00a62000, 0x8050], [0x00a6b000, 0x8050]],
    window: [9, 11],
    names: { 0x275c90: 1, 0x276050: 2, 0x276490: 4, 0x2768e0: 6, 0x276cc0: 8 },
  },
  hdd: {
    kick: 0x0023a7f8, load: 0x0023b08c, light: 0x0023a6f4,
    chainB: 0x002a5a40, chainLight: 0x002a5a60, desc: 0x002a5a80, table: 0x00426c84,
    slotBlocks: 0x002a80b0, matrixB: 0x002a7f30, lights: 0x002a7f80, programs: 0x002a6b10,
    loadRanges: [[0x004da130, 0x8], [0x0041eeb4, 0xb0], [0x0041ef64, 0x7d20], [0x00426c84, 0xb0], [0x002a5a80, 0xdc0], [0x002a8100, 0x2680], [0x002ba120, 0x28], [0x00426d40, 0x580],
      [0x00b5c000, 0x10000], [0x00b6c000, 0xd000], [0x00ba4000, 0x10000], [0x00bb4000, 0xd000], [0x00bec000, 0x10000], [0x00bfc000, 0xd000], [0x00c34000, 0x10000], [0x00c44000, 0xd000],
      [0x009d0000, 0x8050], [0x009d9000, 0x8050], [0x009e2000, 0x8050], [0x009eb000, 0x8050]],
    lightRanges: [[0x002a7f88, 0x40], [0x002a7fd0, 0x40]],
    windowRanges: [[0x00b5c000, 0x9000], [0x00ba4000, 0x9000], [0x00bec000, 0x9000], [0x00c34000, 0x9000], [0x009d0000, 0x8050], [0x009d9000, 0x8050], [0x009e2000, 0x8050], [0x009eb000, 0x8050]],
    window: [5, 7],
    names: { 0x2a6b10: 1, 0x2a6ed0: 2, 0x2a7310: 4, 0x2a7760: 6, 0x2a7b40: 8 },
  },
});
const SLOT_CHAIN = 0x50;
const KICK_RANGES = [[A.chainB, 0x40], [A.desc, 0xdc0], [A.slotBlocks, 0x2680], [A.matrixB, 0x50], [A.lights, 0x90], [A.programs, 0x1410]];
const rangesOf = (list) => list.map(([address, length]) => range(address, length));
export const PROBES = [
  { pc: pc(A.load), ranges: rangesOf(A.loadRanges) },
  { pc: pc(A.light), ranges: rangesOf(A.lightRanges) },
  { pc: pc(A.kick), ranges: rangesOf(KICK_RANGES) },
  // The vertex packets and textures at the kick itself, for the captures that did not probe the load.
  { pc: pc(A.kick), ranges: rangesOf(A.windowRanges), fromFrame: A.window[0], untilFrame: A.window[1] },
];
const KICK_SLOT_REGISTER = 4;
// The states VU1 may have been in before the capture began.
// Every state is run for the draws that follow the start of the capture (or a draw that cannot run); the first state runs them all.
const JUNK = Array.from({ length: 24 }, (_, k) => 0x1234567 + k * 7919);
const UNKNOWN_DRAWS = 6;
// The word index of the ADC bit (the w word of XYZF2) of a chunk's first vertex: qword 3, lane 3; the second vertex is three qwords on.
const ADC_FIRST = 15;

/** What the EE held at a probe: the bytes of its ranges, found by address. */
class Image {
  constructor() { this.parts = []; }
  add(list, record) {
    list.forEach(([address, length], k) => { if (record.mem[k].bytes) this.parts.push({ address, bytes: record.mem[k].bytes, length }); });
  }
  /** A copy with one 32-bit word replaced (a stimulus for the positive controls). */
  with(address, change) {
    const copy = new Image();
    copy.parts = this.parts.map((part) => ({ ...part, bytes: Buffer.from(part.bytes) }));
    const part = copy.parts.findLast((candidate) => address >= candidate.address && address + 4 <= candidate.address + candidate.length);
    const at = address - part.address;
    part.bytes.writeUInt32LE(change(part.bytes.readUInt32LE(at)) >>> 0, at);
    return copy;
  }
  read(address, length) {
    const part = this.parts.findLast((candidate) => address >= candidate.address && address + length <= candidate.address + candidate.length);
    if (!part) throw new Error(`0x${address.toString(16)}:0x${length.toString(16)} is in no probe range`);
    return part.bytes.subarray(address - part.address, address - part.address + length);
  }
  word(address) { return this.read(address, 4).readUInt32LE(0); }
}

/**
 * The draws of a capture: each slot kick with the image the EE held (the last load before it, the kick's own ranges, the vertex
 * packet and texture ranges taken at the kick when the capture has them) and its place. A draw whose vertex packet is in none of
 * them cannot be recomputed: it is kept for its place and marked.
 */
export function draws(trace) {
  const result = [];
  let load = null;
  for (const record of trace.probes) {
    if (record.pc === A.load) load = record;
    if (record.pc !== A.kick) continue;
    if (record.mem.length === A.windowRanges.length) {
      const last = result[result.length - 1];
      if (last === undefined || last.at !== record.at) throw new Error(`frame ${record.frame}: a vertex packet record with no kick`);
      // What the load left in the buffers is what the kick finds there, wherever both were probed.
      for (const [k, [address, length]] of A.windowRanges.entries()) {
        const now = record.mem[k].bytes;
        const before = last.image.parts.findLast((part) => address >= part.address && address + length <= part.address + part.length);
        if (now && before && !before.bytes.subarray(address - before.address, address - before.address + length).equals(now)) throw new Error(`frame ${record.frame}: the memory at 0x${address.toString(16)} changed between the load and the kick`);
      }
      last.image.add(A.windowRanges, record);
      last.window = true;
      continue;
    }
    const image = new Image();
    if (load !== null) image.add(A.loadRanges, load);
    image.add(KICK_RANGES, record);
    result.push({ image, slot: Number(record.gpr[KICK_SLOT_REGISTER]), at: record.at, frame: record.frame, window: false, loaded: load !== null, light: trace.probes.some((other) => other.pc === A.light && other.at < record.at) });
  }
  for (const draw of result) {
    // Where the slot chain starts: table[slot] when the load was probed, else the slot's descriptor (the table holds those).
    const start = A.desc + draw.slot * SLOT_CHAIN;
    if (draw.loaded && draw.image.word(A.table + 4 * draw.slot) !== start) throw new Error(`frame ${draw.frame}: slot ${draw.slot} starts at 0x${draw.image.word(A.table + 4 * draw.slot).toString(16)}, not at its descriptor`);
    draw.start = start;
    try { Vif1.words((address, length) => draw.image.read(address, length), start); } catch (error) { draw.skip = error.message; }
  }
  return result;
}

/** Run every draw through VU1 from a given junk state: the packets each kick sent, as 32-bit words. A draw that cannot run loses VU1's state. */
export function simulate(list, junk, all = true) {
  let vu = new Vu1(junk), vif = new Vif1(vu), since = 0;
  return list.map((draw, k) => {
    if (draw.skip !== undefined) { vu = new Vu1(junk + k + 1); vif = new Vif1(vu); since = 0; return []; }
    since += 1;
    if (!all && since > UNKNOWN_DRAWS) return undefined;
    const read = (address, length) => draw.image.read(address, length);
    vif.chain(read, A.chainB);
    vif.chain(read, A.chainLight);
    vif.chain(read, draw.start);
    return vu.kicks.splice(0);
  });
}

/** The packets the capture holds after each kick, up to the next kick. */
export function sentAfter(trace, list) {
  return list.map((draw, k) => trace.packets.slice(draw.at, k + 1 < list.length ? list[k + 1].at : trace.packets.length).filter((packet) => packet.path === 1));
}

/** Compare the model's packets with the capture's. A word the two junk runs disagree on is not compared. */
export function compare(list, runs, sent, report) {
  const first = runs[0];
  const total = { draws: list.length, skipped: 0, chunks: 0, equal: 0, words: 0, unknown: 0, vertices: 0, culled: 0, byProgram: new Map() };
  list.forEach((draw, k) => {
    if (draw.skip !== undefined) { total.skipped += 1; return; }
    const microprogram = draw.image.word(A.desc + draw.slot * SLOT_CHAIN + 0x14);
    const program = A.names[microprogram] ?? 0;
    if (program === 0) report(`frame ${draw.frame} slot ${draw.slot}: the microprogram at 0x${microprogram.toString(16)} is none of the five`);
    const tally = total.byProgram.get(program) ?? { draws: 0, chunks: 0, equal: 0 };
    total.byProgram.set(program, tally);
    tally.draws += 1;
    if (first[k].length !== sent[k].length) {
      report(`frame ${draw.frame} slot ${draw.slot}: the model kicks ${first[k].length} packets, the capture holds ${sent[k].length}`);
      total.chunks += Math.max(first[k].length, sent[k].length);
      tally.chunks += Math.max(first[k].length, sent[k].length);
      return;
    }
    first[k].forEach((words, c) => {
      const got = sent[k][c].bytes;
      total.chunks += 1;
      tally.chunks += 1;
      let bad = -1, size = got.length === words.length * 4;
      for (let w = 0; w < words.length && size; w++) {
        if (runs.some((run) => run[k] !== undefined && run[k][c][w] !== words[w])) {
          // Only the ADC words of a chunk's first two vertices may depend on the state before the capture (the cull test reads the vertices before them),
          // and only in a chunk whose run began from registers the capture never wrote or read VU memory it never wrote (the model marks it: packet.tainted).
          if (words.tainted && (w === ADC_FIRST || w === ADC_FIRST + 12)) total.unknown += 1;
          else if (bad < 0) bad = w;
          continue;
        }
        total.words += 1;
        if (words[w] !== got.readUInt32LE(w * 4) && bad < 0) bad = w;
      }
      const vertices = (words[0] & 0x7fff);
      total.vertices += vertices;
      for (let v = 0; v < vertices; v++) if (words[4 * (3 + 3 * v) + 3] !== 15) total.culled += 1;
      if (size && bad < 0) { total.equal += 1; tally.equal += 1; return; }
      report(`frame ${draw.frame} slot ${draw.slot} chunk ${c}: ${size ? `word ${bad} (qword ${bad >> 2}, lane ${bad & 3}) computed 0x${words[bad].toString(16)}, sent 0x${got.readUInt32LE(bad * 4).toString(16)}` : `${words.length * 4} bytes computed, ${got.length} sent`}`);
    });
  });
  return total;
}

/** compare must see each way a packet can differ, and skip only what the junk states disagree on in a tainted packet. */
export function compareSelfCheck() {
  const label = Number(Object.keys(A.names)[0]);
  const draw = { slot: 0, frame: 0, image: { word: () => label } };
  const base = new Uint32Array(30);
  base[0] = 2;
  base[15] = 15;
  base[27] = 0x8000;
  base[5] = 0x1234;
  const make = (change, tainted) => { const words = Uint32Array.from(base); change(words); words.tainted = tainted; return words; };
  const sentOf = (words) => [[{ bytes: Buffer.from(words.buffer) }]];
  const run = (first, others, sent) => {
    const problems = [];
    const total = compare([draw], [[[first]], ...others.map((words) => [[words]])], sent, (text) => problems.push(text));
    return { total, problems };
  };
  const same = make(() => {}, false);
  const ok = run(same, [], sentOf(same));
  const expected = { equal: 1, chunks: 1, words: 30, unknown: 0, vertices: 2, culled: 1 };
  if (!Object.entries(expected).every(([key, value]) => ok.total[key] === value) || ok.problems.length !== 0) return false;
  for (const at of [0, 5, 14, 15, 27, 29]) {
    const other = make((w) => { w[at] ^= 1; }, false);
    if (run(same, [], sentOf(other)).total.equal !== 0) return false;
  }
  const shorter = Buffer.from(same.buffer).subarray(0, 116);
  if (run(same, [], [[{ bytes: shorter }]]).total.equal !== 0) return false;
  if (run(same, [], [[{ bytes: Buffer.concat([Buffer.from(same.buffer), Buffer.alloc(4)]) }]]).total.equal !== 0) return false;
  for (const at of [15, 27]) {
    const flipped = make((w) => { w[at] ^= 0x8000; }, true);
    const skipped = run(make(() => {}, true), [flipped], sentOf(make((w) => { w[at] ^= 0x8000; }, true)));
    if (!(skipped.total.equal === 1 && skipped.total.unknown === 1 && skipped.total.words === 29)) return false;
    const untainted = run(make(() => {}, false), [make((w) => { w[at] ^= 0x8000; }, false)], sentOf(same));
    if (untainted.total.equal !== 0) return false;
  }
  for (const at of [14, 16, 26, 28, 0]) {
    const tainted = run(make(() => {}, true), [make((w) => { w[at] ^= 1; }, true)], sentOf(same));
    if (tainted.total.equal !== 0) return false;
  }
  const unnamed = run(same, [], sentOf(same));
  const strange = { ...draw, image: { word: () => 0x12345 } };
  const problems = [];
  compare([strange], [[[same]]], sentOf(same), (text) => problems.push(text));
  return unnamed.problems.length === 0 && problems.length === 1;
}

/** The marking of VU memory the taint rests on: a word is written once a store or an unpack has put something in it. */
export function memorySelfCheck() {
  const vu = new Vu1(5);
  if (vu.unwrittenRead) return false;
  vu.readMemory(5, 2);
  if (!vu.unwrittenRead) return false;
  vu.unwrittenRead = false;
  vu.writeMemory(5 + 1024, 2, 7);
  if (vu.readMemory(5, 2) !== 7 || vu.unwrittenRead) return false;
  for (const [address, lane] of [[5, 3], [5, 1], [5, 0], [6, 2], [4, 2], [1023, 3]]) {
    vu.unwrittenRead = false;
    vu.readMemory(address, lane);
    if (!vu.unwrittenRead) return false;
  }
  vu.writeMemory(1023, 3, 9);
  vu.unwrittenRead = false;
  return [vu.readMemory(1023, 3) === 9, vu.unwrittenRead === false, vu.taint === true, vu.valid.length === 4096].every(Boolean);
}

/** The verdict: every condition must hold. */
export function judge({ result, problems, unlit, controls }) {
  return result !== null && problems === 0 && unlit === 0 && result.chunks > 0 && result.equal === result.chunks
    && result.byProgram.size > 0 && [...result.byProgram.values()].every((tally) => tally.equal === tally.chunks && tally.chunks > 0)
    && controls.length === 4 && controls.every((count) => count > 0);
}

/** judge must refuse each way a capture can fail; a verdict that cannot say PARTIAL proves nothing. */
export function judgeSelfCheck() {
  const good = () => ({ result: { chunks: 10, equal: 10, byProgram: new Map([[1, { chunks: 10, equal: 10 }]]) }, problems: 0, unlit: 0, controls: [3, 3, 3, 3] });
  const cases = [
    [true, (c) => c],
    [false, (c) => ({ ...c, result: null })],
    [false, (c) => ({ ...c, problems: 1 })],
    [false, (c) => ({ ...c, unlit: 1 })],
    [false, (c) => ({ ...c, result: { ...c.result, chunks: 0, equal: 0, byProgram: new Map() } })],
    [false, (c) => ({ ...c, result: { ...c.result, chunks: 11 } })],
    [false, (c) => ({ ...c, result: { ...c.result, equal: 9 } })],
    [false, (c) => ({ ...c, result: { ...c.result, byProgram: new Map([[1, { chunks: 10, equal: 9 }]]) } })],
    [false, (c) => ({ ...c, result: { ...c.result, byProgram: new Map([[1, { chunks: 10, equal: 10 }], [2, { chunks: 0, equal: 0 }]]) } })],
    [false, (c) => ({ ...c, result: { ...c.result, byProgram: new Map([[1, { chunks: 5, equal: 5 }], [2, { chunks: 5, equal: 4 }]]) } })],
    [false, (c) => ({ ...c, controls: [3, 3, 3] })],
    [false, (c) => ({ ...c, controls: [0, 3, 3, 3] })],
    [false, (c) => ({ ...c, controls: [3, 0, 3, 3] })],
    [false, (c) => ({ ...c, controls: [3, 3, 0, 3] })],
    [false, (c) => ({ ...c, controls: [3, 3, 3, 0] })],
    [true, (c) => ({ ...c, controls: [1, 1, 1, 1] })],
  ];
  return cases.every(([want, make]) => judge(make(good())) === want);
}

if (process.argv[1] && process.argv[1].endsWith('verify_browser_icon_vu1.mjs')) {
  const trace = readTraceFor(process.argv[2], PROBES);
  if (!trace.complete) { console.log(`trace: ${trace.reason}`); console.log('verdict: PARTIAL the trace is incomplete'); process.exit(3); }
  const problems = [];
  const report = (text) => { if (problems.length < 12) problems.push(text); };
  const list = draws(trace);
  console.log(`build: ${BUILD_NAME}   slot kicks ${list.length}, vertex packet in memory for ${list.filter((draw) => draw.skip === undefined).length}`);
  const sent = sentAfter(trace, list);
  let result = null;
  try { result = compare(list, JUNK.map((junk, k) => simulate(list, junk, k === 0)), sent, report); } catch (error) { report(error.message); }
  if (result !== null) {
    console.log(`chunks equal ${result.equal} of ${result.chunks}   words compared ${result.words}, depending on state the capture never wrote ${result.unknown}   vertices ${result.vertices}, of them with the ADC bit ${result.culled}`);
    for (const [program, tally] of [...result.byProgram].sort((x, y) => x[0] - y[0])) console.log(`  program S=${program}: draws ${tally.draws}, chunks equal ${tally.equal} of ${tally.chunks}`);
  }
  for (const text of problems) console.log(`  ! ${text}`);
  const unlit = list.filter((draw) => !draw.light).length;
  if (unlit > 0) console.log(`  ! ${unlit} draws came before any light upload`);

  // Positive controls: the model's packets must differ from the capture's when an input is changed.
  const controls = [];
  if (result !== null && list.length > 0) {
    const first = Math.max(0, list.findIndex((draw) => draw.skip === undefined)), head = list.slice(first, first + 8), headSent = sent.slice(first, first + 8);
    const ulp = (word) => word + 1;
    const bad = (change) => {
      const changed = head.map((draw) => ({ ...draw, image: change(draw.image, draw) }));
      const r = compare(changed, JUNK.slice(0, 4).map((junk, k) => simulate(changed, junk, k === 0)), headSent, () => {});
      return r.chunks - r.equal;
    };
    controls.push(["one ulp in matrix B[3][2]", bad((image) => image.with(A.matrixB + 8 + 4 * 14, ulp))]);
    controls.push(['a light direction flipped', bad((image) => image.with(A.lights + 0x50, (word) => word ^ 0x80000000))]);
    controls.push(['a light colour changed', bad((image) => image.with(A.lights + 0x08, (word) => word ^ 0x00400000))]);
    controls.push(['a wrong header float h', bad((image, draw) => image.with(A.slotBlocks + draw.slot * 0xe0 + 0x90, () => 0x4e6e6b28))]);
    for (const [label, count] of controls) console.log(`  control: ${label}: ${count} chunks differ`);
  }
  const programs = result === null ? 0 : [...result.byProgram.values()].filter((tally) => tally.chunks > 0).length;
  const selfCheck = [judgeSelfCheck(), compareSelfCheck(), memorySelfCheck()].every(Boolean);
  if (!selfCheck) console.log('  ! a self check of the verifier failed (verdict, comparison or VU memory marking)');
  const judged = judge({ result, problems: problems.length, unlit, controls: controls.map(([, count]) => count) });
  const whole = selfCheck ? judged : false;
  console.log(`verdict: ${whole ? `FOUND ${result.equal} chunks of ${list.length - result.skipped} icon draws, every word equal, ${programs} program variant${programs === 1 ? '' : 's'}` : 'PARTIAL see the lines marked !'}`);
  process.exit(whole ? 0 : 3);
}
