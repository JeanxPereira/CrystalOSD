// The Browser's save grid cursor (HDD OSD 1.10U, view mode 0x3706F8 == 1, a memory card page): how the cursor
// 0x3707C8 moves and what follows from it, recomputed from the words each function reads and compared with what
// the console wrote and called.
//   input   0x254840: gates, the move flags (0x251C78 / 0x251CD0 per direction), the four moves (Left 0x254C94,
//           Right 0x254D2C, Up 0x254DDC, Down 0x254E88), the scroll (slide 0x370858, float 0x370854, refill
//           0x249D70), the sound (0x6300, 1, 6) and the page change 0x250768; Circle leaves through 0x252C48
//   enter   0x2546D8: the cursor restored from the page record's +0x1AC; leave 0x252C48 stores it there (0x252D28)
//   ease    0x2599C8 (called from 0x254690 while a float compare holds): the slide steps to 0, the float, the
//           direction word 0x370888 and the window base 0x370884; per record the appear counter +0xAC
//   right   0x257370: the right title of the cursor's record in view mode 0/1 (alpha from the page counter, the
//           step 0x370734 and the appear counter); the text model is verify_browser_detail_chrome.mjs's
//   guide   0x251DA0 view mode 1: the guide slot calls 0x251C10 / 0x251CA8 (slot 3 is the Triangle gate 0x370773); with the
//           control word 0x3706D0 == 2 (the device row has the focus) the record is the device row's and slot 2 is disabled
//   focus   0x250768 (the page change: control word, targets 0x2BD2D0.., words 0x3706D8..F4), 0x24DC00 from 0x250AB8 (the colour
//           0x2BD2C0.. steps by 2 toward its targets), 0x253928 (the right title 0x257370 is not called when the control word
//           is 2), 0x257CDC (the leaving item's fade is skipped when it is 2)
// CLOCK_BUILD=hdd node verify_browser_save_cursor.mjs <trace.jsonl>...
import fs from 'node:fs';
import { readTraceFor, probesOf, mul, div, asFloat, toInt, f, dataPath } from '../lib/index.mjs';
import { pick, range, pc } from './builds.mjs';
import { elfImage } from '../model/clock_text.mjs';

const P0 = 0x2bd420;
// 0x250768 at entry and at its return: the words 0x3706D0..0x3706F4, the colour 0x2BD2C0..0x2BD2DC, the float 0x36FE00 and
// the words the call must leave alone
const MODE_WORDS = [[0x3706d0, 0x28], [0x2bd2c0, 0x20], [0x36fe00, 4], [0x3707c8, 4], [0x370728, 4], [0x370740, 4], [0x3709a0, 4]];
const SPEC = pick({
  hdd: [
    ['in', 0x254840, [[0x3707a0, 0x10], [0x3707c8, 4], [0x3709a0, 4], [0x370820, 4], [0x37072c, 4], [0x370678, 4], [0x370858, 8], [0x3706b0, 4], [0x3706d0, 4], [0x370728, 4], [0x370740, 4], [0x370600, 8], [0x370770, 4], [P0, 0x380], [0x370854, 4], [0x3706f8, 4], [0x370838, 8], [0x370ba8, 4], [0x4da370, 0x10]]],
    ['out', 0x25511c, [[0x3707c8, 4], [0x370858, 8], [0x370854, 4], [P0, 0x380], [0x370ba8, 4], [0x4da370, 0x10], [0x3706d0, 4], [0x3706f8, 4]]],
    ['set', 0x251c78, []], ['clr', 0x251cd0, []], ['blocked', 0x251d60, []], ['refill', 0x249d70, []], ['sound', 0x200c00, []], ['pageMode', 0x250768, []],
    ['leave', 0x252c48, [[0x3707c8, 4], [0x370728, 0x30], [P0, 0x380], [0x3706b0, 4]]],
    ['leaveDone', 0x252d2c, [[P0, 0x380], [0x370728, 0x30]]],
    ['enter', 0x2546d8, [[0x370728, 4], [P0, 0x380], [0x3707c8, 4]]],
    ['enterDone', 0x254720, [[0x3707c8, 4], [0x3707dc, 8]]],
    ['easeGate', 0x254690, [[0x370858, 8]]],
    ['ease', 0x2599c8, [[0x370858, 8], [0x3706b0, 4], 'a0:0x1c0']],
    ['easeDone', 0x259adc, [[0x370854, 4], [0x370858, 8], [0x370884, 8]]],
    ['loopHead', 0x259be0, ['s0:0xb0', [0x370884, 8], [0x370860, 4], [0x3706b0, 4], [0x37072c, 4]]],
    ['loopTail', 0x259d48, ['s0:0xb0']],
    ['right', 0x257370, [[0x370760, 4], [0x370728, 4], [0x3707c8, 4], [0x370838, 8], [0x3706f8, 4], [0x3706b0, 4], [0x370768, 4], [0x37072c, 4], [0x370734, 4], [0x370730, 4], [0x370668, 4], [0x1f0cb4, 4]]],
    ['rightRecord', 0x2573b8, ['s2:0x6a0']],
    ['rightEnd', 0x25761c, []],
    ['color', 0x2128c8, []], ['ratio', 0x2127b8, []], ['measure', 0x213ee8, ['a0:0x100']], ['measured', 0x213f4c, []], ['puts', 0x213ba8, ['a0:0x100', [0x3979b0, 0x160]]],
    ['ramp', 0x251da0, [[0x370820, 4], [0x370778, 4], [0x370780, 4], [0x3708f0, 4], [0x3706f8, 4], [0x3706d0, 4], [0x37072c, 4], [0x3706b0, 4], [0x370604, 4], [0x370624, 4], [0x370760, 4], [0x2bc9d0, 4], [0x370740, 4], [0x3708e8, 4]]],
    ['rampRecord', 0x251e5c, ['s0:0x100']],
    ['callEnable', 0x251c10, []], ['callDisable', 0x251ca8, []], ['callBoth', 0x251c40, []],
    ['modeIn', 0x250768, MODE_WORDS], ['modeOut', 0x250974, MODE_WORDS],
    ['tintIn', 0x24dc00, ['a0:0x10', 'a1:0x10']], ['tintOut', 0x24dc6c, ['s0:0x10']],
    ['titleFrame', 0x253928, [[0x3706d0, 4]]],
    ['rampDev', 0x251e64, [[0x3708ec, 4]]],
    ['gateIn', 0x257cdc, [[0x3706d0, 4], [0x37072c, 4], [0x370748, 4], [0x3706b0, 4]]], ['gateOut', 0x257e98, []],
  ],
  rom: [],
});
export const PROBES = SPEC.map(([, address, regions]) => ({ pc: pc(address), ranges: regions.map((r) => (typeof r === 'string' ? r : range(r[0], r[1]))) }));
const NAMES = SPEC.map(([name]) => name);
const REGIONS = new Map(SPEC.map(([name, , regions]) => [name, regions]));

const UP = 0x1000;
const RIGHT = 0x2000;
const DOWN = 0x4000;
const LEFT = 0x8000;
const hex = (n) => (n >>> 0).toString(16);
const sameFloat = (a, b) => Object.is(a, b) || (a === 0 && b === 0);

// ---- the rules ----

// 0x254A00..0x254C90: the four availabilities (0 none, 1 move, 2 move with scroll, 3 leave the page) and the calls
// that set (0x251C78) or clear (0x251CD0) the four move flags, each with its return address.
export function availability(s) {
  const n = Math.min(s.list, s.recCount);
  const cols = Math.min(s.cols, s.recCount);
  const { cursor, first, floor, ctl, device } = s;
  const calls = [];
  let left = 0;
  let right = 0;
  let up = 0;
  let down = 0;
  if (floor < cursor) { calls.push(`set 2 254a54`); left = cursor === first ? 2 : 1; }
  else if (cursor === floor && device !== 0 && ctl !== 2) { calls.push(`set 2 254aa4`); left = 3; }
  else calls.push(`clr 2 254ab8`);
  if (cursor < n - 1) {
    if (ctl !== 2) { calls.push(`set 3 254ae0`); right = cursor === first + 19 ? 2 : 1; }
    else { calls.push(`set 3 254b1c`); right = 1; }
  } else if (ctl === 2) { calls.push(`set 3 254b1c`); right = 1; }
  else calls.push(`clr 3 254b34`);
  if (cursor - (first % cols) >= cols) { calls.push(`set 0 254b64`); up = cursor - cols < first ? 2 : 1; }
  else if (cursor === floor && device !== 0 && ctl !== 2) { calls.push(`set 0 254bb8`); up = 3; }
  else calls.push(`clr 0 254bd0`);
  calls.push(`clr 1 254bdc`);
  if (cursor < first) { if (ctl === 2) { calls.push(`set 1 254c84`); down = 1; } }
  else if (ctl === 2) { calls.push(`set 1 254c84`); down = 1; }
  else if (first + 20 < n && cursor >= first + 15) { calls.push(`set 1 254c24`); down = 2; }
  else if (cursor < n - ((n - first - 1) % cols + 1)) { calls.push(`set 1 254c64`); down = 1; }
  return { n, cols, left, right, up, down, calls };
}

// 0x254C90..0x254F80: the move of the direction in the repeat word (Left, Right, Up, Down in that order): the new
// cursor, first, slide, float, the refill call 0x249D70 (page record, source, first record, count), the page change
// 0x250768 and the sound (return address 0x254F54, Down without a scroll 0x254F7C).
export function move(s, a) {
  const { cursor, first, floor, ctl, base } = s;
  const { n, cols } = a;
  const out = { cursor, first, slide: s.slide, float: s.float, refill: null, page: null, sound: null };
  const step = s.pal ? 14 : 16;
  const scroll = (sign) => { out.first = first + sign * cols; out.slide = sign * step; out.float = sign * 24; };
  const back = (ra) => { out.refill = [base + 0x6a0 * out.first, out.first, 5, ra]; };
  const forward = (ra) => { out.refill = [base + 0x6a0 * out.first + 0x6360, out.first + 15, n - 15 - out.first < 6 ? n - 15 - out.first : 5, ra]; };
  const which = (s.repeat & LEFT) ? 'left' : (s.repeat & RIGHT) ? 'right' : (s.repeat & UP) ? 'up' : (s.repeat & DOWN) ? 'down' : null;
  if (which === null || a[which] === 0) return out;
  out.sound = 0x254f54;
  if (which === 'left') {
    if (a.left === 3) out.page = [2, 0x254f44];
    else { if (a.left === 2) { scroll(-1); back(0x254d08); } out.cursor = cursor - 1; }
  } else if (which === 'right') {
    if (a.right === 2) { scroll(1); forward(0x254db0); }
    if (ctl === 2) { out.cursor = floor; out.page = [0, 0x254dd4]; } else out.cursor = cursor + 1;
  } else if (which === 'up') {
    if (a.up === 3) out.page = [2, 0x254f44];
    else { if (a.up === 2) { scroll(-1); back(0x254e60); } out.cursor = cursor - cols; }
  } else if (a.down === 2) {
    scroll(1);
    forward(0x254f20);
    out.cursor = Math.min(n - 1, cursor + cols);
  } else if (ctl === 2) { out.cursor = floor; out.page = [0, 0x254f44]; }
  else { out.cursor = Math.min(n - 1, cursor + cols); out.sound = 0x254f7c; }
  return out;
}

// 0x2599C8..0x259AD8: one easing step: the slide moves one step toward 0 (the direction word is read from the old
// slide), the float is slide * 24 / 16 (PAL / 14), the window base is first + the direction word.
export function easeStep({ slide, pal, first }) {
  if (slide === 0) return { slide, float: 0, dir: 0, base: first };
  let dir = 0;
  if (pal ? slide >= 8 : slide >= 9) dir = -5;
  else if (pal ? slide < -7 : slide < -8) dir = 5;
  const next = slide <= 0 ? slide + 1 : slide - 1;
  const scaled = mul(f(next), 24);
  return { slide: next, float: pal ? div(scaled, 14) : mul(scaled, 0.0625), dir, base: first + dir };
}

// 0x2599E0..0x259D44: the appear counter +0xAC of a record that has flag 4 and lies in the window.
export function appear({ flags, count, index, base, span, pal }) {
  if ((flags & 4) === 0 || index < base || index >= base + span) return count;
  const next = count + 1;
  const cap = pal ? 14 : 16;
  return next < cap ? next : cap;
}

// 0x2546D8: the cursor on entering a page: the saved +0x1AC when it lies in the window of 20 from first, else first.
export function enterCursor({ first, saved }) {
  if (saved < first) return first;
  if (first + 19 < saved) return first;
  return saved;
}

// 0x2573D0..0x25752C view mode 0 or 1 (not 2): the right title's alpha from the counter c3 0x370768, the page
// counter c 0x37072C, the step 0x370734 and the record's appear counter.
export function rightAlpha({ c, c3, step, appearCount, pal }) {
  let alpha;
  if (c3 !== 0) alpha = pal ? (16 - c3) * 8 : Math.trunc((128 * (20 - c3)) / 20);
  else if (pal ? (c >= 21 || step >= 0) : (c >= 26 || step >= 0)) alpha = pal ? Math.trunc((128 * appearCount) / 14) : 8 * appearCount;
  else alpha = pal ? Math.trunc((128 * (c - 8)) / 13) : Math.trunc((128 * (c - 10)) / 16);
  return alpha > 0 ? alpha : 0;
}

// 0x251DA0 view mode 1 (0x370820, 0x370778, 0x370780, 0x3708F0 all 0): the slot calls, as [kind, slot, step, ra].
// null: device 10 (it asks 0x1F0D54 and calls 0x246F68) takes branches this verifier does not model.
// With the control word 2 the record is the device row's (0x251E48..0x251E58) and: slot 2 is disabled (0x251F18 branches to
// 0x251F40); slot 3 is enabled only on device 1 with the word 0x3708EC == 2 (0x2520D8..0x2520F8), with the page-in counter full,
// the busy word 0 and the byte 0x370760 0 (0x252100..0x252130), else disabled (0x252184); the byte 0x370761 is not read.
export function rampCalls(s) {
  if (s.dialog !== 0 || s.e778 !== 0 || s.e780 !== 0 || s.e8f0 !== 0) return [];
  if (s.device === 10) return null;
  const full = s.pal ? s.c === 21 : s.c === 26;
  const calls = [];
  if (s.ctl === 2) {
    calls.push(['callDisable', 2, 0, 0x251f48]);
    if (s.kind === 0xd && s.e8e8 !== 2) calls.push(['callDisable', 2, 0, 0x251f70]);
    if (full && s.busy === 0 && s.b760 === 0 && s.device === 1 && s.e8ec === 2) calls.push(['callEnable', 3, 1, 0x25217c]);
    else calls.push(['callDisable', 3, 0, 0x25218c]);
    if (full) calls.push(['callEnable', 1, 1, s.entryRa]);
    return calls;
  }
  if (full && s.busy === 0 && s.b624 === 0 && (s.flags & 0x42) !== 0) calls.push(['callEnable', 2, 1, 0x251f38]);
  else calls.push(['callDisable', 2, 0, 0x251f48]);
  if (s.kind === 0xd && s.e8e8 !== 2) calls.push(['callDisable', 2, 0, 0x251f70]);
  const options = (s.kind === 5 || s.kind === 6) && (s.word === 0x6b || s.word === 0x6d);
  const open = (s.flags & 0x10020) !== 0 || s.kind === 0xd || s.kind === 0xe || options || (s.kind === 0 && s.b760 === 0);
  if (full && s.busy === 0 && s.b761 === 0 && s.kind !== 1 && open) calls.push(['callEnable', 3, 1, 0x25217c]);
  else calls.push(['callDisable', 3, 0, 0x25218c]);
  if (full) calls.push(['callEnable', 1, 1, s.entryRa]);
  return calls;
}

// 0x250768 (mode in a0): the words it writes, as raw 32-bit words. `block` is 0x3706D0..0x3706F4 (ten words: control D0,
// D4, D8, DC, E0, E4, E8, EC, F0, F4) and `tint` is 0x2BD2C0..0x2BD2DC (the current colour C0..CC, then its targets D0..DC).
// Mode 0 (0x250940..0x25095C): targets 118, 118, 118, 128 and F4 = 0. Mode 2 (0x2508CC..0x250938): when the control word was 0
// the word D8 := 0 (and 0x2BD250 is moved by sceVu0ApplyMatrix, the 3D flare: not modelled), targets 108, 108, 108, 128,
// DC := the word 0x36FE00, EC := 384.0 (0x43C00000), F4 := 0. Both end with D0 := mode and E0 := 0 (0x250960, 0x250970).
// Null for the modes 1 and 3.
export function pageMode({ mode, block, tint, e00 }) {
  if (mode !== 0 && mode !== 2) return null;
  const b = [...block];
  const t = [...tint];
  if (mode === 0) { t[4] = 118; t[5] = 118; t[6] = 118; t[7] = 128; b[9] = 0; }
  else {
    if (b[0] === 0) b[2] = 0;
    t[4] = 108; t[5] = 108; t[6] = 108; t[7] = 128;
    b[3] = e00; b[7] = 0x43c00000; b[9] = 0;
  }
  b[0] = mode;
  b[4] = 0;
  return { block: b, tint: t };
}

// 0x250A40 calls 0x24DC00 (jal at 0x250AB8, return 0x250AC0) with step 2: each of the four colour words moves toward its target by the step,
// without passing it (0x24DBD8: slt cur, tgt; the sum or the difference, then movz / movn to the target).
export const tintStep = (current, target, n) => current.map((c, k) => (c < target[k] ? Math.min(c + n, target[k]) : Math.max(c - n, target[k])));

// 0x253860 per frame: the right title 0x257370 is called at 0x253938 (return 0x253940) unless the control word is 2 (0x253930).
export const titleCalls = (ctl) => (ctl === 2 ? 0 : 1);

// 0x257CDC..0x257E98 (the leaving page: step 0x370734 below 0, byte 0x37073C 1, the item is the cursor's): f20 is the item's
// alpha. With the control word 2 it is kept (0x257CE4 to 0x257E98). Otherwise the device word w = 0x370748 picks: w in
// 2..9 or w == 1, or w >= 12: f20 * (39 - c) / 13 (NTSC) or f20 * (31 - c) / 10 (PAL), else (w below 12): f20 * (32 - c) / 6 (NTSC)
// or f20 * (26 - c) / 5 (PAL); each product and quotient in single precision (0x257D24, 0x257E94).
export function gateAlpha({ ctl, alpha, c, w, pal }) {
  if (ctl === 2) return alpha;
  const near = ((w - 2) >>> 0) < 8 || w === 1 || w >= 12;
  if (near) return div(mul(alpha, f((pal ? 31 : 39) - c)), pal ? 10 : 13);
  return div(mul(alpha, f((pal ? 26 : 32) - c)), pal ? 5 : 6);
}

// ---- the capture ----

const cstr = (bytes, at = 0) => { const end = bytes.indexOf(0, at); return bytes.subarray(at, end < 0 ? bytes.length : end).toString('latin1'); };
const INPUT = [0x254840, 0x255124];
const RAMP = [0x251da0, 0x252394];
const REFILL = [0x249d70, 0x249ea0];
const inside = (e, [low, high]) => e.r.gpr[31] >= low && e.r.gpr[31] < high;

// A probe record read by address: the words, floats and bytes of the ranges the probe carries.
const views = new WeakMap();
const view = (e) => {
  if (views.has(e)) return views.get(e);
  const regions = REGIONS.get(e.n);
  const bytes = (address, length) => {
    for (let k = 0; k < regions.length; k++) {
      const region = regions[k];
      if (typeof region === 'string') continue;
      if (address >= region[0] && address + length <= region[0] + region[1]) return e.r.mem[k].bytes.subarray(address - region[0], address - region[0] + length);
    }
    throw new Error(`0x${address.toString(16)} is not probed at ${e.n}`);
  };
  const v = {
    word: (address) => bytes(address, 4).readInt32LE(0),
    float: (address) => bytes(address, 4).readFloatLE(0),
    byte: (address) => bytes(address, 1)[0],
    record: e.r.mem[regions.findIndex((r) => typeof r === 'string')]?.bytes,
  };
  views.set(e, v);
  return v;
};
// the move flags as the console leaves them: byte 0x370BA8 + g times 10 plus 1 when the word 0x4DA370 + 4g is 1
const flagState = (e) => { const v = view(e); return [0, 1, 2, 3].map((g) => v.byte(0x370ba8 + g) * 10 + (v.word(0x4da370 + 4 * g) === 1 ? 1 : 0)).join(); };

export function verify(files, { perturb = false } = {}) {
  const failures = [];
  const counts = {};
  const note = (key, n = 1) => { counts[key] = (counts[key] ?? 0) + n; };
  const fail = (section, text) => { note(`${section}.different`); failures.push(`${section}: ${text}`); };
  const cadence = [];
  const image = elfImage(fs.readFileSync(dataPath('dumps/hddosd-host/hddosd.elf')));
  const bitsAt = (address) => image.word(address) >>> 0;
  const scaled = (pal, y, address) => (pal ? toInt(mul(f(y), asFloat(image.word(address)))) : y);

  for (const file of files) {
    const trace = readTraceFor(file, PROBES);
    if (!trace.complete) throw new Error(`${file}: ${trace.reason}`);
    const groups = probesOf(trace, PROBES);
    const name = new Map();
    groups.forEach((g, i) => g.forEach((r) => name.set(r, NAMES[i])));
    const events = trace.probes.filter((r) => name.has(r) && !r.preroll).map((r) => ({ n: name.get(r), r }));
    const next = (from, names) => events.findIndex((e, i) => i > from && names.includes(e.n));
    const ins = events.map((e, i) => ({ e, i })).filter((x) => x.e.n === 'in');

    // ---- the grid input, frame by frame ----
    ins.forEach(({ e, i }) => {
      const end = next(i, ['out']);
      if (end < 0) return;
      const v = view(e);
      const o = view(events[end]);
      const page = v.word(0x370728);
      const rec = P0 + 0x1c0 * page;
      const state = {
        cursor: v.word(0x3707c8), floor: v.word(0x3709a0), first: v.word(rec + 0x198), list: v.word(rec + 0x1a0), cols: v.word(rec + 0x1a4),
        recCount: v.word(0x370600), busy: v.word(0x370604), ctl: v.word(0x3706d0), device: v.word(0x370740), pal: v.word(0x3706b0) !== 0, repeat: v.word(0x3707ac),
        slide: v.word(0x370858), float: v.float(0x370854), base: v.word(0x370838 + 4 * page) >>> 0,
      };
      const edge = v.word(0x3707a4);
      const frame = e.r.captureFrame;
      const got = events.slice(i + 1, end).filter((x) => ['set', 'clr', 'blocked', 'refill', 'sound', 'pageMode', 'leave', 'callDisable'].includes(x.n) && (inside(x, INPUT) || inside(x, REFILL))).map((x) => {
        const g = x.r.gpr;
        if (x.n === 'set' || x.n === 'clr' || x.n === 'callDisable') return `${x.n} ${g[4]} ${hex(g[31])}`;
        if (x.n === 'refill') return `refill ${hex(g[4])} ${hex(g[5])} ${g[6]} ${g[7]} ${hex(g[31])}`;
        if (x.n === 'sound') return `sound ${hex(g[4])} ${g[5]} ${g[6]} ${hex(g[31])}`;
        if (x.n === 'pageMode') return `page ${g[4]} ${hex(g[31])}`;
        return `${x.n} ${hex(g[31])}`;
      });
      const after = [o.word(0x3707c8), o.word(rec + 0x198), o.word(0x370858), o.float(0x370854), flagState(events[end])];
      const compare = (label, want, wantCalls, flags, prefix = false) => {
        const wantState = [want.cursor, want.first, want.slide, want.float + (perturb ? 1 : 0), flags ?? after[4]];
        note(label);
        if (!sameFloat(after[3], wantState[3]) || JSON.stringify([...after.slice(0, 3), after[4]]) !== JSON.stringify([...wantState.slice(0, 3), wantState[4]])) {
          fail(label, `frame ${frame}: [cursor, first, slide, float, flags] ${JSON.stringify(after)}, wanted ${JSON.stringify(wantState)} (repeat ${hex(state.repeat)}, cursor ${state.cursor}, first ${state.first})`);
        }
        const seen = prefix ? got.slice(0, wantCalls.length) : got;
        if (JSON.stringify(seen) !== JSON.stringify(wantCalls)) fail(label, `frame ${frame}: calls ${JSON.stringify(got)}, wanted ${JSON.stringify(wantCalls)}`);
      };
      const same = { cursor: state.cursor, first: state.first, slide: state.slide, float: state.float };
      const before = flagState(e);
      const full = state.pal ? 21 : 26;
      const open = v.word(0x370820) === 0 && v.word(0x37072c) === full && v.byte(0x370678) !== 1 && v.word(0x370858) === 0 && v.word(0x37085c) === 0;
      if (!open) { compare('input.closed', same, [], before); return; }
      const kindWord = v.word(rec + 0x124);
      if (v.byte(0x370771) !== 0 && (edge & 0x40) !== 0) {
        if (kindWord === 0) { note('input.circle not modelled: the page record word +0x124 is 0'); return; }
        // 0x252C48 ends in 0x251CF8, which clears the guide gates and every move flag
        const calls = [];
        if ((kindWord & 4) === 0) {
          calls.push('leave 254934');
          if (kindWord !== 0xa) calls.push('sound 6300 1 10 254950');
        }
        compare('input.circle', same, calls, (kindWord & 4) === 0 ? '0,0,0,0' : before);
        return;
      }
      if (state.list === 0 || state.recCount === 0 || state.busy !== 0) {
        compare('input.blocked', same, ['blocked 254a24'], '0,0,0,0');
        note(`input.blocked by ${state.list === 0 ? 'list' : state.recCount === 0 ? 'recCount' : 'busy'}`);
        return;
      }
      const a = availability(state);
      const m = move(state, a);
      const calls = [...a.calls];
      // 0x249D70 queues the job (0x370604 := 2); unless the page's +0x124 is 10 it clears the Cross gate (0x251CA8(2)) and all move flags (0x251D60)
      let queued = false;
      if (m.refill) {
        calls.push(`refill ${hex(rec)} ${hex(m.refill[0])} ${m.refill[1]} ${m.refill[2]} ${hex(m.refill[3])}`);
        queued = kindWord !== 0xa;
        if (queued) calls.push('callDisable 2 249e4c', 'blocked 249e54');
      }
      if (m.page) calls.push(`page ${m.page[0]} ${hex(m.page[1])}`);
      if (m.sound) calls.push(`sound 6300 1 6 ${hex(m.sound)}`);
      const flags = queued ? '0,0,0,0' : [a.up, a.down, a.left, a.right].map((d) => (d !== 0 ? 11 : 0)).join();
      const which = (state.repeat & LEFT) ? 'left' : (state.repeat & RIGHT) ? 'right' : (state.repeat & UP) ? 'up' : (state.repeat & DOWN) ? 'down' : null;
      const button = which === null && (edge & 0x30) !== 0;
      // Triangle and Cross act through 0x254778 / 0x2547C0 (view mode 2, 0x251CF8): only the cursor, the scroll and the flag calls are compared
      compare(button ? 'input.button' : `input.${which ?? 'idle'}`, m, calls, button ? null : flags, button);
      if (which !== null) note(`input.${which} availability ${a[which]}${which === 'down' && m.sound === 0x254f7c ? ' (sound at 0x254F7C)' : ''}${state.ctl === 2 ? ' with 0x3706D0 == 2' : ''}`);
      if (which === null && !button) note(`input.idle flags ${flags}`);
    });

    // the held direction: frames from the press (the first frame the repeat word has the bit) to the next repeat
    let heldBit = 0;
    let lastRepeat = -1;
    ins.forEach(({ e }) => {
      const word = view(e).word(0x3707a0) & 0xf000;
      const repeat = view(e).word(0x3707ac) & 0xf000;
      if (word === 0 || word !== heldBit) { heldBit = word; lastRepeat = -1; }
      if (word !== 0 && repeat !== 0) { if (lastRepeat >= 0) cadence.push(e.r.captureFrame - lastRepeat); lastRepeat = e.r.captureFrame; }
    });

    // ---- the cursor around a page change ----
    events.forEach((e, i) => {
      if (e.n === 'enter') {
        const done = events[next(i, ['enterDone'])];
        const v = view(e);
        const rec = P0 + 0x1c0 * v.word(0x370728);
        const want = enterCursor({ first: v.word(rec + 0x198), saved: v.word(rec + 0x1ac) + (perturb ? 1 : 0) });
        note('enter');
        if (!done || view(done).word(0x3707c8) !== want) fail('enter', `page ${v.word(0x370728)}: first ${v.word(rec + 0x198)}, saved ${v.word(rec + 0x1ac)}, cursor ${done && view(done).word(0x3707c8)}, wanted ${want}`);
        else if (view(done).word(0x3707dc) !== 0 || view(done).word(0x3707e0) !== 0) fail('enter', `the words 0x3707DC and 0x3707E0 are not 0 after the entry`);
        else note(`enter ${want === v.word(rec + 0x1ac) ? 'restored the saved cursor' : 'took first'}`);
      }
      if (e.n === 'leave') {
        const d = view(events[next(i, ['leaveDone'])]);
        const v = view(e);
        const rec = P0 + 0x1c0 * v.word(0x370728);
        const fullPage = v.word(0x3706b0) !== 0 ? 21 : 26;
        note('leave');
        const wantSaved = v.word(0x3707c8) + (perturb ? 1 : 0);
        if (d.word(rec + 0x1ac) !== wantSaved) fail('leave', `the saved cursor ${d.word(rec + 0x1ac)}, wanted ${wantSaved}`);
        if (v.word(0x37072c) === fullPage) {
          const wantWords = [v.word(0x37072c) - 1, -1, v.word(rec + 0x124), v.word(rec + 0x128), v.word(rec + 0x1b4)];
          const gotWords = [d.word(0x37072c), d.word(0x370734), d.word(0x370750), d.word(0x370754), d.word(0x37074c)];
          note('leave.words');
          if (JSON.stringify(wantWords) !== JSON.stringify(gotWords)) fail('leave', `the words 0x37072C, 0x370734, 0x370750, 0x370754, 0x37074C ${gotWords}, wanted ${wantWords}`);
        }
        if (e.r.gpr[31] === 0x242338) note('leave from the detail page return');
      }
    });

    // ---- the cursor across the detail page: the grid input does not run in view mode 2, and the return (0x242228)
    // writes no cursor: it is the same words on both sides, with no leave (0x252C48) or enter (0x2546D8) between
    ins.forEach(({ e, i }, k) => {
      const nextIn = ins[k + 1];
      const end = next(i, ['out']);
      if (!nextIn || end < 0 || nextIn.e.r.captureFrame - e.r.captureFrame <= 1) return;
      const page = view(e).word(0x370728);
      const rec = P0 + 0x1c0 * page;
      const mode = events.slice(i, nextIn.i).find((x) => x.n === 'ramp' && view(x).word(0x3706f8) === 2);
      note('cursor across a gap');
      if (!mode) { note('cursor across a gap: not in view mode 2'); return; }
      const kept = [view(events[end]).word(0x3707c8) + (perturb ? 1 : 0), view(events[end]).word(rec + 0x198)];
      const back = [view(nextIn.e).word(0x3707c8), view(nextIn.e).word(rec + 0x198)];
      const moved = events.slice(i, nextIn.i).filter((x) => x.n === 'enter' || x.n === 'leave');
      if (kept.join() !== back.join() || moved.length !== 0) fail('detail', `frames ${e.r.captureFrame}..${nextIn.e.r.captureFrame}: [cursor, first] ${kept} then ${back}, ${moved.length} enter or leave calls`);
      else note(`cursor kept over the detail page (${nextIn.e.r.captureFrame - e.r.captureFrame} frames)`);
    });

    // ---- the slide easing ----
    events.forEach((e, i) => {
      if (e.n !== 'ease') return;
      const v = view(e);
      const d = view(events[next(i, ['easeDone'])]);
      const want = easeStep({ slide: v.word(0x370858), pal: v.word(0x3706b0) !== 0, first: v.record.readInt32LE(0x198) });
      note('ease');
      const gotStep = { slide: d.word(0x370858), float: d.float(0x370854), dir: d.word(0x370888), base: d.word(0x370884) };
      if (!sameFloat(gotStep.float, want.float + (perturb ? 1 : 0)) || gotStep.slide !== want.slide || gotStep.dir !== want.dir || gotStep.base !== want.base) fail('ease', `frame ${e.r.captureFrame}: from slide ${v.word(0x370858)} got ${JSON.stringify(gotStep)}, wanted ${JSON.stringify(want)}`);
      else note(`ease ${want.slide === 0 && v.word(0x370858) === 0 ? 'at rest' : `slide ${v.word(0x370858)} -> ${want.slide}, direction word ${want.dir}`}`);
      if (events[i - 1]?.n === 'easeGate') note('ease.called from 0x254690');
    });
    note('ease.gate calls', events.filter((e) => e.n === 'easeGate').length);

    // ---- the appear counter of every record ----
    events.forEach((e, i) => {
      if (e.n !== 'loopHead') return;
      const tail = events[i + 1];
      if (tail?.n !== 'loopTail') return;
      const v = view(e);
      const flags = v.record.readInt32LE(0x90);
      if ((flags & 8) !== 0) { note('appear not modelled: flag 8'); return; }
      const count = v.record.readInt32LE(0xac);
      const want = appear({ flags, count: count + (perturb ? 1 : 0), index: e.r.gpr[17], base: v.word(0x370884), span: v.word(0x370860) === 2 ? 0x15 : 0x14, pal: v.word(0x3706b0) !== 0 });
      note('appear');
      const got = view(tail).record.readInt32LE(0xac);
      if (got !== want) fail('appear', `frame ${e.r.captureFrame} record ${e.r.gpr[17]}: flags ${hex(flags)}, counter ${count} -> ${got}, wanted ${want}`);
      else note(`appear ${want !== count ? 'counted' : 'kept'}${(flags & 4) === 0 ? ' (no flag 4)' : ''}`);
    });

    // ---- the right title ----
    events.forEach((e, i) => {
      if (e.n !== 'right') return;
      const end = next(i, ['rightEnd']);
      const calls = events.slice(i + 1, end).filter((x) => ['color', 'ratio', 'measure', 'measured', 'puts'].includes(x.n));
      const recordEvent = events.slice(i + 1, end).find((x) => x.n === 'rightRecord');
      const v = view(e);
      const frame = e.r.captureFrame;
      note('right title');
      if (!recordEvent) {
        if (v.byte(0x370761) === 0) fail('right title', `frame ${frame}: no record read and the byte 0x370761 is 0`);
        else note('right title.byte 0x370761 set: nothing drawn');
        return;
      }
      const record = view(recordEvent).record;
      const pointer = (v.word(0x370838 + 4 * v.word(0x370728)) + 0x6a0 * v.word(0x3707c8)) >>> 0;
      if (recordEvent.r.gpr[18] !== pointer) { fail('right title', `frame ${frame}: the record is ${hex(recordEvent.r.gpr[18])}, 0x370838 and 0x3707C8 give ${hex(pointer)}`); return; }
      const kind = record.readInt32LE(0xb0);
      if (kind === 0x13 || (record.readInt32LE(0x90) & 4) === 0) {
        note(`right title.record ${kind === 0x13 ? 'kind 0x13' : 'flag 4 clear'}: nothing drawn`);
        if (calls.length) fail('right title', `frame ${frame}: calls for a record that is not drawn`);
        return;
      }
      const mode = v.word(0x3706f8);
      if (mode === 2) { note('right title not modelled: mode 2 (verify_browser_detail_chrome.mjs)'); return; }
      const pal = v.word(0x3706b0) !== 0;
      const alpha = rightAlpha({ c: v.word(0x37072c), c3: v.word(0x370768), step: v.word(0x370734), appearCount: record.readInt32LE(0xac) + (perturb ? 1 : 0), pal });
      const width = v.word(0x1f0cb4);
      const s3 = v.word(0x370668) === 1 ? -14 : 0;
      const cut = (offset) => { const bytes = record.subarray(offset, offset + 0x30); const stop = bytes.indexOf(0); return (stop < 0 ? bytes : bytes.subarray(0, stop)).toString('latin1'); };
      const two = record.readInt32LE(0x128) === 2;
      const split = record.readInt32LE(0x12c);
      if (two && (split < 0 || split > 0x30)) { note('right title not modelled: break outside the first string'); return; }
      const first = two ? cut(0xbc).slice(0, split) : cut(0xbc);
      const second = two ? cut(0xbc + split) : '';
      const line = kind === 0x11 || kind === 0x12;
      const areaX = Math.trunc(width / 2) + 8;
      const areaW = width - 24 - areaX;
      const model = (function* () {
        yield { color: [1, alpha], ra: 0x2575a4 };
        for (let k = 2; k < 8; k++) {
          yield { ratio: bitsAt(0x2bd140 + 4 * k), ra: 0x24d4cc };
          const a1 = yield { measure: first, ra: 0x24d4d4 };
          if (a1 < areaW) {
            const b1 = yield { measure: second, ra: 0x24d4e8 };
            if (b1 < areaW) break;
          }
        }
        const scale = line ? 0x36fdb4 : 0x36fda4;
        for (const [text, y, ra] of [[first, s3 + 31, line ? 0x24d7e8 : 0x24d780], [second, s3 + 45, line ? 0x2575d4 : 0x2575f0]]) {
          const wide = yield { measure: text, ra: line ? 0x2140c8 : 0x214018 };
          yield { puts: text, pen: [areaX + areaW - wide, scaled(pal, y, scale)], area: [areaX, areaW], ra };
        }
        yield { ratio: 0x3f800000, ra: 0x257608 };
      })();
      let at = 0;
      let step = model.next();
      let bad = null;
      while (!step.done && !bad) {
        const op = step.value;
        const c = calls[at++];
        if (!c) { bad = `the console made no call where the model has ${JSON.stringify(op)}`; break; }
        const g = c.r.gpr;
        const ra = g[31];
        if (op.color) bad = c.n === 'color' && g[4] === op.color[0] && g[5] === op.color[1] && ra === op.ra ? null : `${c.n} colour (${g[4]}, ${g[5]}) from ${hex(ra)}, wanted ${op.color} from ${hex(op.ra)}`;
        else if (op.ratio !== undefined) bad = c.n === 'ratio' && (c.r.fpr[12] >>> 0) === op.ratio && ra === op.ra ? null : `${c.n} ratio ${hex(c.r.fpr[12])} from ${hex(ra)}, wanted ${hex(op.ratio)} from ${hex(op.ra)}`;
        else if (op.measure !== undefined) bad = c.n === 'measure' && cstr(c.r.mem[0].bytes) === op.measure && ra === op.ra ? null : `${c.n} measure of ${JSON.stringify(c.n === 'measure' ? cstr(c.r.mem[0].bytes) : '')} from ${hex(ra)}, wanted ${JSON.stringify(op.measure)} from ${hex(op.ra)}`;
        else {
          const own = c.n === 'puts' ? c.r.mem[1].bytes : null;
          const seen = own ? [cstr(c.r.mem[0].bytes), [own.readFloatLE(0x30), own.readFloatLE(0x34)].join(), [own.readInt32LE(0x14), own.readInt32LE(0x18)].join(), ra] : null;
          bad = seen && seen[0] === op.puts && seen[1] === op.pen.join() && seen[2] === op.area.join() && seen[3] === op.ra ? null : `${c.n} ${JSON.stringify(seen)}, wanted ${JSON.stringify(op.puts)} pen ${op.pen} area ${op.area} from ${hex(op.ra)}`;
        }
        if (op.measure !== undefined && !bad) {
          const result = calls[at++];
          if (result?.n !== 'measured') { bad = 'a measure without a result'; break; }
          step = model.next(result.r.gpr[2]);
        } else step = model.next();
      }
      if (!bad && at < calls.length) bad = `${calls.length - at} calls after the model's last`;
      if (bad) fail('right title', `frame ${frame}: ${bad}`);
      else { note('right title.compared'); note(`right title compared: mode ${mode}, c3 ${v.word(0x370768) !== 0 ? 'counting' : 'zero'}, alpha ${alpha === 0 ? 'zero' : alpha >= 128 ? 'full' : 'between'}${pal ? ', PAL' : ''}${line ? ', kind line' : ''}`); }
    });

    // ---- the guide slots in view mode 1 ----
    events.forEach((e, i) => {
      if (e.n !== 'ramp') return;
      if (events[i + 1]?.n !== 'rampRecord') return;
      const v = view(e);
      const stop = next(i, ['ramp']);
      const window = events.slice(i + 1, stop < 0 ? events.length : stop).filter((x) => ['callEnable', 'callDisable', 'callBoth'].includes(x.n) && (inside(x, RAMP) || x.r.gpr[31] === e.r.gpr[31]));
      note('ramp');
      if (v.word(0x3706f8) !== 1) { note(`ramp not modelled: view mode ${v.word(0x3706f8)}`); return; }
      const record = view(events[i + 1]).record;
      const e8ec = events[i + 2]?.n === 'rampDev' ? view(events[i + 2]).word(0x3708ec) : null;
      if (v.word(0x3706d0) === 2 && v.word(0x370740) === 1 && e8ec === null) { note('ramp not modelled: device 1 without 0x3708EC'); return; }
      const want = rampCalls({
        dialog: v.word(0x370820), e778: v.word(0x370778), e780: v.word(0x370780), e8f0: v.word(0x3708f0), ctl: v.word(0x3706d0), c: v.word(0x37072c) + (perturb ? 1 : 0), pal: v.word(0x3706b0) !== 0, busy: v.word(0x370604), b624: v.byte(0x370624),
        b760: v.byte(0x370760), b761: v.byte(0x370761), word: v.word(0x2bc9d0), device: v.word(0x370740), e8e8: v.word(0x3708e8), flags: record.readInt32LE(0x90), kind: record.readInt32LE(0xb0), entryRa: e.r.gpr[31],
        e8ec,
      });
      if (want === null) { note('ramp not modelled: device 10'); return; }
      const seen = window.map((x) => [x.n, x.r.gpr[4], x.n === 'callEnable' ? x.r.gpr[5] : 0, x.r.gpr[31]]);
      if (JSON.stringify(seen) !== JSON.stringify(want)) fail('ramp', `frame ${e.r.captureFrame}: calls ${JSON.stringify(seen.map((c) => [c[0], c[1], c[2], hex(c[3])]))}, wanted ${JSON.stringify(want.map((c) => [c[0], c[1], c[2], hex(c[3])]))}`);
      else {
        note('ramp.compared');
        note(`ramp slot 3 ${want.some((c) => c[0] === 'callEnable' && c[1] === 3) ? 'enabled' : 'disabled'}, kind ${record.readInt32LE(0xb0)}`);
        if (want.some((c) => c[0] === 'callEnable' && c[1] === 2)) note('ramp slot 2 enabled');
        if (v.word(0x3706d0) === 2) note(`ramp.focus compared: device ${v.word(0x370740)}, slot 3 ${want.some((c) => c[0] === 'callEnable' && c[1] === 3) ? 'enabled' : 'disabled'}, device row kind ${record.readInt32LE(0xb0)}`);
      }
    });

    // ---- the page change 0x250768: the control word, the colour targets and the words it writes ----
    events.forEach((e, i) => {
      if (e.n !== 'modeIn') return;
      const done = events[next(i, ['modeOut'])];
      if (!done) return;
      const v = view(e);
      const d = view(done);
      const words = (w, base, count) => Array.from({ length: count }, (_, k) => w.word(base + 4 * k));
      const mode = e.r.gpr[4];
      const want = pageMode({ mode, block: words(v, 0x3706d0, 10), tint: words(v, 0x2bd2c0, 8), e00: v.word(0x36fe00) });
      note('page change');
      if (want === null) {
        if (mode === 0 || mode === 2) fail('page change', `frame ${e.r.captureFrame}: mode ${mode} is not modelled`);
        else note(`page change mode ${mode}: not modelled`);
        return;
      }
      const got = { block: words(d, 0x3706d0, 10), tint: words(d, 0x2bd2c0, 8) };
      const wantBlock = want.block.map((w, k) => (perturb && k === 0 ? w + 1 : w));
      const kept = [0x3707c8, 0x370728, 0x370740, 0x3709a0].map((a) => [v.word(a), d.word(a)]);
      if (JSON.stringify(got.block) !== JSON.stringify(wantBlock) || JSON.stringify(got.tint) !== JSON.stringify(want.tint)) {
        fail('page change', `frame ${e.r.captureFrame}: mode ${mode} from ${v.word(0x3706d0)}: words ${got.block.map(hex)} colour ${got.tint}, wanted ${wantBlock.map(hex)} colour ${want.tint}`);
      } else if (kept.some(([before, after]) => before !== after)) fail('page change', `frame ${e.r.captureFrame}: the cursor, page, device or floor changed ${JSON.stringify(kept)}`);
      else note(`page change ${v.word(0x3706d0)} -> ${mode}${v.word(0x3706d0) === mode ? ' (same)' : ''} from ${hex(e.r.gpr[31])}`);
    });

    // ---- the colour 0x2BD2C0.. steps toward its targets, 2 per call from 0x250A40 (jal at 0x250AB8, return 0x250AC0) ----
    events.forEach((e, i) => {
      if (e.n !== 'tintIn' || e.r.gpr[31] !== 0x250ac0) return;
      const done = events[next(i, ['tintOut'])];
      if (!done) return;
      const lanes = (r, k) => [0, 4, 8, 12].map((o) => r.mem[k].bytes.readInt32LE(o));
      const current = lanes(e.r, 0);
      const want = tintStep(current.map((c) => c + (perturb ? 1 : 0)), lanes(e.r, 1), e.r.gpr[6]);
      const got = lanes(done.r, 0);
      note('colour step');
      if (JSON.stringify(got) !== JSON.stringify(want)) fail('colour step', `frame ${e.r.captureFrame}: ${current} toward ${lanes(e.r, 1)} by ${e.r.gpr[6]} gave ${got}, wanted ${want}`);
      else note(`colour step ${want.join() === current.join() ? 'at its targets' : 'moving'}`);
    });

    // ---- the right title is called once per frame unless the control word is 2 ----
    const frames = events.map((e, i) => ({ e, i })).filter((x) => x.e.n === 'titleFrame');
    frames.forEach(({ e, i }, k) => {
      if (k + 1 >= frames.length) return;
      const ctl = view(e).word(0x3706d0);
      const calls = events.slice(i + 1, frames[k + 1].i).filter((x) => x.n === 'right' && x.r.gpr[31] === 0x253940).length;
      note('title call');
      if (calls !== titleCalls(ctl) + (perturb ? 1 : 0)) fail('title call', `frame ${e.r.captureFrame}: control word ${ctl}, ${calls} calls of 0x257370 from 0x253940`);
      else note(`title call: control word ${ctl === 2 ? '2, not called' : `${ctl}, called`}`);
    });

    // ---- the leaving item's fade (0x257CDC): kept when the control word is 2 ----
    events.forEach((e, i) => {
      if (e.n !== 'gateIn') return;
      const done = events[next(i, ['gateOut'])];
      if (!done) return;
      const v = view(e);
      const alpha = asFloat(e.r.fpr[20]);
      const want = gateAlpha({ ctl: v.word(0x3706d0), alpha, c: v.word(0x37072c), w: v.word(0x370748), pal: v.word(0x3706b0) !== 0 });
      const got = asFloat(done.r.fpr[20]);
      note('item gate');
      if (!sameFloat(got, want + (perturb ? 1 : 0))) fail('item gate', `frame ${e.r.captureFrame}: alpha ${alpha} with control word ${v.word(0x3706d0)}, counter ${v.word(0x37072c)}, device word ${v.word(0x370748)} gave ${got}, wanted ${want}`);
      else note(`item gate: control word ${v.word(0x3706d0) === 2 ? '2, alpha kept' : `${v.word(0x3706d0)}, alpha faded`}, device word ${v.word(0x370748)}${v.word(0x3706b0) !== 0 ? ', PAL' : ''}`);
    });
    // the gate bytes 0x370770 + slot: set by 0x251C10 and cleared by 0x251CA8 in call order, all cleared by the leave
    // (0x252C48 ends in 0x251CF8); a frame with a Triangle or Cross press leaves through 0x254778, not probed
    ins.forEach(({ e, i }, k) => {
      const nextIn = ins[k + 1];
      if (!nextIn || (view(e).word(0x3707a4) & 0x30) !== 0) return;
      const calls = events.slice(i + 1, nextIn.i).filter((x) => ['callEnable', 'callDisable', 'callBoth', 'leave'].includes(x.n));
      if (calls.some((x) => x.n === 'callBoth')) return;
      const want = [0, 1, 2, 3].map((g) => view(e).byte(0x370770 + g));
      calls.forEach((x) => {
        if (x.n === 'leave') want.fill(0);
        else want[x.r.gpr[4]] = x.n === 'callEnable' ? 1 : 0;
      });
      note('guide gate bytes');
      const gotBytes = [0, 1, 2, 3].map((g) => view(nextIn.e).byte(0x370770 + g));
      const shown = want.map((b) => b + (perturb ? 1 : 0));
      if (gotBytes.join() !== shown.join()) fail('guide gate bytes', `frame ${nextIn.e.r.captureFrame}: ${gotBytes} wanted ${shown}`);
      else if (want[3] === 1 && calls.some((x) => x.r.gpr[4] === 3)) note('guide gate bytes: slot 3 set by 0x251C10');
      if (calls.some((x) => x.n === 'leave')) note('guide gate bytes: cleared by the leave');
    });
  }
  return { failures, counts, cadence };
}

if (process.argv[2] && process.argv[1].endsWith('verify_browser_save_cursor.mjs')) {
  const files = process.argv.slice(2).filter((a) => !a.startsWith('--'));
  const { failures, counts, cadence } = verify(files);
  const control = verify(files, { perturb: true });
  for (const [key, n] of Object.entries(counts)) console.log(`${key}: ${n}`);
  for (const failure of failures.slice(0, 40)) console.log(`DIFFERENT ${failure}`);
  if (cadence.length) console.log(`repeat cadence: frames between the repeats of a held direction ${cadence.join(',')}`);
  const controlBad = Object.entries(control.counts).filter(([key]) => key.endsWith('.different')).reduce((a, [, n]) => a + n, 0);
  console.log(`control: the perturbed words give ${controlBad} differences (must be more than 0)`);
  const wanted = ['ease', 'appear', 'right title.compared', 'guide gate bytes'];
  const missing = wanted.filter((key) => !counts[key]);
  if (!['closed', 'blocked', 'idle', 'left', 'right', 'up', 'down', 'button', 'circle'].some((d) => counts[`input.${d}`])) missing.push('input');
  const ok = failures.length === 0 && missing.length === 0 && controlBad > 0;
  console.log(`verdict: ${ok ? 'FOUND the save grid cursor' : `PARTIAL ${failures.length} different, nothing compared for: ${missing.join(', ') || '-'}${controlBad > 0 ? '' : ', the control found nothing'}`}`);
}
