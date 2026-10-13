// The Browser's save grid (HDD OSD 1.10U): what the job that opens a memory card page computes, recomputed from
// the probed words and the card image the session ran on, and compared with what the console wrote.
//   getdir  0x23C718 (state 2): the 64-byte entries sceMcGetDir left at 0x017C0000 become the 284-byte entries at
//           0x472900; the count at 0x370ADC is the card's root entry count
//   filter  0x24AA80: "." and ".." are skipped, every other entry of the sorted index list becomes a record (+0x138)
//   sort    0x24A960 / 0x24A860: exchange sort, newest modify date first, ties exchange
//   window  0x24B4DC..0x24B548: list count page+0x1A0 = kept + recCount, window 0x370B88 = min(list, first + 20)
//   icon    per record: path 0x24ABE8 / 0x23F6F8, icon.sys 0x23F4B8 / 0x23E768, icon file 0x23E578 / 0x23E488,
//           handler 0x24AD88 (kind, title 0x24A0C0 / 0x24A2D8 / 0x24A5F0, line break) and record setup 0x25A1A8
//   gate    0x254A00: while the job is busy (0x370604) the grid cursor does not move
// The card image is <capture>.ps2 beside the trace (tools/mc/capture_saves.mjs copies it there).
// CLOCK_BUILD=hdd node verify_browser_saves.mjs <trace.jsonl>...
import { readTraceFor, probesOf, pick, range, pc } from '../lib/index.mjs';
import * as fs from 'node:fs';
import { cursorStep } from '../model/browser_devices.mjs';
import { superblock, fat, directory, chain, clusterBytes, readImage } from '../../tools/mc/read_card.mjs';

const ENT = 0x472900;
const ENT_SIZE = 284;
const RAW = 0x017c0000;
const REC = 0x828000;
const REC_SIZE = 0x6a0;
const MAX_ENT = 28;
const MAX_REC = 20;
const recRanges = () => Array.from({ length: MAX_REC }, (_, i) => [range(REC + REC_SIZE * i, 0x200), range(REC + REC_SIZE * i + 0x5b0, 0xf0)]).flat();
const keptRanges = () => Array.from({ length: MAX_ENT }, (_, i) => range(REC + REC_SIZE * i + 0x138, 4));
const PAD = range(0x3707a0, 0x10);

const SPEC = pick({
  hdd: [
    ['poll', { pc: pc(0x23c794), ranges: [range(RAW, 64 * MAX_ENT), range(0x370adc, 4), range(0x427ea4, 0xc)] }],
    ['polled', { pc: pc(0x23c828), ranges: [range(ENT, ENT_SIZE * MAX_ENT), range(0x370adc, 4), range(0x427ea8, 4)] }],
    ['gate', { pc: pc(0x24aa80), ranges: [range(0x370634, 4), range(0x370600, 4), range(0x370650, 4), range(0x3705e0, 4), range(0x3705e8, 4)] }],
    ['cmp', { pc: pc(0x24a860), ranges: [] }],
    ['cmpEnd', { pc: pc(0x24a954), ranges: [] }],
    ['kept', { pc: pc(0x24abb8), ranges: [range(0x4b9900, 2 * MAX_ENT), ...keptRanges()] }],
    ['window', { pc: pc(0x24b548), ranges: ['a1+0x1a0:4', 'a1+0x198:4', range(0x370b88, 4)] }],
    ['step', { pc: pc(0x24abe8), ranges: [range(0x370650, 4), range(0x370600, 4), range(0x37062c, 4), range(0x370634, 4), range(0x370640, 4), ...recRanges()] }],
    ['path', { pc: pc(0x23f6f8), ranges: ['a1:0x40'] }],
    ['sys', { pc: pc(0x23f4b8), ranges: [range(0x370b20, 4), range(0x470ee8, 4), range(0x470ef0, 4), range(RAW, 0x400)] }],
    ['ico', { pc: pc(0x23e578), ranges: [range(0x370b20, 4), range(RAW, 0x200)] }],
    ['handler', { pc: pc(0x24ad88), ranges: [range(0x37062c, 4), range(0x37064c, 4), range(0x370650, 4), range(0x2bb800, 0xbe), ...recRanges()] }],
    ['string57', { pc: pc(0x24ae78), ranges: ['v0:0x40'] }],
    ['adv', { pc: pc(0x24aca0), ranges: [range(0x370600, 4), range(0x370b88, 4), range(0x37064c, 4), ...recRanges()] }],
    ['input', { pc: pc(0x254840), ranges: [PAD, range(0x3707c8, 4), range(0x3709a0, 4), range(0x370820, 4), range(0x37072c, 4), range(0x370678, 4), range(0x370858, 8), range(0x3706b0, 4), range(0x3706d0, 4), range(0x370728, 4), range(0x370740, 4), range(0x370600, 8), range(0x370770, 4), range(0x2bd420, 0x380)] }],
  ],
  rom: [],
});
export const PROBES = SPEC.map(([, probe]) => probe);
const NAMES = SPEC.map(([name]) => name);

const w = (record, slot, at = 0) => record.mem[slot].bytes.readInt32LE(at);
const hex = (n) => `0x${((n + 4294967296) % 4294967296).toString(16)}`;
const cstr = (bytes) => { const end = bytes.indexOf(0); return bytes.subarray(0, end < 0 ? bytes.length : end).toString('latin1'); };
const seq = new WeakMap();
const order = (record) => seq.get(record);
const after = (list, record) => list.find((r) => order(r) > order(record));

// ---- the card image ----

function loadCard(file) {
  const image = readImage(file);
  const sb = superblock(image);
  const table = fat(image, sb);
  const rootCount = clusterBytes(image, sb, sb.allocOffset + sb.rootdirCluster).readUInt32LE(4);
  const root = directory(image, sb, table, sb.rootdirCluster, rootCount);
  const bytesOf = (entry) => Buffer.concat(chain(table, entry.cluster).map((c) => clusterBytes(image, sb, sb.allocOffset + c))).subarray(0, entry.length);
  const fileOf = (dirName, fileName) => {
    const dir = root.find((e) => e.name === dirName && (e.mode & 0x20));
    const found = dir && directory(image, sb, table, dir.cluster, dir.length).find((e) => e.name === fileName && !(e.mode & 0x20));
    return found ? bytesOf(found) : null;
  };
  const listed = root.filter((e) => e.name !== '.' && e.name !== '..');
  return { rootCount, root, listed, fileOf };
}

// ---- sceMcGetDir's 64-byte entry of a card directory entry: the two dates (pad, sec, min, hour, day, month, year), the size
// (0 for a directory), the mode and the name; the other bytes are zero ----

function rawOf(e) {
  const out = Buffer.alloc(64);
  const date = (t) => [0, t.sec, t.min, t.hour, t.day, t.month, t.year & 0xff, t.year >> 8];
  Buffer.from([...date(e.created), ...date(e.modified)]).copy(out, 0);
  out.writeUInt32LE((e.mode & 0x20) !== 0 ? 0 : e.length, 0x10);
  out.writeUInt16LE(e.mode & 0xffff, 0x14);
  Buffer.from(e.name, 'latin1').copy(out, 0x20);
  return out;
}

// ---- 0x23C718: the 64-byte entry becomes a 284-byte entry ----

function entryOf(raw) {
  const out = Buffer.alloc(0x3d);
  raw.copy(out, 0, 0, 16);
  out.writeUInt32LE(raw.readUInt16LE(0x14), 0x10);
  out.writeUInt32LE(raw.readUInt32LE(0x10), 0x14);
  out.writeUInt32LE(0, 0x18);
  const name = Buffer.alloc(32);
  const text = raw.subarray(0x20, 0x40);
  const end = text.indexOf(0);
  text.copy(name, 0, 0, end < 0 ? 32 : end);
  name.copy(out, 0x1c);
  return out;
}
const dateOf = (entry) => ({ sec: entry[9], min: entry[10], hour: entry[11], day: entry[12], month: entry[13], year: entry.readUInt16LE(14) });
const nameOf = (entry) => cstr(entry.subarray(0x1c, 0x3c));

// ---- 0x24A860 / 0x24A960 ----

const stamp = (d) => Math.trunc(d.sec + d.day * 86400 + d.hour * 3600 + d.min * 60);
function compare(a, b) {
  if (a.year < b.year) return 1;
  if (a.year !== b.year) return 0;
  if (a.month < b.month) return 1;
  if (a.month !== b.month) return 0;
  return stamp(a) <= stamp(b) ? 1 : 0;
}
function sortModel(dates, n) {
  const list = Array.from({ length: n }, (_, i) => i);
  const calls = [];
  for (let i = 0; i < n - 1; i++) {
    for (let j = i + 1; j < n; j++) {
      const result = compare(dates[list[i]], dates[list[j]]);
      calls.push([list[i], list[j], result]);
      if (result !== 0) [list[i], list[j]] = [list[j], list[i]];
    }
  }
  return { list, calls };
}

// ---- 0x23E488: the icon file's header ----

function iconValid(b) {
  const size = b.length;
  if (size < 20 || b[0] !== 0 || b[1] !== 0 || b[2] !== 1 || b[3] !== 0) return false;
  const shapes = b.readInt32LE(4);
  const vertices = b.readInt32LE(0x10);
  if (shapes >= 9 || vertices >= 0x709) return false;
  const stride = vertices * (8 * shapes + 16);
  if (size < stride + 0x14 + 0x14) return null;
  const frames = b.readInt32LE(stride + 0x14 + 0x10);
  if (frames >= 9) return false;
  let at = stride + 0x14 + 0x14;
  let end = stride + 0x28;
  for (let i = 0; i < frames; i++) {
    if (at + 8 > size) return null;
    const keys = b.readInt32LE(at + 4);
    if (keys >= 11) return false;
    at += keys * 8 + 8;
    end += keys * 8 + 8;
  }
  if ((b.readInt32LE(8) & 0xc) === 0xc) return null;
  return size >= end;
}

// ---- 0x23E768: icon.sys ----

function parseSys(b, size) {
  if (size < 964) return { result: -4 };
  if (b.toString('latin1', 0, 4) !== 'PS2D') return { result: -4 };
  if (b[260] === 0 || b[324] === 0 || b[388] === 0) return { result: -4 };
  return { result: 1 };
}

// ---- 0x249EA8: whether a two-byte Shift-JIS character is kept; the ranges the synthetic titles reach (the full-width
// space, digits and letters), a pair that starts below 0x81 is never kept (every range of the function starts at 0x8140),
// the other pairs are not modelled ----

function pairKept(lead, trail) {
  const v1 = ((lead & 0xff) << 8) | (trail & 0xff);
  if (v1 === 0x8140 || (v1 >= 0x824f && v1 <= 0x8258) || (v1 >= 0x8260 && v1 <= 0x8279) || (v1 >= 0x8281 && v1 <= 0x829a)) return true;
  return lead < 0x81 ? false : null;
}

// ---- 0x24A0C0: the title in pairs of bytes; null where the model does not reach (a PS1 save name). An empty title
// (0x24A0F8..0x24A114) comes out as one blank pair here, which the break step removes: the same record. A title of 33
// pairs needs a single byte in 64, so it is already `bad`. ----

function titlePairs(title, name) {
  if (/^BI/.test(name)) return null;
  const src = [...title, 0, 0, 0, 0];
  const out = [];
  let at = 0;
  let bad = false;
  let pairs = 0;
  while (true) {
    const kept = pairKept(src[at], src[at + 1]);
    if (kept === null) return null;
    if (kept) {
      out.push(src[at], src[at + 1]);
      at += 2;
    } else {
      out.push(0x81, 0x40);
      bad = true;
      at += 1;
    }
    pairs += 1;
    if (pairs >= 33 || src[at] === 0) break;
  }
  return { bytes: out.slice(0, 64), zeroed: bad };
}

// ---- 0x24A2D8: the break of a title that names none; the title is edited in place ----

function autoBreak(t) {
  const pair = (i) => (t[2 * i] << 8) | t[2 * i + 1];
  if (t.length % 2 !== 0 || t.length === 0) return 0;
  let n = t.length / 2;
  if (pair(0) === 0x8140) {
    do { t.splice(0, 2); n -= 1; } while (pair(0) === 0x8140);
  }
  if (n === 0) return 0;
  if (pair(n - 1) === 0x8140) {
    do { t.length = 2 * (n - 1); n -= 1; } while (pair(n - 1) === 0x8140);
  }
  if (n < 17) return 2 * n;
  let at;
  if (pair(16) === 0x8140) {
    at = 32;
  } else {
    const low = n - 16;
    let probe = 16;
    while (true) {
      if (!(low < probe)) return 32;
      probe -= 1;
      if (pair(probe) === 0x8140) { at = 2 * probe; break; }
    }
  }
  if (pair(at / 2 - 1) === 0x8140) {
    do { at -= 2; } while (pair(at / 2 - 1) === 0x8140);
  }
  do { t.splice(at, 2); } while (pair(at / 2) === 0x8140);
  return at;
}

// ---- 0x24A4D0 / 0x24A5F0: the title as the grid keeps it; null where the model does not reach ----

function fold(bytes, table) {
  let text = '';
  for (let i = 0; i + 1 < bytes.length; i += 2) {
    const code = (bytes[i] << 8) | bytes[i + 1];
    const at = table.indexOf(code);
    if (at < 0) return null;
    text += String.fromCharCode(0x20 + at);
  }
  return text;
}
// 0x24A5F0: line one is at most 32 bytes (16 characters); the rest is copied 36 bytes at a time (0x24A684) and converted
// by 0x24A4D0, which reports a failure when the conversion holds more than 16 characters (0x24A5BC: 16 < the count of
// sceCccSJIStoUTF8, ASCII here): the title and the break are then cleared (0x24A6B8, 0x24A6C0).
function breakTitle(t, lb, table) {
  const first = fold(t.slice(0, lb), table);
  const second = fold(t.slice(lb, lb + 36), table);
  if (first === null || second === null) return null;
  if (second.length > 16) return { text: '', lb: 0 };
  return { text: first + second, lb: first.length };
}

// ---- 0x25A1A8: what the record setup writes, for the kinds 16 and 17 ----

function recordSetup({ kind, title, lb, page, info, entryMode }) {
  const lines = lb === 0 || lb >= title.length ? 1 : 2;
  const group = kind === 16 ? 7 : { 0: 1, 1: 4, 3: 2, 4: 3, 5: 5 }[info.half4] ?? 6;
  let flags = 0x24;
  if (info.half470 === 1) flags |= 0x800;
  if (kind === 16 || (entryMode & 8) !== 0) flags |= 0x80;
  return { flags, group, length: title.length, lines, page, one: 1 };
}

// ---- 0x253F90: the OSDPIC index of the error kind ----

const picIndex = (kind) => (kind < 16 ? kind : 11);

// ---- the check ----

export function verify(files) {
  const failures = [];
  const counts = {};
  const note = (key, n = 1) => { counts[key] = (counts[key] ?? 0) + n; };
  const check = (section, ok, what) => { note(section); if (!ok) failures.push(`${section}: ${what}`); };
  const uncovered = (what) => check('covered', false, `the model does not cover ${what}`);
  for (const file of files) {
    const trace = readTraceFor(file, PROBES);
    if (!trace.complete) throw new Error(`${file}: ${trace.reason}`);
    trace.probes.forEach((r, i) => seq.set(r, i));
    const groups = probesOf(trace, PROBES);
    const g = Object.fromEntries(NAMES.map((n, i) => [n, groups[i].filter((r) => !r.preroll)]));
    const imageFile = file.replace(/\.trace\.jsonl(\.gz)?$/, '.ps2');
    if (!fs.existsSync(imageFile)) throw new Error(`${imageFile}: the card image of the capture is missing`);
    const card = loadCard(imageFile);
    const writes = (trace.inputs ?? []).filter((x) => x.type === 'write');

    // getdir
    const entries = [];
    g.poll.forEach((p) => {
      const e = after(g.polled, p);
      if (!e || w(e, 2) !== 2) { check('getdir.pair', false, 'a state 2 pass without its exit'); return; }
      const count = w(p, 1);
      const maxent = w(p, 2, 0);
      check('getdir.count', count === card.listed.length && w(e, 1) === count, `0x370ADC ${count}, the card's root holds ${card.listed.length} entries besides . and ..`);
      note('getdir.dots.omitted', card.rootCount - card.listed.length);
      check('getdir.destination', w(p, 2, 8) === ENT && maxent === 0x400, `destination ${hex(w(p, 2, 8))}, limit ${maxent}`);
      const n = Math.min(count, maxent);
      for (let k = 0; k < n; k++) {
        const raw = p.mem[0].bytes.subarray(64 * k, 64 * k + 64);
        const got = e.mem[0].bytes.subarray(ENT_SIZE * k, ENT_SIZE * k + 0x3d);
        const want = entryOf(raw);
        check('getdir.entry', got.equals(want), `entry ${k}: wrote ${got.toString('hex')}, wanted ${want.toString('hex')}`);
        const cardEntry = card.listed[k];
        const want64 = cardEntry === undefined ? Buffer.alloc(64) : rawOf(cardEntry);
        for (const x of writes) {
          if (x.captureFrame > p.captureFrame) continue;
          Buffer.from(x.bytes.data ?? x.bytes).forEach((byte, i) => {
            const at = x.address + i - (RAW + 64 * k);
            if (at >= 0 && at < 64) { want64[at] = byte; note('getdir.injected'); }
          });
        }
        check('getdir.card', cardEntry !== undefined && raw.equals(want64), `entry ${k}: raw ${raw.toString('hex')}, the card's ${JSON.stringify(cardEntry)}`);
      }
      entries.push({ count, n, table: e.mem[0].bytes, at: order(e) });
    });

    // filter, sort, window
    g.gate.forEach((gate) => {
      const poll = entries.filter((x) => x.at < order(gate)).at(-1);
      const kept = after(g.kept, gate);
      if (!poll || !kept) { check('filter.pair', false, 'a filter without its poll or its end'); return; }
      const type = w(gate, 0);
      const rec = w(gate, 1);
      const count = poll.count;
      check('filter.count', (gate.gpr[4] | 0) === count && count + rec <= 0x400, `0x24AA80 called with ${gate.gpr[4] | 0}, wanted ${count}: the cap at 0x24B4FC..0x24B50C is a no-op while the list fits the limit given to sceMcGetDir`);
      const entry = (i) => poll.table.subarray(ENT_SIZE * i, ENT_SIZE * i + ENT_SIZE);
      const dates = Array.from({ length: count }, (_, i) => dateOf(entry(i)));
      let list;
      if (type === 2 || type === 6) {
        const model = sortModel(dates, count);
        list = model.list;
        const calls = g.cmp.filter((r) => order(r) > order(gate) && order(r) < order(kept));
        const ends = g.cmpEnd.filter((r) => order(r) > order(gate) && order(r) < order(kept));
        check('sort.calls', calls.length === model.calls.length && ends.length === calls.length, `${calls.length} comparisons, wanted ${model.calls.length}`);
        calls.forEach((call, c) => {
          const [a, b, result] = model.calls[c] ?? [];
          check('sort.compare', (call.gpr[4] & 0xffff) === a && (call.gpr[5] & 0xffff) === b && call.gpr[6] === ENT && call.gpr[7] === 0 && (ends[c]?.gpr[2] | 0) === result,
            `call ${c}: (${call.gpr[4]}, ${call.gpr[5]}) -> ${ends[c]?.gpr[2]}, wanted (${a}, ${b}) -> ${result}`);
        });
        const got = Array.from({ length: count }, (_, i) => kept.mem[0].bytes.readUInt16LE(2 * i));
        check('sort.order', JSON.stringify(got) === JSON.stringify(list), `index list ${JSON.stringify(got)}, wanted ${JSON.stringify(list)}`);
      } else {
        list = Array.from({ length: count }, (_, i) => i);
        note('sort.unsorted');
      }
      const dot = cstr(gate.mem[3].bytes);
      const dotdot = cstr(gate.mem[4].bytes);
      const keep = list.filter((i) => ![dot, dotdot].includes(nameOf(entry(i))));
      check('filter.kept', (kept.gpr[2] | 0) === keep.length, `kept ${kept.gpr[2]}, wanted ${keep.length}`);
      keep.forEach((i, j) => {
        check('filter.record', j < MAX_ENT && w(kept, 1 + j) === ENT + ENT_SIZE * i, `record ${j} holds ${hex(w(kept, 1 + j))}, wanted ${hex(ENT + ENT_SIZE * i)}`);
      });
      check('filter.base', w(gate, 2) === REC + REC_SIZE * rec, `record pointer ${hex(w(gate, 2))}`);
      const window = after(g.window, kept);
      if (window) {
        const first = window.gpr[7] | 0;
        const listCount = keep.length + rec;
        check('window.list', w(window, 0) === listCount && (window.gpr[6] | 0) === rec, `page+0x1A0 ${w(window, 0)}, wanted ${listCount}`);
        check('window.limit', w(window, 2) === Math.min(listCount, first + 20), `window ${w(window, 2)}, wanted ${Math.min(listCount, first + 20)}`);
        poll.keep = keep;
        poll.first = first;
        poll.window = Math.min(listCount, first + 20);
        poll.rec = rec;
      } else {
        check('window.pair', false, 'a filter without its window');
      }
    });
    entries.forEach((poll) => {
      if (!poll.keep) return;
      // the window the later passes read
      g.adv.filter((r) => order(r) > poll.at).forEach((r) => check('window.read', w(r, 1) === poll.window, `0x370B88 ${w(r, 1)} while the job runs, wanted ${poll.window}`));
    });

    // icon
    const steps = g.step;
    steps.forEach((s, k) => {
      const poll = entries.filter((x) => x.at < order(s)).at(-1);
      const next = steps[k + 1];
      const within = (r) => r && (!next || order(r) < order(next));
      const handler = after(g.handler, s);
      const pathP = after(g.path, s);
      const adv = after(g.adv, s);
      const rec = w(s, 1);
      if (!poll || !poll.keep || !within(pathP) || rec >= MAX_REC) { check('icon.pair', false, `record ${rec}: a step without its path or its poll`); return; }
      const mem = (r, base) => ({ head: r.mem[base + 2 * rec].bytes, tail: r.mem[base + 2 * rec + 1].bytes });
      const pre = mem(s, 5);
      const ptr = pre.head.readUInt32LE(0x138);
      const index = (ptr - ENT) / ENT_SIZE;
      check('icon.entry', Number.isInteger(index) && index >= 0 && index < poll.count && ptr === ENT + ENT_SIZE * poll.keep[rec], `record ${rec} holds ${hex(ptr)}`);
      const entry = poll.table.subarray(ENT_SIZE * index, ENT_SIZE * index + ENT_SIZE);
      const name = nameOf(entry);
      const mode = entry.readUInt32LE(0x10);
      const type = w(s, 3);
      const slot = w(s, 2);
      const route = [1, 3, 5, 7].includes(type) || (mode & 0x1000) !== 0;
      check('icon.step', (pre.head.readInt32LE(0x90) & 4) === 0 && w(s, 0) === REC + REC_SIZE * rec, `record ${rec}: flags ${hex(pre.head.readInt32LE(0x90))}, pointer ${hex(w(s, 0))}`);
      check('icon.path', cstr(pathP.mem[0].bytes) === `/${name}` && (pathP.gpr[4] | 0) === slot && (pathP.gpr[6] | 0) === REC + REC_SIZE * rec + 0x140 && (pathP.gpr[7] | 0) === w(s, 4) && (pathP.gpr[8] | 0) === type && (pathP.gpr[9] | 0) === mode,
        `record ${rec}: path ${cstr(pathP.mem[0].bytes)} slot ${pathP.gpr[4]} type ${pathP.gpr[8]} mode ${hex(pathP.gpr[9])}`);
      if (slot !== 0) { uncovered('slot'); return; }
      if (!next && !handler) { note('icon.truncated'); return; }
      const sysP = after(g.sys, s);
      check('icon.route', route === !within(sysP), `record ${rec}: mode ${hex(mode)} type ${type}, the icon.sys read ${within(sysP) ? 'ran' : 'did not run'}`);
      let file = null;
      let parsed = { result: 0 };
      let result;
      if (route) {
        result = handler && within(handler) ? handler.gpr[4] | 0 : null;
        if (result === null || result < -5 || result > -3) { uncovered('route'); return; }
        note('icon.route.error');
      } else {
        if ((mode & 0x20) === 0 || /^B[IEA]DATA-SYSTEM$/.test(name) || /^BI/.test(name)) { uncovered('kind'); return; }
        file = card.fileOf(name, 'icon.sys');
        const size = w(sysP, 0);
        check('icon.sys.read', file !== null && size === file.length && w(sysP, 1) === mode && w(sysP, 2) === slot && sysP.mem[3].bytes.subarray(0, size).equals(file), `record ${rec}: read ${size} bytes of ${name}/icon.sys, the card holds ${file?.length}`);
        if (!file) return;
        parsed = parseSys(file, file.length);
        const icoP = within(after(g.ico, s)) ? after(g.ico, s) : null;
        check('icon.sys.next', (parsed.result === 1) === (icoP !== null), `record ${rec}: icon file read ${icoP ? 'ran' : 'did not run'}, icon.sys parse ${parsed.result}`);
        result = parsed.result;
        if (icoP) {
          const icoName = cstr(file.subarray(260, 292));
          const ico = card.fileOf(name, icoName);
          const valid = ico === null ? null : iconValid(ico);
          check('icon.ico.read', ico !== null && w(icoP, 0) === ico.length && icoP.mem[1].bytes.subarray(0, Math.min(ico.length, icoP.mem[1].bytes.length)).equals(ico.subarray(0, icoP.mem[1].bytes.length)), `record ${rec}: icon file ${icoName}: read ${w(icoP, 0)} bytes, the card holds ${ico?.length}`);
          if (valid === null) { uncovered('ico'); return; }
          result = valid ? 0 : -4;
        }
        check('icon.result', handler && within(handler) && (handler.gpr[4] | 0) === result, `record ${rec}: handler called with ${handler?.gpr[4] | 0}, wanted ${result}`);
      }
      if (!handler || !within(handler) || !adv || !within(adv)) return;
      const h = mem(handler, 4);
      const post = mem(adv, 3);
      const info = (at) => h.head.readInt32LE(0x140 + at);
      const half = (rec_, at) => rec_.head.readInt16LE(0x140 + at);
      if (parsed.result === 1) {
        const bad = [];
        if (h.head.readUInt16LE(0x144) !== file.readUInt16LE(4)) bad.push('+4');
        if (h.head.readUInt16LE(0x146) !== file.readUInt16LE(6)) bad.push('+6');
        if (info(0x18) !== file.readInt16LE(12)) bad.push('+0x18');
        if (h.tail.readInt16LE(0) !== file.readInt16LE(14)) bad.push('+0x470');
        if (!h.head.subarray(0x15c, 0x19c).equals(file.subarray(192, 256)) || h.head[0x19c] !== 0) bad.push('title');
        if (!h.tail.subarray(0x10, 0x10 + 176).equals(file.subarray(16, 192))) bad.push('dwords');
        if (info(0xc) !== -1) bad.push('+0xC');
        if (info(8) !== 0) bad.push('+8');
        check('icon.parse', bad.length === 0, `record ${rec}: icon.sys fields differ at ${bad.join(' ')}`);
      }
      const table = Array.from({ length: 95 }, (_, i) => handler.mem[3].bytes.readUInt16LE(2 * i));
      const slotKind = result >= -5 && result <= -3 ? 'error' : result < 0 ? 'abort' : 'ok';
      if (slotKind === 'abort') { uncovered('abort'); return; }
      let want;
      if (slotKind === 'error') {
        const text = after(g.string57, handler);
        const message = text && within(text) ? cstr(text.mem[0].bytes) : null;
        if (message === null) { check('icon.error', false, `record ${rec}: no message string read`); return; }
        const lb = pre.head.readInt32LE(0x12c);
        want = { kind: 16, title: message, lb, lbOut: lb };
      } else {
        const kind = { 0: 17, 1: 18, 2: 15 }[info(8)];
        if (kind !== 17) { uncovered('kind'); return; }
        const titleBytes = file.subarray(192, 256);
        const pairs = titlePairs(titleBytes, name);
        if (pairs === null) { uncovered('ps1'); return; }
        const lbRaw = pairs.zeroed ? 0 : file.readUInt16LE(6);
        if (lbRaw >= 0x8000) { uncovered('title'); return; }
        const t = pairs.bytes.slice();
        let lb;
        if (lbRaw !== 0 && (lbRaw & 1) === 0 && lbRaw < 33) lb = lbRaw;
        else lb = autoBreak(t);
        let title = '';
        let lbOut = 0;
        if (lb !== 0) {
          const broken = breakTitle(t, lb, table);
          if (broken === null) { uncovered('title'); return; }
          title = broken.text;
          lbOut = broken.lb;
        }
        want = { kind, title, lb: lbOut, lbOut };
      }
      const setup = recordSetup({ kind: want.kind, title: Buffer.from(want.title, 'latin1'), lb: want.lbOut, page: w(handler, 1), info: { half4: half(h, 4), half470: h.tail.readInt16LE(0) }, entryMode: mode });
      const p = post.head;
      const t = post.tail;
      const got = {
        kind: p.readInt32LE(0xb0), title: cstr(p.subarray(0xbc, 0x120)), lb: p.readInt32LE(0x12c), flags: p.readInt32LE(0x90), group: p.readInt32LE(0xb4), length: p.readInt32LE(0x124), lines: p.readInt32LE(0x128), page: p.readInt32LE(0x134),
        minusOne: p.readInt32LE(0xb8), zero: [p.readInt32LE(0xac), t.readInt32LE(0xe8), t.readInt32LE(0xe0), t.readInt32LE(0xe4)], one: t.readInt32LE(0xd0), zeroEight: t.readInt32LE(0xd8), path: cstr(p.subarray(0x1c0, 0x200)),
        copies: [p.readInt32LE(0x130), t.readInt32LE(0xd4)],
      };
      check('icon.kind', got.kind === want.kind, `record ${rec}: kind ${got.kind}, wanted ${want.kind}`);
      check('icon.title', got.title === want.title && got.lb === want.lbOut, `record ${rec}: title ${JSON.stringify(got.title)} break ${got.lb}, wanted ${JSON.stringify(want.title)} ${want.lbOut}`);
      check('icon.flags', got.flags === setup.flags && got.group === setup.group && got.length === setup.length && got.lines === setup.lines && got.page === setup.page && got.minusOne === -1 && got.one === setup.one && got.zeroEight === 0 && got.zero.every((v) => v === 0),
        `record ${rec}: flags ${hex(got.flags)} group ${got.group} length ${got.length} lines ${got.lines}, wanted ${hex(setup.flags)} ${setup.group} ${setup.length} ${setup.lines}`);
      const image = want.kind === 16 ? picIndex(want.kind) : -1;
      check('icon.copy', got.copies[0] === p.readInt32LE(0x140 + 0xc) && got.copies[0] === image && got.copies[1] === p.readInt32LE(0x140 + 0x10), `record ${rec}: copies ${got.copies}, the image index wanted ${image}`);
      check('icon.record.path', got.path === `/${name}`, `record ${rec}: path ${got.path}`);
    });

    // gate
    const inputs = new Map(g.input.map((r) => [r.captureFrame, r]));
    g.input.forEach((r) => {
      const next = inputs.get(r.captureFrame + 1);
      if (!next || w(next, 9) !== w(r, 9) || w(next, 10) !== w(r, 10)) return;
      const rec = 0x1c0 * w(r, 9);
      const listCount = w(r, 13, rec + 0x1a0);
      const recCount = w(r, 11, 0);
      const busy = w(r, 11, 4);
      const edge = w(r, 0, 4);
      const held = w(r, 0, 12);
      const open = w(r, 4) === 0x1a && r.mem[5].bytes[0] !== 1 && w(r, 6, 0) === 0 && w(r, 6, 4) === 0 && w(r, 3) === 0 && w(r, 7) === 0 && (edge & 0x70) === 0;
      if (!open) return;
      if (listCount === 0 || recCount === 0 || busy !== 0) {
        note('gate.blocked');
        if ((held & 0xf000) !== 0) note('gate.pressed');
        check('gate', w(next, 1) === w(r, 1), `frame ${r.captureFrame}: cursor ${w(r, 1)} -> ${w(next, 1)} with busy ${busy}, recCount ${recCount}, list ${listCount}, pad ${hex(held)}`);
        return;
      }
      const state = {
        cursor: w(r, 1), first: w(r, 2), dialog: w(r, 3), pageIn: w(r, 4), hold: r.mem[5].bytes[0], slide: w(r, 6, 0), slideB: w(r, 6, 4), pal: w(r, 7),
        mode: w(r, 8), device: w(r, 10), listCount: recCount, busy, edge, repeat: held, recCount: listCount, scrollTop: w(r, 13, rec + 0x198),
      };
      const want = cursorStep(state);
      if (want.modelled && (held & 0xa000) !== 0) check('gate.idle', w(next, 1) === want.cursor, `frame ${r.captureFrame}: cursor ${state.cursor} pad ${hex(held)} -> ${w(next, 1)}, wanted ${want.cursor}`);
    });
  }
  return { failures, counts };
}

if (process.argv[2] && process.argv[1].endsWith('verify_browser_saves.mjs')) {
  const { failures, counts } = verify(process.argv.slice(2).filter((a) => !a.startsWith('--')));
  console.log(JSON.stringify(counts));
  for (const f of failures.slice(0, 30)) console.log(`DIFFERENT ${f}`);
  const sections = ['getdir.count', 'getdir.entry', 'getdir.card', 'filter.kept', 'filter.record', 'sort.order', 'window.limit', 'icon.path', 'icon.kind', 'icon.title', 'icon.flags', 'icon.copy'];
  const missing = sections.filter((s) => !counts[s]);
  if (!counts.gate && !counts['gate.idle']) missing.push('gate');
  console.log(`verdict: ${failures.length === 0 && missing.length === 0 ? 'FOUND the save grid' : `PARTIAL ${failures.length} different, nothing compared for: ${missing.join(', ') || '-'}`}`);
}
