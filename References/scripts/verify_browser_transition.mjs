// The Browser's page transition (root <-> memory card page), per frame, bit for bit.
//
//                      HDD OSD 1.10U   ROM 2.30
//   tick               0x00253488      (see A.tick)   page-in counter, E8 counter, angle, counter; at page-in 0 the page swap and the
//                                                     calls that follow; at full the deferred leave
//   swap               0x002533F0                     page := (page == 0), step := 1, [0x370740] := [0x370748], [0x370744] := [0x37074C]
//   entry              0x002555F8                     the page record's position vector and the slide start 0x00252A80
//   leave start        0x00252B68 / 0x002528D8        Cross: byte 1, step -1, counter - 1, the leaving item's flag 0x400 and the
//                                                     page's slide target
//   page matrix        0x00254578 (from 0x00254680)   P+0x30 = TransMatrix(RotMatrix(I, rot), pos); the eases 0x0024DB60
//   item pose          0x00257860, 0x002577A8         angles, grid cell, slide, scale, depth
//   0x400 writers      0x00252DD8, 0x00252E50 (from 0x00252EE8), 0x00252F10, 0x00252F80 (from 0x00253018)
//
// Every input is what the console had in memory at the entry of a function (probes); every output is recomputed from the
// instructions and compared, byte for byte, with the memory at the function's end. What a function does not write is
// compared too: a changed byte the model does not explain is a failure.
// A capture whose name contains -stim- has state written by memory writes; every other capture is natural.
// CLOCK_BUILD=hdd|rom [CLOCK_VIDEO=pal] node verify_browser_transition.mjs <trace.jsonl>...
import { readTraceFor, probesOf, only, add, sub, mul, div, f, toInt } from '../lib/index.mjs';
import { pick, range, pc, BUILD_NAME } from './builds.mjs';
import { rotMatrix, transMatrix, unit, subVector, combine } from '../model/opening-lib.mjs';

const P0 = pick({ hdd: 0x2bd420, rom: 0x2ada20 });
const STRIDE = pick({ hdd: 0x1c0, rom: 0x160 });
// the page record: the grid columns, the saved cursor, the first visible item (HDD OSD only), the record count
const PO = pick({ hdd: { cols: 0x1a4, cur: 0x1ac, first: 0x198, count: 0x1a0 }, rom: { cols: 0x144, cur: 0x14c, first: 0, count: 0x140 } });
const A = pick({
  hdd: {
    page: 0x370728, pageIn: 0x37072c, count: 0x370730, step: 0x370734, countStep: 0x370738, byte: 0x37073c, device: 0x370740,
    device2: 0x370744, kindN: 0x370748, kindN2: 0x37074c, kindO: 0x370750, kindO2: 0x370754, kindP: 0x370758, kindP2: 0x37075c,
    pal: 0x3706b0, angle: 0x370850, counter: 0x37084c, delta: 0x36fe6c, busy: 0x370604, state: 0x3705fc, b98: 0x370b98, query: 0x1f0d54,
    deferred: 0x370775, clear: 0x370770, bases: 0x370838, cursor: 0x3707c8, camera: 0x2bb2c0, sel440: 0x370440, selected: 0x370450,
    status: 0x370764, statusByte: 0x370761, cnt: 0x370768, gate: 0x370820, recCount: 0x370600, first: 0x3707b0,
  },
  rom: {
    page: 0x2c8cc8, pageIn: 0x2c8ccc, count: 0x2c8cd0, step: 0x2c8cd4, countStep: 0x2c8cd8, byte: 0x2c8cdc, device: 0x2c8ce4,
    device2: 0x2c8ce8, kindN: 0x2c8cec, kindN2: 0x2c8cf0, kindO: 0x2c8cf4, kindO2: 0x2c8cf8,
    pal: 0x2c8c08, angle: 0x2c8db8, counter: 0x2c8db4, delta: 0x2c8474, busy: 0x2c8b3c, b98: 0x2c8d20, query: 0x1f0cf4, word29c400: 0x29c400,
    deferred: 0x2c8d0d, bases: 0x2c8da8, cursor: 0x2c8d64, sel440: 0x2c8a38, selected: 0x2c8a2c,
    status: 0x2c8d00, statusByte: 0x2c8cfd, cnt: 0x2c8d04, gate: 0x2c8b5c, recCount: 0x2c8b38,
  },
});
// the words the pose reads
const G = pick({
  hdd: { ctl: 0x3706d0, v6f8: 0x3706f8, m860: 0x370860, f880: 0x370880, f854: 0x370854, i858: 0x370858, w85c: 0x37085c, i870: 0x370870, i884: 0x370884, sel45c: 0x37045c, sel48c: 0x37048c, fea4: 0x36fea4, feA8: 0x36fea8, feAC: 0x36feac },
  rom: { ctl: 0x2c8c28, v6f8: 0x2c8ce0, f880: 0x2c8de4, f854: 0x2c8dbc, i858: 0x2c8dc0, w85c: 0x2c8dc4, i870: 0x2c8dd4, i884: 0x2c8de8, sel45c: 0x2c8a3c, fea4: 0x2c850c, feA8: 0x2c8510, feAC: 0x2c8514 },
});
// the constants the setters, the leave and the entry read: HDD OSD address (0x0036FExx) -> the build's address
const KM = pick({
  hdd: (a) => a,
  rom: (a) => ({ 0x36fe34: 0x2c8440, 0x36fe3c: 0x2c8444, 0x36fe40: 0x2c8448, 0x36fe44: 0x2c844c, 0x36fe48: 0x2c8450, 0x36fe4c: 0x2c8454, 0x36fe50: 0x2c8458, 0x36fe54: 0x2c845c, 0x36fe58: 0x2c8460, 0x36fe5c: 0x2c8464, 0x36fe60: 0x2c8468, 0x36fe64: 0x2c846c, 0x36fe68: 0x2c8470, 0x36fe8c: 0x2c848c })[a],
});
// the slide words 0x2544A8 clears, and the matrix words the page matrix reads
const SLIDE = pick({ hdd: [0x3707b8, 0x3707bc, 0x3707dc, 0x3707e0, 0x3707e4, 0x3707e8, 0x3707ec], rom: [0x2c8d44, 0x2c8d48, 0x2c8d78, 0x2c8d7c, 0x2c8d80, 0x2c8d84, 0x2c8d88] });
const MATRIX_WORDS = pick({ hdd: 0x3707dc, rom: 0x2c8d78 });
// what differs in the code (read from both builds)
const RULE = pick({
  hdd: {
    wrapTick: true, tickBusyBoth: true, stateGate: true,
    leaveSetter: (k) => ((k - 2) >>> 0) >= 8 && k < 12,
    wide: (k) => ((k - 2) >>> 0) < 8 || k === 1 || k >= 12,
    ctlSkip: (g) => g.ctl === 2, last: 3, window: true, detail: (g) => g.sel440 === 1 || g.sel440 === 6, detail48c: true,
  },
  rom: {
    wrapTick: false, tickBusyBoth: false, stateGate: false,
    leaveSetter: (k) => ((k - 2) >>> 0) >= 8,
    wide: (k) => ((k - 2) >>> 0) < 8,
    ctlSkip: (g) => g.ctl !== 0, last: 2, window: false, detail: (g) => g.sel440 === 1, detail48c: false,
  },
});

const K1 = pick({ hdd: [0x36fe34, 0x40], rom: [0x2c8440, 0x40] });
const K2 = pick({ hdd: [0x36fe84, 0x10], rom: [0x2c8484, 0x10] });
const K3 = pick({ hdd: [0x36fea4, 0xc], rom: [0x2c850c, 0xc] });
const WRAP = pick({ hdd: [0x36fdc0, 0x1c], rom: [0x2c83b0, 0x14] });
const WRAP_D = pick({ hdd: [0x36fdc0, 0x1c], rom: [0x2c5768, 8] });
const GLOBALS = pick({ hdd: [0x370728, 0x60], rom: [0x2c8cc8, 0x60] });
const PAGES = [P0, 2 * STRIDE];
const SPEC = pick({
  hdd: [
    ['tick', 0x253488, [GLOBALS, [0x3706b0, 4], [0x370848, 0x10], [0x36fe6c, 4], [0x370604, 4], [0x3705fc, 8], [0x370b98, 4], [0x1f0d54, 4], WRAP, [0x2bb2c0, 0x10], [0x370760, 0x10], [0x370820, 4]]],
    ['tickEnd', 0x253760, [GLOBALS, [0x370848, 0x10], [0x370440, 0x20], [0x370838, 8], [0x370760, 0x10], [0x370600, 8], PAGES]],
    ['swap', 0x2533f0, []],
    ['enter', 0x2555f8, []],
    ['enterMid', 0x25561c, ['s0:0x1c0', K2]],
    ['enterEnd', 0x255698, ['s0:0x1c0']],
    ['restore', 0x253018, []],
    ['crossStart', 0x252b68, [GLOBALS, PAGES, 'a0:0x6a0', [0x3707c8, 4]]],
    ['crossEnd', 0x252c30, [GLOBALS, [0x3707b0, 4], PAGES]],
    ['circleStart', 0x252c48, []],
    ['busyPath', 0x249ab8, []], ['devicePath', 0x246f68, []],
    ['matrix', 0x254578, [PAGES, [0x3707dc, 0x14]]],
    ['matrixEnd', 0x254670, [PAGES]],
    ['leaveIn', 0x252938, ['s1:0x20', PAGES, K1]],
    ['leaveOut', 0x252998, [PAGES, [0x3707b8, 0x40]]],
    ['slideIn', 0x252a80, [PAGES, K1]],
    ['slideOut', 0x255660, [PAGES, [0x3707b8, 0x40]]],
    ['pose', 0x257860, ['a0:0x6a0', 'a1:0x1c0', [0x370728, 0x30], [0x370850, 0x40], [0x3706b0, 4], [0x3706d0, 4], [0x3706f8, 4], [0x3707c8, 4], [0x370440, 0x60], K3, WRAP]],
    ['poseEnd', 0x257f9c, ['s1:0x6a0']],
    ['setA', 0x252dd8, ['a0:0x6a0', K1]], ['setAEnd', 0x252e38, ['s0:0x6a0']],
    ['setB', 0x252e50, ['a0:0x6a0', K1]], ['setBEnd', 0x252ed4, ['s1:0x6a0']],
    ['setC', 0x252f10, ['a0:0x6a0', K1]], ['setCEnd', 0x252f70, ['s0:0x6a0']],
    ['setD', 0x252f80, ['a0:0x6a0', K1]], ['setDEnd', 0x253004, ['s0:0x6a0']],
  ],
  rom: [
    ['tick', 0x24d120, [GLOBALS, [0x2c8c08, 4], [0x2c8db4, 8], [0x2c8474, 4], [0x2c8b3c, 4], [0x2c8b5c, 4], WRAP, WRAP_D, [0x1f0cf4, 4], [0x29c400, 4]]],
    ['tickEnd', 0x24d404, [GLOBALS, [0x2c8db4, 8], [0x2c8a2c, 0x14], [0x2c8da8, 8], [0x2c8b38, 8], PAGES]],
    ['swap', 0x24d0a0, []],
    ['enter', 0x24f8d8, []],
    ['enterMid', 0x24f8fc, ['s0:0x160', K2]],
    ['enterEnd', 0x24f978, ['s0:0x160']],
    ['restore', 0x24ca70, []],
    ['crossStart', 0x24c5d8, [GLOBALS, PAGES, 'a0:0x6a0', [0x2c8d64, 4]]],
    ['crossEnd', 0x24c68c, [GLOBALS, PAGES]],
    ['circleStart', 0x24c6a8, []],
    ['busyPath', 0x24f410, []], ['devicePath', 0x2405f0, []],
    ['matrix', 0x24dee8, [PAGES, [0x2c8d78, 0x14]]],
    ['matrixEnd', 0x24dfe0, [PAGES]],
    ['leaveIn', 0x24c3c8, ['s1:0x20', PAGES, K1]],
    ['leaveOut', 0x24c428, [PAGES, [0x2c8d44, 0x48]]],
    ['slideIn', 0x24c450, [PAGES, K1]],
    ['slideOut', 0x24f940, [PAGES, [0x2c8d44, 0x48]]],
    ['pose', 0x252558, ['a0:0x6a0', 'a1:0x160', [0x2c8cc8, 0x40], [0x2c8c08, 4], [0x2c8c28, 4], [0x2c8d64, 4], [0x2c8db4, 0x38], [0x2c8a2c, 0x14], K3, WRAP, WRAP_D]],
    ['poseEnd', 0x252c70, ['s0:0x6a0']],
    ['setA', 0x24c838, ['a0:0x6a0', K1]], ['setAEnd', 0x24c898, ['s0:0x6a0']],
    ['setB', 0x24c8b0, ['a0:0x6a0', K1]], ['setBEnd', 0x24c934, ['s1:0x6a0']],
    ['setC', 0x24c968, ['a0:0x6a0', K1]], ['setCEnd', 0x24c9c8, ['s0:0x6a0']],
    ['setD', 0x24c9d8, ['a0:0x6a0', K1]], ['setDEnd', 0x24ca5c, ['s0:0x6a0']],
  ],
});
export const PROBES = SPEC.map(([, address, regions]) => ({ pc: pc(address), ranges: regions.map((r) => (typeof r === 'string' ? r : range(r[0], r[1]))) }));
const NAMES = SPEC.map(([name]) => name);

// ---- reading a probe record ----
const views = new WeakMap();
function view(r) {
  if (views.has(r)) return views.get(r);
  const find = (address, length) => {
    for (const e of r.mem) if (address >= e.address && address + length <= e.address + e.bytes.length) return e.bytes.subarray(address - e.address, address - e.address + length);
    throw new Error(`0x${address.toString(16)} (${length}) is not in the record at 0x${r.pc.toString(16)}`);
  };
  const v = {
    word: (a) => find(a, 4).readInt32LE(0),
    float: (a) => find(a, 4).readFloatLE(0),
    byte: (a) => find(a, 1)[0],
    bytes: find,
    blob: (k) => r.mem[k].bytes,
    gpr: (k) => Number(r.gpr[k]) | 0,
    gprU: (k) => Number(r.gpr[k]) >>> 0,
  };
  views.set(r, v);
  return v;
}
const W = (b, o) => b.readInt32LE(o);
const F = (b, o) => b.readFloatLE(o);
const setW = (b, o, x) => b.writeInt32LE(x | 0, o);
const setF = (b, o, x) => b.writeFloatLE(x, o);
const lanes = (b, o) => [F(b, o), F(b, o + 4), F(b, o + 8), F(b, o + 12)];
const setLanes = (b, o, v) => v.forEach((x, i) => setF(b, o + 4 * i, x));
const hex = (n) => (n >>> 0).toString(16);

// ---- the arithmetic of the functions, from their instructions ----

// 0x0024DFA8: clamp(x, lo, hi)
const clamp = (x, lo, hi) => (x < lo ? lo : hi < x ? hi : x);

// 0x0024DFC8: wrap an angle to [-pi, pi] (HDD OSD); K are the seven words at 0x0036FDC0
function wrapAngle(x, K) {
  let y = x;
  if (0 < x ? K[0] < x : K[1] < -x) y = sub(x, mul(f(toInt(div(x, K[2]))), K[2]));
  if (K[3] < y) return sub(y, K[4]);
  if (y < K[5]) return add(y, K[6]);
  return y;
}
// HDD OSD: seven words at 0x0036FDC0. ROM 2.30 0x00247AE8: the threshold is the double (float 2*pi) at 0x002C5768, then five words at 0x002C83B0
const wrapK = (v) => (BUILD_NAME.startsWith('HDD') ? [0, 1, 2, 3, 4, 5, 6].map((i) => v.float(WRAP[0] + 4 * i)) : [v.bytes(WRAP_D[0], 8).readDoubleLE(0), v.bytes(WRAP_D[0], 8).readDoubleLE(0), ...[0, 1, 2, 3, 4].map((i) => v.float(WRAP[0] + 4 * i))]);

// 0x0024DA40 / 0x0024DB60: one step of the ease of a vector toward its target over n frames
const easeLane = (cur, target, n) => { const m = n > 0 ? n : 1; return sub(target, div(mul(sub(target, cur), f(m - 1)), f(m))); };

// 0x00254578: the page record after one tick (position P+0, rotation P+0x10, matrix P+0x30, the eased vectors P+0xD0, P+0xE0).
// words: the floats at 0x3707DC, 0x3707E0, 0x3707E4, 0x3707E8, 0x3707EC
function pageTick(P, words) {
  const out = Buffer.from(P);
  const mode = W(P, 0x10c);
  let d = [F(P, 0xd0), F(P, 0xd4), F(P, 0xd8)];
  let e = [F(P, 0xe0), F(P, 0xe4), F(P, 0xe8)];
  if (mode === 1 || mode === 0) {
    const ne = mode === 1 ? W(P, 0x118) : 16;
    const nd = mode === 1 ? W(P, 0x11c) : 24;
    e = e.map((x, i) => easeLane(x, F(P, 0x80 + 4 * i), ne));
    d = d.map((x, i) => easeLane(x, F(P, 0x70 + 4 * i), nd));
    [0, 1, 2].forEach((i) => { setF(out, 0xe0 + 4 * i, e[i]); setF(out, 0xd0 + 4 * i, d[i]); });
  }
  const rot = [sub(e[0], words[0]), e[1], add(e[2], words[1])];
  const pos = [d[0], add(d[1], words[4]), sub(d[2], words[2])];
  setF(out, 0x10, rot[0]); setF(out, 0x14, rot[1]); setF(out, 0x18, rot[2]);
  setF(out, 0x0, pos[0]); setF(out, 0x4, pos[1]); setF(out, 0x8, pos[2]);
  const m = transMatrix(rotMatrix(unit(), [rot[0], rot[1], rot[2], F(P, 0x1c)]), [pos[0], pos[1], pos[2], F(P, 0xc)]);
  m.forEach((row, i) => setLanes(out, 0x30 + 16 * i, row));
  return { out, mode };
}

// 0x002577A8: the angles of an item that has flag 0x400, over 26 frames (PAL 21)
function interpolate(item, pal) {
  const n = W(item, 0x69c) + 1;
  setW(item, 0x69c, n);
  const t = div(f(n), pal ? 21 : 26);
  const a = [F(item, 0x70), F(item, 0x74), F(item, 0x78)];
  const d = [F(item, 0x80), F(item, 0x84), F(item, 0x88)];
  [0, 1, 2].forEach((i) => setF(item, 4 * i, add(a[i], mul(d[i], t))));
  if (n === (pal ? 21 : 26)) setW(item, 0x90, W(item, 0x90) & ~0x400);
}

// 0x00257860: the pose of one item. g: the words it reads
function pose(item0, P, g, hit) {
  const out = Buffer.from(item0);
  const pal = g.pal !== 0;
  let flags = W(out, 0x90);
  let f20 = 1;
  if (flags & 0x400) { hit('angles: flag 0x400'); interpolate(out, pal); flags = W(out, 0x90); } else { hit('angles: plain'); setW(out, 4, 0); setF(out, 0, g.fea4); setW(out, 8, 0); }
  let s0 = g.index;
  const s2 = g.dir;
  let s4 = 0;
  let s5 = 0;
  if (RULE.window && g.m860 === 2 && s0 === 0x14) { s0 = 0x13; s4 = 1; hit('window: ready'); }
  setW(out, 0x18, 0);
  const cols = W(P, PO.cols);
  const cellX = (n) => add(add(add(-F(P, 0xf0), 3), 12), mul(f(n % cols), 24));
  const cellY = (n) => add(add(add(-F(P, 0xf4), 2), 12), mul(f((n - (n % cols)) / cols), 24));
  setF(out, 0x98, cellX(s0));
  setF(out, 0x9c, cellY(s0));
  if (flags & 0x800) { hit('angle: flag 0x800'); setF(out, 4, add(wrapAngle(g.f880, g.wrap), 0)); }
  let a1 = pal ? 7 : 8;
  const slide = g.i858;
  const f854 = g.f854;
  let x10;
  let y10;
  const general = () => { const n = s0 + s2; x10 = cellX(n); y10 = add(cellY(n), f854); };
  if (s2 === 0) {
    x10 = F(out, 0x98);
    y10 = add(F(out, 0x9c), f854);
    if (0 < f854) { if (s0 >= 0xf) { hit('slide: float up'); y10 = sub(y10, f854); a1 = pal ? -slide + 7 : -slide + 8; } else hit('slide: float up, near'); }
    else if (f854 < 0 && s0 < 5) { hit('slide: float down'); y10 = sub(y10, f854); a1 = slide + (pal ? 7 : 8); }
    else hit('slide: none');
  } else if (s2 > 0) {
    if (s0 >= 0xf) { hit('slide: forward, edge'); x10 = F(out, 0x98); y10 = F(out, 0x9c); a1 = pal ? -slide - 7 : -slide - 8; } else { hit('slide: forward'); general(); }
  } else if (s0 < 5) { hit('slide: back, edge'); x10 = F(out, 0x98); y10 = F(out, 0x9c); a1 = slide - (pal ? 7 : 8); } else { hit('slide: back'); general(); }
  setF(out, 0x10, x10);
  setF(out, 0x14, y10);
  if (flags & 4) { hit('flag 4'); f20 = pal ? mul(f20, div(f(a1), 7)) : mul(f20, mul(f(a1), 0.125)); }
  const w85c = g.w85c;
  if (w85c !== 0 && (flags & 0x10)) {
    hit('grid slide');
    if (g.m860 === 0) {
      if (W(out, 0x94) === g.i884 + 0x13 && g.v6f8 !== RULE.last) { f20 = div(mul(f20, f(g.i870 - w85c)), f(g.i870)); s5 = 1; hit('grid slide: last'); }
    } else if (s4 !== 0) { hit('grid slide: ready'); f20 = div(mul(f20, f(w85c)), f(g.i870)); }
    if (s5 === 0) {
      const f3 = F(out, 0x98);
      const f2 = F(out, 0x9c);
      const f6 = sub(F(out, 0xa0), f3);
      const f0 = sub(F(out, 0xa4), f2);
      setW(out, 0x18, 0);
      setF(out, 0x10, add(f3, div(mul(f6, f(w85c)), f(g.i870))));
      setF(out, 0x14, add(f2, div(mul(f0, f(w85c)), f(g.i870))));
      if (0 < f6) setF(out, 0x18, g.feA8);
      else if (f6 < 0) setF(out, 0x18, g.feAC);
    }
  }
  const c = g.pageIn;
  if (pal ? c < 0x15 : c < 0x1a) {
    if (W(P, 0x120) === g.page) {
      const cursorFactor = (kind) => {
        if (RULE.wide(kind)) { hit('transition: cursor wide'); return div(mul(f20, f((pal ? 0x1f : 0x27) - c)), pal ? 10 : 13); }
        hit('transition: cursor narrow');
        return div(mul(f20, f((pal ? 0x1a : 0x20) - c)), pal ? 5 : 6);
      };
      if (g.step < 0 && g.byte === 1) {
        if (W(out, 0x94) === g.cursor && !RULE.ctlSkip(g)) f20 = cursorFactor(g.kindN);
        else hit('transition: cross leave, other item');
      } else if (g.byte === 0) {
        if (g.step >= 0) { if (W(out, 0x94) === g.cursor) f20 = cursorFactor(g.kindO); else hit('transition: page in, other item'); }
        else {
          const ratio = div(f(c - (pal ? 10 : 13)), pal ? 10 : 13);
          if (ratio < 0) { hit('transition: circle leave, zero'); f20 = mul(f20, 0); } else { hit('transition: circle leave'); f20 = mul(f20, ratio); }
        }
      }
    }
  }
  const ac = W(out, 0xac);
  if (pal ? ac !== 14 : ac !== 16) { hit('appear ramp'); f20 = pal ? mul(f20, div(f(ac), 14)) : mul(f20, mul(f(ac), 0.0625)); }
  if (g.item === g.selected && RULE.detail(g)) {
    hit('detail item');
    if (RULE.detail48c && g.sel48c !== 0) f20 = 0;
    else f20 = mul(f20, div(f((pal ? 0x21 : 0x28) - g.sel45c), pal ? 33 : 40));
  }
  setF(out, 0x60, f20);
  setF(out, 0xa8, combine(g.matrix, lanes(out, 0x10))[2]);
  return out;
}

// 0x00252DD8, 0x00252E50, 0x00252F10, 0x00252F80: the flag 0x400 and the target the angles run to. K reads a constant.
function setter(which, item, K) {
  const out = Buffer.from(item);
  const neg = F(item, 0x10) < 0;
  setW(out, 0x90, W(out, 0x90) | 0x400);
  const base = lanes(item, 0);
  if (which === 'setA') {
    const v = base.slice();
    v[1] = add(v[1], K(0x36fe40));
    setLanes(out, 0x70, base);
    setLanes(out, 0x80, subVector(v, base));
  } else if (which === 'setB') {
    const local = neg ? [K(0x36fe44), K(0x36fe48), 0, 1] : [K(0x36fe4c), K(0x36fe50), 0, 1];
    setLanes(out, 0x70, base);
    setLanes(out, 0x80, subVector(local, base));
  } else if (which === 'setC') {
    setW(out, 0x78, 0);
    setLanes(out, 0x70, [K(0x36fe54), K(0x36fe58), 0, 1]);
    setLanes(out, 0x80, subVector([K(0x36fe54), 0, 0, 1], lanes(out, 0x70)));
  } else {
    const lo = neg ? [K(0x36fe60), K(0x36fe5c), 0, 1] : [K(0x36fe64), K(0x36fe68), 0, 1];
    setLanes(out, 0x70, lo);
    setLanes(out, 0x80, subVector([K(0x36fe5c), 0, 0, 1], lo));
  }
  setW(out, 0x69c, 0);
  return out;
}
// 0x00252EE8 (the Cross leave) and 0x00253018 (the return): which setter a kind word selects
const leaveSetter = (kind) => (RULE.leaveSetter(kind) ? 'setA' : 'setB');
const returnSetter = (kind) => (RULE.leaveSetter(kind) ? 'setC' : 'setD');

// ---- the verification ----
export function verify(files, { perturb = false } = {}) {
  const failures = [];
  const stats = new Map();
  const hits = new Map();
  const legs = [];
  const note = (section) => { if (!stats.has(section)) stats.set(section, { n: 0, bad: 0 }); return stats.get(section); };
  const check = (section, ok, detail) => {
    const s = note(section);
    s.n += 1;
    if (!ok) { s.bad += 1; if (failures.length < 14) failures.push(`${section}: ${detail()}`); }
  };
  const hit = (name) => hits.set(name, (hits.get(name) ?? 0) + 1);
  const diffBytes = (a, b) => { const out = []; for (let i = 0; i < a.length && out.length < 6; i++) if (a[i] !== b[i]) out.push(`+0x${hex(i)} ${a[i].toString(16)}!=${b[i].toString(16)}`); return out.join(' '); };
  const same = (section, want, got, label) => {
    const w = Buffer.from(want);
    if (perturb) w[0] ^= 1;
    check(section, w.equals(got), () => `${label} ${diffBytes(w, got)}`);
  };

  for (const file of files) {
    const trace = readTraceFor(file, PROBES);
    if (!trace.complete) throw new Error(`${file}: ${trace.reason}`);
    const lists = probesOf(trace, PROBES);
    const by = new Map(NAMES.map((n, k) => [n, lists[k]]));
    const order = new Map(only(trace, PROBES).map((r, i) => [r, i]));
    const at = (r) => order.get(r);
    const nextOf = (name, r, limit = Infinity) => { const o = at(r); return by.get(name).find((x) => at(x) > o && at(x) < limit); };
    const frameOf = (r) => r.captureFrame;
    const ticks = by.get('tick');
    ticks.forEach((t, k) => {
      const limit = k + 1 < ticks.length ? at(ticks[k + 1]) : Infinity;
      const end = nextOf('tickEnd', t, limit);
      if (!end) return;
      const v = view(t);
      const x = view(end);
      const pal = v.word(A.pal) !== 0;
      const full = pal ? 21 : 26;
      const c = v.word(A.pageIn);
      const step = v.word(A.step);
      const cNew = clamp(c + step, 0, full);
      const nNew = clamp(v.word(A.count) + v.word(A.countStep), 0, pal ? 25 : 30);
      const byte = v.byte(A.byte);
      const busy = v.word(A.busy);
      const deferredLeave = cNew === full && cNew !== 0 && v.word(A.device) !== 0 && v.byte(A.deferred) === 1;
      // the leave start (HDD OSD 0x00252C48, ROM 0x0024C6A8) stores page-in - 1 and step -1 (its remaining effects are not modelled)
      const wantC = (deferredLeave ? cNew - 1 : cNew) + (perturb ? 1 : 0);
      check('tick counters', x.word(A.pageIn) === wantC && x.word(A.count) === nNew && x.word(A.counter) === ((v.word(A.counter) + 1) | 0),
        () => `frame ${frameOf(t)}: page-in ${x.word(A.pageIn)} want ${cNew}, count ${x.word(A.count)} want ${nNew}, counter ${x.word(A.counter)} want ${v.word(A.counter) + 1}`);
      const angle = RULE.wrapTick ? wrapAngle(add(v.float(A.angle), v.float(A.delta)), wrapK(v)) : add(v.float(A.angle), v.float(A.delta));
      check('tick angle', Object.is(x.float(A.angle), perturb ? add(angle, 1) : angle), () => `frame ${frameOf(t)}: angle ${x.float(A.angle)} want ${angle}`);
      if (A.camera) check('tick camera', [0, 4, 8, 12].every((o, i) => v.word(A.camera + o) === (i === 3 ? 0x3f800000 : 0) + (perturb ? 1 : 0)), () => `frame ${frameOf(t)}: the camera is not (0, 0, 0, 1)`);
      const calls = ['swap', 'enter', 'restore', 'circleStart', 'busyPath', 'devicePath'].flatMap((name) => by.get(name).filter((r) => at(r) > at(t) && at(r) < at(end)).map((r) => ({ name, r })));
      calls.sort((a, b) => at(a.r) - at(b.r));
      const got = calls.map((e) => e.name).join(' ');
      const want = perturb ? ['swap'] : [];
      let swapped = false;
      if (cNew === 0) {
        const doSwap = () => { want.push('swap', 'enter'); swapped = true; };
        const devicePath = RULE.stateGate
          ? v.word(A.device) === 10 && v.word(A.query) !== 2 && v.word(A.query) !== 0xff
          : v.word(A.device) === 1 && (v.word(A.word29c400) === 0x64 ? v.word(A.query) === 1 : v.word(A.query) !== 2 && v.word(A.query) !== 0xff);
        if (byte === 1) { if (busy === 0 || busy === 2) doSwap(); }
        else if (busy === 0 || (RULE.tickBusyBoth && busy === 2)) {
          if (v.byte(A.b98) !== 0) { if (!RULE.stateGate || v.word(A.state) >>> 0 < 2) want.push('busyPath'); }
          else if (devicePath) want.push('devicePath');
          else { doSwap(); want.push('restore'); }
        }
        check('tick leave end', x.word(A.sel440) === -1 + (perturb ? 1 : 0) && x.word(A.selected) === 0, () => `frame ${frameOf(t)}: sel440 ${x.word(A.sel440)}, selected ${x.word(A.selected)}`);
        hit(`page-in 0: byte ${byte}, busy ${busy} -> ${want.join(' + ') || 'wait'}`);
      } else if (deferredLeave) { want.push('circleStart'); if (!RULE.stateGate) want.push('busyPath'); hit('deferred leave'); }
      check('tick calls', RULE.stateGate && deferredLeave ? got.startsWith('circleStart') : want.join(' ') === got, () => `frame ${frameOf(t)}: calls [${got}] want [${want.join(' ')}] (page-in ${c} -> ${cNew}, byte ${byte}, busy ${busy})`);
      if (swapped) {
        check('swap', x.word(A.page) === (v.word(A.page) === 0 ? 1 : 0) + (perturb ? 1 : 0) && x.word(A.step) === 1 && x.word(A.device) === v.word(A.kindN) && x.word(A.device2) === v.word(A.kindN2),
          () => `frame ${frameOf(t)}: page ${x.word(A.page)} (was ${v.word(A.page)}), step ${x.word(A.step)}, device ${x.word(A.device)} ${x.word(A.device2)}, wanted ${v.word(A.kindN)} ${v.word(A.kindN2)}`);
        const enter = calls.find((e) => e.name === 'enter');
        check('enter argument', view(enter.r).gprU(4) === P0 + STRIDE * x.word(A.page) + (perturb ? 4 : 0), () => `frame ${frameOf(t)}: a0 0x${hex(view(enter.r).gprU(4))}, page ${x.word(A.page)}`);
        const restore = calls.find((e) => e.name === 'restore');
        if (restore) {
          const enterEnd = nextOf('enterEnd', enter.r, at(end));
          const cursor = W(view(enterEnd).blob(0), PO.cur);
          const item = (x.word(A.bases + 4 * x.word(A.page)) + 0x6a0 * cursor) >>> 0;
          const rv = view(restore.r);
          check('restore arguments', rv.gprU(4) === item + (perturb ? 4 : 0) && rv.gpr(5) === x.word(A.kindO), () => `frame ${frameOf(t)}: a0 0x${hex(rv.gprU(4))} want 0x${hex(item)}, a1 ${rv.gpr(5)} want ${x.word(A.kindO)}`);
          const setNext = by.get('setC').concat(by.get('setD')).filter((r) => at(r) > at(restore.r) && at(r) < at(end)).sort((a, b) => at(a) - at(b))[0];
          const wantName = returnSetter(rv.gpr(5));
          const gotName = setNext ? (by.get('setC').includes(setNext) ? 'setC' : 'setD') : 'none';
          check('restore setter', gotName === (perturb ? 'none' : wantName) && view(setNext).gprU(4) === rv.gprU(4), () => `frame ${frameOf(t)}: ${gotName} want ${wantName}`);
        }
      } else check('no swap', x.word(A.page) === v.word(A.page) + (perturb ? 1 : 0) && x.word(A.step) === (deferredLeave ? -1 : step), () => `frame ${frameOf(t)}: page or step changed without a swap`);
      // the status counter 0x370764, the counter 0x370768 and the record count 0x370600 (0x2536A0..0x25375C)
      const p764 = swapped ? 0 : v.word(A.status);
      const want764 = x.byte(A.statusByte) !== 0 ? (p764 + 1 < (pal ? 50 : 60) ? p764 + 1 : (pal ? 50 : 60)) : (p764 === 0 ? 0 : Math.max(p764 - 1, 0));
      check('tick status counter', x.word(A.status) === want764 + (perturb ? 1 : 0), () => `frame ${frameOf(t)}: status counter ${x.word(A.status)}, wanted ${want764}`);
      if (v.word(A.gate) === 0) {
        check('tick counter 0x370768', x.word(A.cnt) === Math.max(v.word(A.cnt) - 1, 0) + (perturb ? 1 : 0), () => `frame ${frameOf(t)}: counter ${x.word(A.cnt)} from ${v.word(A.cnt)}`);
      } else hit('tick: gate word set (not modelled)');
      if (x.word(A.busy) === 0) {
        check('tick record count', x.word(A.recCount) === W(x.bytes(P0 + STRIDE * x.word(A.page), STRIDE), PO.count) + (perturb ? 1 : 0), () => `frame ${frameOf(t)}: record count ${x.word(A.recCount)}`);
      }
      const label = step < 0 ? (byte === 1 ? 'cross leave' : 'circle leave') : step > 0 ? (v.word(A.device) === 0 ? 'root enter' : 'card enter') : 'idle';
      if (step < 0 ? c > 0 : step > 0 ? c < full : false) {
        const last = legs[legs.length - 1];
        if (last && last.file === file && last.label === label && last.last === k - 1) { last.n += 1; last.last = k; last.to = cNew; } else legs.push({ file, label, n: 1, first: frameOf(t), last: k, from: c, to: cNew });
      }
    });

    // the page matrix, every frame
    by.get('matrix').forEach((m) => {
      const e = nextOf('matrixEnd', m);
      if (!e) return;
      const v = view(m);
      const page = v.gpr(4);
      const words = [0, 1, 2, 3, 4].map((i) => v.float(MATRIX_WORDS + 4 * i));
      const { out, mode } = pageTick(v.bytes(P0 + STRIDE * page, STRIDE), words);
      hit(`page matrix: mode ${mode}`);
      same('page matrix', out, view(e).bytes(P0 + STRIDE * page, STRIDE), `frame ${frameOf(m)} page ${page}`);
      const other = P0 + STRIDE * (1 - page);
      same('page matrix: the other page', v.bytes(other, STRIDE), view(e).bytes(other, STRIDE), `frame ${frameOf(m)}`);
    });

    // the Cross leave start: the counters, then the page's slide target
    by.get('crossStart').forEach((s) => {
      const e = nextOf('crossEnd', s);
      if (!e) return;
      const v = view(s);
      const x = view(e);
      const item = v.blob(2);
      const P = v.bytes(P0 + STRIDE * v.word(A.page), STRIDE);
      const kindFrom = BUILD_NAME.startsWith('HDD') ? P : null;
      const pointsAtPage = BUILD_NAME.startsWith('HDD') || W(item, 0x114) === ((P0 + STRIDE * v.word(A.page)) | 0);
      const ok = x.byte(A.byte) === 1 + (perturb ? 1 : 0) && x.word(A.step) === -1 && x.word(A.pageIn) === v.word(A.pageIn) - 1
        && x.word(A.kindN) === W(item, 0x690) && x.word(A.kindN2) === W(item, 0x694)
        && x.word(A.kindO) === W(P, 0x124) && x.word(A.kindO2) === W(P, 0x128) && pointsAtPage
        && W(x.bytes(P0 + STRIDE * v.word(A.page), STRIDE), PO.cur) === v.word(A.cursor)
        && (!kindFrom || (x.word(A.kindP) === W(P, 0x124) && x.word(A.kindP2) === W(P, 0x128) && x.word(A.clear) === 0 && (W(P, 0x124) !== 1 || x.word(A.first) === W(P, PO.first))));
      check('cross leave start', ok, () => `frame ${frameOf(s)}: byte ${x.byte(A.byte)}, step ${x.word(A.step)}, page-in ${x.word(A.pageIn)} (was ${v.word(A.pageIn)}), kind ${x.word(A.kindN)} ${x.word(A.kindN2)}`);
      const sets = by.get('setA').concat(by.get('setB')).filter((r) => at(r) > at(s) && at(r) < at(e)).sort((a, b) => at(a) - at(b));
      const wantName = leaveSetter(W(item, 0x690));
      check('cross leave setter', sets.length === 1 + (perturb ? 1 : 0) && by.get(wantName).includes(sets[0]) && view(sets[0]).gprU(4) === v.gprU(4), () => `frame ${frameOf(s)}: ${sets.length} setters, want ${wantName}`);
    });

    // the 0x400 writers
    for (const name of ['setA', 'setB', 'setC', 'setD']) {
      by.get(name).forEach((s) => {
        const e = nextOf(`${name}End`, s);
        if (!e) return;
        const v = view(s);
        const want = setter(name, v.blob(0), (a) => v.float(KM(a)));
        same(`0x400 writer ${name}`, want, view(e).blob(0), `frame ${frameOf(s)}`);
      });
    }

    // the leaving page's slide target (0x002528D8) and the new page's slide start (0x00252A80)
    by.get('leaveIn').forEach((s) => {
      const e = nextOf('leaveOut', s);
      if (!e) return;
      const v = view(s);
      const page = v.gpr(18);
      const P = v.bytes(P0 + STRIDE * page, STRIDE);
      const item = v.blob(0);
      const K = (a) => v.float(KM(a));
      const out = Buffer.from(P);
      setLanes(out, 0x80, lanes(P, 0x10));
      setLanes(out, 0x70, [mul(-F(item, 0x10), K(0x36fe34)), -F(item, 0x14), 0, 1]);
      setW(out, 0x10c, 1); setW(out, 0x118, 16); setW(out, 0x11c, 0x12);
      [0x100, 0x104, 0x108].forEach((o) => setF(out, o, 0));
      setLanes(out, 0xe0, lanes(P, 0x10));
      setLanes(out, 0xd0, lanes(P, 0));
      const x = view(e);
      same('leave target', out, x.bytes(P0 + STRIDE * page, STRIDE), `frame ${frameOf(s)} page ${page}`);
      same('leave target: the other page', v.bytes(P0 + STRIDE * (1 - page), STRIDE), x.bytes(P0 + STRIDE * (1 - page), STRIDE), `frame ${frameOf(s)}`);
      check('leave target: words', SLIDE.every((o) => x.word(o) === (perturb ? 1 : 0)), () => `frame ${frameOf(s)}: the slide words are not 0`);
    });
    by.get('slideIn').forEach((s) => {
      const e = nextOf('slideOut', s);
      if (!e) return;
      const v = view(s);
      const page = v.gpr(4);
      const P = v.bytes(P0 + STRIDE * page, STRIDE);
      const out = Buffer.from(P);
      const cols = W(P, PO.cols);
      const d = W(P, PO.cur) - (PO.first ? W(P, PO.first) : 0);
      const rem = d % cols;
      const quot = (d - rem) / cols;
      setLanes(out, 0xe0, [v.float(KM(0x36fe3c)), 0, 0, 1]);
      setF(out, 0xd0, -add(add(add(-F(P, 0xf0), 3), 12), mul(f(rem), 24)));
      setF(out, 0xd4, -add(add(add(-F(P, 0xf4), 2), 12), mul(f(quot), 24)));
      setF(out, 0xd8, 0);
      setW(out, 0x10c, 1); setW(out, 0x118, 16); setW(out, 0x11c, 0x12);
      [0x100, 0x104, 0x108].forEach((o) => setF(out, o, 0));
      const x = view(e);
      same('slide start', out, x.bytes(P0 + STRIDE * page, STRIDE), `frame ${frameOf(s)} page ${page}`);
      same('slide start: the other page', v.bytes(P0 + STRIDE * (1 - page), STRIDE), x.bytes(P0 + STRIDE * (1 - page), STRIDE), `frame ${frameOf(s)}`);
      check('slide start: words', SLIDE.every((o) => x.word(o) === (perturb ? 1 : 0)), () => `frame ${frameOf(s)}: the slide words are not 0`);
    });
    by.get('enterMid').forEach((m) => {
      const e = nextOf('enterEnd', m);
      if (!e) return;
      const v = view(m);
      const out = Buffer.alloc(16);
      setLanes(out, 0, [0, v.float(KM(0x36fe8c)), F(v.blob(0), 0xd8), 1]);
      same('entry vector', out, view(e).blob(0).subarray(0x70, 0x80), `frame ${frameOf(m)}`);
    });

    // the item pose
    by.get('pose').forEach((p) => {
      const e = nextOf('poseEnd', p);
      if (!e) return;
      const v = view(p);
      const item = v.blob(0);
      const P = v.blob(1);
      const g = {
        pal: v.word(A.pal), page: v.word(A.page), pageIn: v.word(A.pageIn), step: v.word(A.step), byte: v.byte(A.byte), kindN: v.word(A.kindN), kindO: v.word(A.kindO),
        ctl: v.word(G.ctl), v6f8: v.word(G.v6f8), cursor: v.word(A.cursor), fea4: v.float(G.fea4), feA8: v.float(G.feA8), feAC: v.float(G.feAC),
        m860: G.m860 ? v.word(G.m860) : 0, f880: v.float(G.f880), f854: v.float(G.f854), i858: v.word(G.i858), w85c: v.word(G.w85c), i870: v.word(G.i870), i884: v.word(G.i884),
        selected: v.word(A.selected), sel440: v.word(A.sel440), sel45c: v.word(G.sel45c), sel48c: G.sel48c ? v.byte(G.sel48c) : 0, item: v.gprU(4), index: v.gpr(6), dir: v.gpr(7),
        wrap: wrapK(v), matrix: [0, 1, 2, 3].map((i) => lanes(P, 0x30 + 16 * i)),
      };
      same('item pose', pose(item, P, g, hit), view(e).blob(0), `frame ${frameOf(p)} item ${W(item, 0x94)}`);
    });
  }
  return { failures, stats, hits, legs };
}

// a capture holds the flow it holds (a scroll capture has no Circle leave): every capture must compare the tick, the page matrix and the poses
const SECTIONS = ['tick counters', 'tick angle', 'tick calls', 'page matrix', 'item pose'];

if (process.argv[1] && process.argv[1].endsWith('verify_browser_transition.mjs') && process.argv[2]) {
  const files = process.argv.slice(2);
  const r = verify(files);
  const control = verify(files, { perturb: true });
  console.log(`build: ${BUILD_NAME}`);
  for (const [name, s] of r.stats) console.log(`${name}: ${s.n - s.bad} of ${s.n} equal; control differs ${control.stats.get(name)?.bad ?? 0}`);
  for (const [name, n] of [...r.hits].sort()) console.log(`  ${name}: ${n}`);
  for (const l of r.legs) console.log(`  leg ${l.label}: ${l.n} frames from capture frame ${l.first}, page-in ${l.from} -> ${l.to}`);
  for (const line of r.failures) console.log(`FAIL ${line}`);
  const missing = SECTIONS.filter((name) => !r.stats.has(name));
  const ok = r.failures.length === 0 && [...r.stats.values()].every((s) => s.bad === 0) && missing.length === 0;
  console.log(`verdict: ${ok ? 'FOUND the page transition' : `PARTIAL ${missing.length ? `not compared: ${missing.join(', ')}` : 'differences'}`}`);
  process.exit(ok ? 0 : 3);
}
