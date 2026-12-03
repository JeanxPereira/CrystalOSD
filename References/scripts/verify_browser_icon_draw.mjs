// The Browser's 3D icon draw, EE side, bit for bit: from an item's fields to the slot's kick.
//
//   world matrix   HDD OSD 1.10U 0x00259240 (ROM 2.30 0x00252100): R = the item's angles wrapped to [-pi, pi]
//                  (0x0024DFC8; ROM 0x00247AE8), L = TransMatrix(RotMatrix(unit, R), P), its rows 0..2 scaled by the
//                  item's scale (times 0x00264498's S on HDD OSD), W = MulMatrix(page matrix, L) into item + 0x20
//   lights         the item calls 0x00256520 (ROM 0x0024FC60) when its mode is 1 or 12; the page calls 0x00256450
//                  (ROM 0x0024FB78): NormalLightMatrix and LightColorMatrix of table rows, then 0x0023A580 (ROM 0x00236BC0)
//   draw           0x002567D0 (ROM 0x0024FF30): M = MulMatrix(VP, W); the eight corners of the slot's box through
//                  RotTransPersN; HDD OSD returns without drawing when a corner is off the screen guard band, ROM 2.30
//                  has no such test; then the slot's weights (0x0023ACC0, ROM 0x00237300) and the kick (0x0023A7F8, ROM 0x00236E38)
//   VP             0x00248BA0 (ROM 0x00242DA8): CameraMatrix, ViewScreenMatrix, MulMatrix, from the page's camera block
//
// The page matrix (root + 0x30), the camera block's position and angles, the light and colour tables, the weight tracks and
// the slot's box are probed inputs; every value derived from them is recomputed with libvu0 as model/opening-lib.mjs has it
// and compared with what the console wrote.
// node verify_browser_icon_draw.mjs <trace.jsonl>   (CLOCK_BUILD=hdd for HDD OSD 1.10U; CLOCK_VIDEO=pal for a PAL capture)
import { readTraceFor, add, sub, mul, div, sqrt, f, toInt, floatBits, asFloat, pick, range, pc, BUILD, BUILD_NAME } from '../lib/index.mjs';
import { mulMatrix, rotMatrix, transMatrix, unit, cameraMatrix, viewScreenMatrix } from '../model/opening-lib.mjs';
import { sinf, cosf } from '../model/opening-libm.mjs';

const A = pick({
  hdd: {
    item: 0x6a0, mode: 0x130, fconst: 0x36fdc0, fwords: 7, consts: 0x36fefc, vars: [0x3709a0, 0x370960, 0x3706f8], vp: 0x2bb360,
    flags: 0x4da780, box: 0x426d40, corners: 0x4da700, block: 0x2bb2c0, view: [0x36fd84, 0x3705d8, 0x3706b0], frame: 0x370698,
    counts: 0x41eeb4, tracks: 0x41ef64, weights: 0x2a8100, litTables: [0x2bd7b0, 0x2bd810, 0x2bd870], pageTables: [0x2bd7e0, 0x2bd840],
    colour: 0x2a7f88, normal: 0x2a7fd0, pageArg: 3, scaleWord: [0x4e70fc, 0x310ce8],
  },
  rom: {
    item: 0x6a0, mode: 0x110, fconst: 0x2c83b0, fwords: 5, consts: 0x2c84f8, vars: [0x2c8e44, 0x2c8df8, 0x2c8ce0], vp: 0x29bd90,
    flags: 0x2addd0, box: null, corners: null, block: 0x29bcf0, view: [0x2c8370, 0x2c8b18, 0x2c8c08], frame: 0x2c8bf0,
    counts: 0x38ae84, tracks: 0x38af34, weights: 0x277280, litTables: [0x2adce0, 0x2add40, 0x2adda0], pageTables: [0x2add10, 0x2add70],
    colour: 0x277108, normal: 0x277150, pageArg: 2, scaleWord: null,
  },
});
const P = pick({
  hdd: { entry: 0x259240, scaled: 0x259394, done: 0x2593b8, draw: 0x2567d0, boxed: 0x2568e4, cornered: 0x256900, passed: 0x256950, kick: 0x23a7f8, litA: 0x256450, litB: 0x256520, litBdone: 0x25653c, lit: 0x23a580, litStored: 0x23a6f4 },
  rom: { entry: 0x252100, scaled: null, done: 0x25226c, draw: 0x24ff30, boxed: null, cornered: null, passed: null, kick: 0x236e38, litA: 0x24fb78, litB: 0x24fc60, litBdone: 0x24fc7c, lit: 0x236bc0, litStored: 0x236d34 },
});
export const PROBES = pick({
  hdd: [
    { pc: pc(0x256450), ranges: [range(0x2bd7b0, 0x60), range(0x2bd810, 0x60), range(0x2bd870, 0x20)] },
    { pc: pc(0x256520), ranges: [range(0x2bd7e0, 0x30), range(0x2bd840, 0x30)] },
    { pc: pc(0x25653c), ranges: ['sp:0xa0'] },
    { pc: pc(0x23a580), ranges: ['a0:0x40', 'a1:0x40'] },
    { pc: pc(0x23a6f4), ranges: [range(0x2a7f88, 0x40), range(0x2a7fd0, 0x40)] },
    { pc: pc(0x259240), ranges: ['a0:0x6a0', 'a1:0x100', range(0x36fdc0, 0x1c), range(0x36fefc, 0xc), range(0x3709a0, 4), range(0x370960, 4), range(0x3706f8, 4)] },
    { pc: pc(0x259394), ranges: [range(0x4e70fc, 4), range(0x310ce8, 4)] },
    { pc: pc(0x2593b8), ranges: ['s0:0x6a0', 's1:0x40', 'sp:0x60'] },
    { pc: pc(0x2567d0), ranges: ['a1:0x40', 'a2:0x40', range(0x426d40, 0x580), range(0x4da780, 0x2c), range(0x2bb2c0, 0x100), range(0x36fd84, 0xc), range(0x3705d8, 4), range(0x3706b0, 4), range(0x370698, 4), range(0x41eeb0, 0x30), range(0x41ef64, 0x16c0)] },
    { pc: pc(0x2568e4), ranges: ['sp:0x60', range(0x4da700, 0x80)] },
    { pc: pc(0x256900), ranges: ['sp:0xe0'] },
    { pc: pc(0x256950), ranges: [] },
    { pc: pc(0x23a7f8), ranges: [range(0x2a5a40, 0x40), range(0x2a5a80, 0xdc0), range(0x2a80b0, 0x2680), range(0x2a7f30, 0x50), range(0x2a7f80, 0x90), range(0x2a6b10, 0x1410)] },
  ],
  rom: [
    { pc: pc(0x24fb78), ranges: [range(0x2adce0, 0x60), range(0x2add40, 0x60), range(0x2adda0, 0x20)] },
    { pc: pc(0x24fb78), ranges: [range(0x2addc0, 0x10)] },
    { pc: pc(0x24fc60), ranges: [range(0x2add10, 0x30), range(0x2add70, 0x30)] },
    { pc: pc(0x24fc7c), ranges: ['sp:0xa0'] },
    { pc: pc(0x236bc0), ranges: ['a0:0x40', 'a1:0x40'] },
    { pc: pc(0x236d34), ranges: [range(0x277108, 0x40), range(0x277150, 0x40)] },
    { pc: pc(0x252100), ranges: ['a0:0x6a0', 'a1:0x100', range(0x2c83b0, 0x14), range(0x2c5768, 8), range(0x2c84f8, 0xc), range(0x2c8e44, 4), range(0x2c8df8, 4), range(0x2c8ce0, 4)] },
    { pc: pc(0x25226c), ranges: ['s0:0x6a0', 's1:0x40', 'sp:0x60'] },
    { pc: pc(0x24ff30), ranges: ['a1:0x40', 'a2:0x40', range(0x2addd0, 0x2c), range(0x29bcf0, 0x100), range(0x2c8370, 0xc), range(0x2c8b18, 4), range(0x2c8c08, 4), range(0x2c8bf0, 4), range(0x38ae80, 0x30), range(0x38af34, 0x16c0)] },
    { pc: pc(0x236e38), ranges: [range(0x274bc0, 0x40), range(0x274c00, 0xdc0), range(0x277230, 0x2680), range(0x2770b0, 0x50), range(0x277100, 0x90), range(0x275c90, 0x1410)] },
  ],
});
const readTrace = (file) => readTraceFor(file, PROBES);

// ---- reading a record ----
const grab = (record, address, length) => {
  for (const m of record.mem) if (m.bytes && address >= m.address && address + length <= m.address + m.bytes.length) return m.bytes.subarray(address - m.address, address - m.address + length);
  return null;
};
const need = (record, address, length) => grab(record, address, length) ?? (() => { throw new Error(`0x${record.pc.toString(16)}: 0x${address.toString(16)}+0x${length.toString(16)} was not probed`); })();
const vec = (b, at) => [0, 4, 8, 12].map((k) => b.readFloatLE(at + k));
const mat = (b, at) => [0, 16, 32, 48].map((k) => vec(b, at + k));
const words = (b, at, count) => Array.from({ length: count }, (_, i) => b.readFloatLE(at + i * 4));
const nudge = (x) => asFloat(floatBits(x) + 1);
const i32 = (x) => x | 0;

// ---- tallies ----
const tally = {};
const problems = [];
const same = (a, b, int) => (int ? a === b : floatBits(a) === floatBits(b));
const check = (name, got, want, where, int = false) => {
  const t = (tally[name] ??= { equal: 0, total: 0, control: 0, controlTotal: 0 });
  let bad = 0;
  want.forEach((x, i) => { t.total += 1; if (same(x, got[i], int)) t.equal += 1; else bad += 1; });
  if (bad && problems.length < 14) problems.push(`${where}: ${name}: ${bad} of ${want.length} differ (first: console ${got.find((x, i) => !same(x, want[i], int))}, computed ${want.find((x, i) => !same(x, got[i], int))})`);
};
const checkInt = (name, got, want, where) => check(name, got, want, where, true);
// A control: the same recomputation with one input moved by one step must differ from what the console wrote.
const control = (name, got, wantNudged) => {
  const t = (tally[name] ??= { equal: 0, total: 0, control: 0, controlTotal: 0 });
  t.controlTotal += 1;
  if (wantNudged.some((x, i) => floatBits(x) !== floatBits(got[i]))) t.control += 1;
};

// ---- 0x0024DFC8 (ROM 0x00247AE8): wrap an angle to [-pi, pi] ----
function wrap(x, K) {
  let y = x;
  const outside = BUILD === 'hdd' ? (0 < x ? K.c[0] < x : K.c[1] < -x) : (0 < x ? x : -x) > K.double;
  const [turn, high, back, low, forth] = BUILD === 'hdd' ? [K.c[2], K.c[3], K.c[4], K.c[5], K.c[6]] : [K.c[0], K.c[1], K.c[2], K.c[3], K.c[4]];
  if (outside) y = sub(x, mul(f(toInt(div(x, turn))), turn));
  if (high < y) return sub(y, back);
  if (y < low) return add(y, forth);
  return y;
}

// ---- the world matrix ----
function world(entry, scaled, done, ctl) {
  const item = need(entry, entry.gpr[4], A.item), root = need(entry, entry.gpr[5], 0x100);
  const K = { c: words(need(entry, A.fconst, A.fwords * 4), 0, A.fwords) };
  if (BUILD === 'rom') K.double = need(entry, 0x2c5768, 8).readDoubleLE(0);
  const [drop, grow, eighth] = words(need(entry, A.consts, 0xc), 0, 3);
  const [base, span, page] = A.vars.map((a) => need(entry, a, 4).readInt32LE(0));
  const mode = item.readInt32LE(A.mode), flags = item.readInt32LE(0x90), stamp = item.readInt32LE(0x94), index = item.readInt32LE(0x694), slot = item.readInt32LE(0x684);
  const angle = (at) => wrap(ctl && at === 0 ? nudge(item.readFloatLE(at)) : item.readFloatLE(at), K);
  const R = [angle(0), angle(4), angle(8), 1];
  const P = vec(item, 0x10);
  let size = item.readFloatLE(0x60), lightArg = null;
  if (mode === 1 || mode === 12) {
    P[1] = sub(P[1], drop);
    lightArg = flags & 0x4000 || i32(stamp - base) < span || page === A.pageArg ? i32(index - 1) : 23;
    R[1] = wrap(add(item.readFloatLE(4), 0), K);
    size = mul(size, grow);
  } else if (mode === 0) R[1] = wrap(add(R[1], eighth), K);
  let S = 1;
  if (BUILD === 'hdd') {
    const [offset, state] = [A.scaleWord[0], A.scaleWord[1]].map((a) => need(scaled, a, 4).readInt32LE(0));
    if (state !== 5) S = mul(f(128 - offset), 0.0078125);
  }
  const scale = BUILD === 'hdd' ? mul(size, S) : size;
  const L = transMatrix(rotMatrix(unit(), R), P).map((row, r) => (r < 3 ? row.map((x) => mul(x, scale)) : row));
  const W = mulMatrix(mat(root, 0x30), L);
  const sp = need(done, done.gpr[29], 0x60);
  return { mode, lightArg, S, size, L, R, P, W, near: 40 < root.readFloatLE(8), item, slot, got: { L: mat(sp, 0).flat(), R: vec(sp, 0x40), P: vec(sp, 0x50), W: mat(need(done, done.gpr[17], 0x40), 0).flat(), size: need(done, done.gpr[16], A.item).readFloatLE(0x60) } };
}

// ---- lights: NormalLightMatrix and LightColorMatrix (libvu0 0x0027B500, 0x0027B5C0) ----
const NEGATE = -1;
const NO_W = 0;
const normalise = (v) => {
  const length = sqrt(add(add(mul(v[0], v[0]), mul(v[1], v[1])), mul(v[2], v[2])));
  const q = div(1, length);
  return [mul(v[0], q), mul(v[1], q), mul(v[2], q), 0];
};
const normalLight = (lights) => {
  const rows = lights.map((l) => normalise(l.map((x) => mul(x, NEGATE))));
  rows.push([0, 0, 0, 1]);
  return [0, 1, 2, 3].map((r) => [0, 1, 2, 3].map((c) => rows[c][r]));
};
// 0x0023FD40: a position in the 36-step cycle to a colour step.
const cycle = (n) => {
  const r = n % 36;
  return r < 15 ? 128 - Math.trunc((r * 128) / 15) : r < 21 ? 0 : Math.trunc(((r - 21) * 128) / 15);
};
const lightsOf = (pending, ctl) => {
  const e = pending.entry;
  if (pending.kind === 'page') {
    const slot = e.gpr[4] >>> 0, v4 = slot < 0x64 ? slot : 0;
    const ints = [46, 58, 70].map((n) => cycle(v4 + n));
    const [t, c] = A.pageTables;
    const ambient = [...ints.map((n) => mul(f(n), 0.0078125)), 1];
    const dirs = [0, 1, 2].map((i) => vec(need(e, t, 0x30), 0x10 * i));
    if (ctl) dirs[0][0] = nudge(dirs[0][0]);
    const colours = [0, 1, 2].map((i) => vec(need(e, c, 0x30), 0x10 * i));
    return { ints, N: normalLight(dirs), C: [...colours, ambient] };
  }
  const [a0, a1] = [e.gpr[4], e.gpr[5]];
  const [dirs0, cols0, amb0] = A.litTables;
  const k = BUILD === 'hdd' ? Number(a0 === 10) : Number(a0 === 1);
  const special = BUILD === 'rom' && a0 === 0 && a1 === 6;
  const dirs = [0, 1, 2].map((i) => vec(need(e, dirs0, 0x60), 0x30 * k + 0x10 * i));
  if (ctl) dirs[0][0] = nudge(dirs[0][0]);
  const colours = [0, 1, 2].map((i) => vec(need(e, cols0, 0x60), 0x30 * k + 0x10 * i));
  const a = special ? vec(need(pending.extra, 0x2addc0, 0x10), 0) : vec(need(e, amb0, 0x20), 0x10 * k);
  const ambient = BUILD === 'hdd' ? [sub(a[0], 0), sub(a[1], 0), sub(a[2], 0), a[3]] : a;
  return { N: normalLight(dirs), C: [...colours, ambient] };
};

const KEYROOM = 0x50, WORD = 4;
// ---- 0x0023AEB8 (ROM 0x002374F8): a weight from a shape track's keys ----
function keyValue(keys, at, count, t) {
  const time = (i) => keys.readFloatLE(at + 8 * i), value = (i) => keys.readFloatLE(at + 8 * i + 4);
  if (t < time(0)) return value(0);
  if (count === 0) return 0;
  const last = count - 1;
  let a = 0;
  if (last > 0 && !(t <= time(1))) {
    for (a = 1; a < last; a += 1) if (time(a) <= t && t <= time(a + 1)) break;
  }
  if (a === last) return value(last);
  const s = div(sub(t, time(a)), sub(time(a + 1), time(a)));
  return add(mul(s, value(a + 1)), mul(sub(1, s), value(a)));
}
const toFloat = (n) => {
  const v = n >>> 0;
  return v < 0x80000000 ? f(v) : add(f((v >>> 1) | (v & 1)), f((v >>> 1) | (v & 1)));
};
// 0x0023ACC0 (ROM 0x00237300): the slot's weights at the draw's frame counter and offset.
function weights(draw, kick, ctl) {
  const slot = draw.gpr[4] >>> 0;
  const count = grab(draw, A.counts + 4 * slot, 4)?.readUInt32LE(0);
  if (slot >= 0x2c || !count) return null;
  const base = 0x2d8 * slot;
  const head = grab(draw, A.tracks + base, 8);
  if (!head) return null;
  const at = base + 0x2d0 * head.readUInt32LE(4);
  const track = grab(draw, A.tracks + at, 0x20);
  if (!track) return null;
  const divisor = track.readUInt32LE(8), speed = track.readFloatLE(0xc), offset = track.readInt32LE(0x10), shapes = track.readUInt32LE(0x14);
  if (divisor === 0) return null;
  const time = i32(draw.gpr[7]) + (ctl ? 1 : 0);
  const half = f((time >>> 1) | (time & 1));
  const product = mul(time >= 0 ? f(time) : add(half, half), speed);
  const sum = i32(i32(toInt(product) + offset) + i32(draw.gpr[8]));
  const phase = toFloat((sum >>> 0) % divisor);
  const out = new Array(count).fill(0);
  for (let i = 0; i < shapes; i += 1) {
    const entry = grab(draw, A.tracks + at + 0x18 + 0x58 * i, 8);
    if (!entry) return null;
    const keys = grab(draw, A.tracks + at + 0x20 + 0x58 * i, KEYROOM);
    if (!keys) return null;
    const index = entry.readUInt32LE(0);
    out[index] = keyValue(keys, 0, entry.readUInt32LE(4), phase);
  }
  const memory = grab(kick, A.weights + 0xe0 * slot, WORD * out.length);
  return memory ? { got: words(memory, 0, out.length), want: Array.from(out, (x) => x ?? 0), shapes, phase } : null;
}

// ---- the slot's box, its eight corners and the cull ----
const FLOOR = 0xffff, CEILING = 0xfffffff;
function corners(draw, ctl) {
  const slot = draw.gpr[4] >>> 0;
  const box = need(draw, A.box + 32 * slot, 32);
  const [lo, hi] = [vec(box, 0), vec(box, 16)];
  const [maxx, maxy, maxz, minx, miny, minz] = [hi[0], hi[1], hi[2], lo[0], lo[1], lo[2]];
  const out = [[maxx, maxy, maxz], [minx, maxy, maxz], [minx, miny, maxz], [maxx, miny, maxz], [maxx, maxy, minz], [minx, maxy, minz], [minx, miny, minz], [maxx, miny, minz]].map((c) => [...c, 1]);
  const W = mat(need(draw, draw.gpr[5], 0x40), 0), VP = mat(need(draw, draw.gpr[6], 0x40), 0);
  if (ctl) VP[0][0] = nudge(VP[0][0]);
  const M = mulMatrix(VP, W);
  const screen = out.map((c) => {
    const row = [0, 1, 2, 3].map((i) => add(add(add(mul(M[0][i], c[0]), mul(M[1][i], c[1])), mul(M[2][i], c[2])), mul(M[3][i], c[3])));
    const q = div(1, row[3]);
    return [mul(row[0], q), mul(row[1], q), mul(row[2], q), row[3]].map((x) => toInt(mul(x, 16)));
  });
  const culled = screen.some((c) => c[0] >>> 0 > FLOOR || c[1] >>> 0 > FLOOR || c[2] >>> 0 > CEILING);
  return { box: [...lo, ...hi], out, M, screen, culled };
}

// ---- the view-projection matrix 0x00248BA0 (ROM 0x00242DA8) ----
function viewProjection(draw, ctl) {
  const block = need(draw, A.block, 0x100);
  const [yScale, scrz, pal] = A.view.map((a, i) => need(draw, a, i === 0 ? 0xc : 4));
  const angles = words(block, 0x10, 3);
  if (ctl) angles[0] = nudge(angles[0]);
  const [a, b, c] = angles;
  const zd = [mul(cosf(a), sinf(b)), sinf(a), mul(cosf(a), cosf(b)), NO_W];
  const yd = [sinf(c), cosf(c), NO_W, NO_W];
  const camera = cameraMatrix(vec(block, 0), zd, yd);
  const screen = viewScreenMatrix(scrz.readFloatLE(0), 1, yScale.readFloatLE(pal.readInt32LE(0) === 0 ? 0 : 4), 2048, 2048, 1, yScale.readFloatLE(8), 1, 65536);
  return { camera, screen, vp: mulMatrix(screen, camera), zd, yd, block };
}

// ---- the pass over a capture ----
export function verify(file) {
  const trace = readTrace(file);
  if (!trace.complete) throw new Error(`${file}: ${trace.reason}`);
  const records = trace.probes.filter((r) => !r.preroll);
  const seen = { items: 0, drawn: 0, culled: 0, kicks: 0, skipped: 0, lights: 0, unpaired: 0, modes: new Set(), weightsCounted: 0, otherVp: 0, stimulated: 0, negative: 0, moving: 0 };
  let current = null, pending = null, lastLit = null;
  const finish = () => {
    const c = current;
    current = null;
    if (!c?.done) return;
    const where = `frame ${c.entry.frame} item 0x${c.entry.gpr[4].toString(16)}`;
    const w = world(c.entry, c.scaled, c.done, false);
    seen.items += 1;
    seen.modes.add(w.mode);
    check('item: L, R, P', [...w.got.L, ...w.got.R, ...w.got.P], [...w.L.flat(), ...w.R, ...w.P], where);
    check('item: W = page matrix x L', w.got.W, w.W.flat(), where);
    check('item: scale', [w.got.size], [w.size], where);
    if (BUILD === 'hdd') check('item: S (0x00264498)', [asFloat(c.scaled.fpr[0])], [w.S], where);
    const wn = world(c.entry, c.scaled, c.done, true);
    control('item: control (R.x moved)', [...w.got.L, ...w.got.R, ...w.got.P, ...w.got.W], [...wn.L.flat(), ...wn.R, ...wn.P, ...wn.W.flat()]);
    checkInt('item: 256520 called exactly when the mode is 1 or 12', [c.lightB ? 1 : 0], [w.mode === 1 || w.mode === 12 ? 1 : 0], where);
    if (c.lightB && w.lightArg !== null) checkInt('item: 256520 argument', [i32(c.lightB.gpr[4])], [w.lightArg], where);
    checkInt('item: 2567D0 called exactly when 40.0 < root.z', [c.draw ? 1 : 0], [w.near ? 1 : 0], where);
    if (c.draw) {
      checkInt('item: 2567D0 arguments (slot, W, VP, offset)', [c.draw.gpr[4], c.draw.gpr[5], c.draw.gpr[6], c.draw.gpr[8]].map(i32), [w.slot, c.done.gpr[17], A.vp, w.item.readInt32LE(0x94)].map(i32), where);
      checkInt('item: 2567D0 time argument is the frame counter', [i32(c.draw.gpr[7])], [need(c.draw, A.frame, 4).readInt32LE(0)], where);
    }
  };
  const draws = [], extras = new Map();
  for (const [n, r] of records.entries()) {
    const pcv = r.pc;
    if (pcv === P.entry) { finish(); current = { entry: r }; } else if (pcv === P.scaled && current) current.scaled = r;
    else if (pcv === P.done && current) current.done = r;
    else if (pcv === P.draw) {
      if (current?.done && !current.draw && r.gpr[5] === current.done.gpr[17]) current.draw = r;
      draws.push(n);
    } else if (pcv === P.litB) {
      if (current && !current.done) current.lightB = r;
      pending = { kind: 'page', entry: r };
    } else if (pcv === P.litA) {
      if (BUILD === 'rom' && r.mem.length === 1) extras.set(r.at, r);
      else pending = { kind: 'row', entry: r };
    } else if (pcv === P.litBdone && pending) pending.done = r;
    else if (pcv === P.lit) {
      seen.lights += 1;
      if (pending?.kind === 'row') pending.extra = extras.get(pending.entry.at);
      if (!pending) seen.unpaired += 1;
      else {
        const lit = lightsOf(pending, false);
        const where = `frame ${r.frame} ${pending.kind} lights`;
        const normal = mat(need(r, r.gpr[4], 0x40), 0).flat(), colour = mat(need(r, r.gpr[5], 0x40), 0).flat();
        check('lights: NormalLightMatrix', normal, lit.N.flat(), where);
        check('lights: LightColorMatrix with ambient', colour, lit.C.flat(), where);
        if (pending.kind === 'page') {
          const sp = need(pending.done, pending.done.gpr[29], 0xa0);
          checkInt('lights: 0x0023FDB8 colour steps', [0, 1, 2].map((i) => sp.readInt32LE(0x90 + 4 * i)), lit.ints, where);
        }
        const wantNudged = lightsOf(pending, true);
        control('lights: control (first direction moved)', normal, wantNudged.N.flat());
        lastLit = { record: r, normal, colour };
        pending = null;
      }
    } else if (pcv === P.litStored && lastLit) {
      const where = `frame ${r.frame} 0x0023A580`;
      const memory = (a, l) => need(r, a, l);
      check('lights: 0x0023A580 stores the colour matrix', mat(memory(A.colour, 0x40), 0).flat(), lastLit.colour, where);
      check('lights: 0x0023A580 stores the normal matrix', mat(memory(A.normal, 0x40), 0).flat(), [...lastLit.normal.slice(0, 12), 0, 0, 0, 1], where);
      lastLit = null;
    }
  }
  finish();

  // The draws: M, corners, cull, the kick that follows, the weights.
  const frames = [];
  for (const [d, n] of draws.entries()) {
    const draw = records[n], stop = d + 1 < draws.length ? draws[d + 1] : records.length;
    const slot = draw.gpr[4] >>> 0, where = `frame ${draw.frame} slot ${slot}`;
    let boxed = null, cornered = null, passed = null, kick = null;
    for (let j = n + 1; j < stop && records[j].pc !== P.entry; j += 1) {
      const rec = records[j];
      if (rec.pc === P.boxed) boxed = rec;
      else if (rec.pc === P.cornered) cornered = rec;
      else if (rec.pc === P.passed) passed = rec;
      else if (rec.pc === P.kick && !kick && rec.gpr[4] >>> 0 === slot) kick = rec;
    }
    const flag = grab(draw, A.flags + slot, 1)?.[0];
    if (flag === undefined) { seen.skipped += 1; continue; }
    frames.push([draw.frame, i32(draw.gpr[7])]);
    if (draw.gpr[6] === A.vp) {
      const vp = viewProjection(draw, false);
      check('VP: camera matrix (CameraMatrix)', mat(need(draw, A.block + 0x20, 0x40), 0).flat(), vp.camera.flat(), where);
      check('VP: view-screen matrix (ViewScreenMatrix)', mat(need(draw, A.block + 0x60, 0x40), 0).flat(), vp.screen.flat(), where);
      check('VP: view-projection (MulMatrix)', mat(need(draw, A.vp, 0x40), 0).flat(), vp.vp.flat(), where);
      check('VP: camera directions (sinf, cosf)', [...vec(need(draw, A.block + 0xe0, 0x10), 0).slice(0, 3), ...vec(need(draw, A.block + 0xf0, 0x10), 0).slice(0, 3)], [...vp.zd.slice(0, 3), ...vp.yd.slice(0, 3)], where);
      control('VP: control (camera angle moved)', mat(need(draw, A.vp, 0x40), 0).flat(), viewProjection(draw, true).vp.flat());
    } else seen.otherVp += 1;
    let kicked;
    if (BUILD === 'hdd') {
      checkInt('draw: slot loaded <=> the box and corners are built', [flag !== 0 ? 1 : 0, flag !== 0 ? 1 : 0], [boxed ? 1 : 0, cornered ? 1 : 0], where);
      let culled = false;
      if (flag !== 0 && boxed && cornered) {
        const c = corners(draw, false);
        const sp = need(boxed, boxed.gpr[29], 0x60);
        check('draw: box (0x0023B0C0)', words(sp, 0, 8).filter((_, i) => i % 4 !== 3), c.box.filter((_, i) => i % 4 !== 3), where);
        check('draw: corner vectors', words(need(boxed, A.corners, 0x80), 0, 32), c.out.flat(), where);
        check('draw: M = VP x W', mat(sp, 0x20).flat(), c.M.flat(), where);
        checkInt('draw: corners through RotTransPersN', Array.from({ length: 32 }, (_, i) => need(cornered, cornered.gpr[29], 0xe0).readInt32LE(0x60 + 4 * i)), c.screen.flat(), where);
        const cn = corners(draw, true);
        control('draw: control (VP moved)', words(need(boxed, boxed.gpr[29], 0x60), 0x20, 16), cn.M.flat());
        culled = c.culled;
        checkInt('draw: cull outcome <=> the pass record exists', [passed ? 1 : 0], [culled ? 0 : 1], where);
        seen.culled += culled ? 1 : 0;
      }
      kicked = flag !== 0 && !culled;
    } else kicked = flag !== 0;
    checkInt('draw: kick follows <=> loaded and not culled', [kick ? 1 : 0], [kicked ? 1 : 0], where);
    if (kick) {
      seen.kicks += 1;
      const w = weights(draw, kick, false);
      if (!w) seen.skipped += 1;
      else {
        seen.weightsCounted += 1;
        if (i32(draw.gpr[7]) < 0) seen.negative += 1;
        if (weights(draw, kick, true).want.some((x, i) => floatBits(x) !== floatBits(w.want[i]))) seen.moving += 1;
        check('weights: shape weights at the kick', w.got, w.want, `${where} time ${i32(draw.gpr[7])} phase ${w.phase}`);
        control('weights: control (time + 1)', w.got, weights(draw, kick, true).want);
      }
    }
    seen.drawn += 1;
  }
  // The counter (0x00370698, +1 per frame at 0x0024F084) moves by one between consecutive frames, except where the capture wrote it.
  const written = new Set(String(trace.writeSpec ?? '').split(';').map((w) => w.split(':')).filter((w) => parseInt(w[1], 16) === A.frame).map((w) => Buffer.from(w[2], 'hex').readInt32LE(0)));
  frames.sort((a, b) => a[0] - b[0]);
  for (let i = 1; i < frames.length; i += 1) {
    if (frames[i][0] - frames[i - 1][0] !== 1) continue;
    if (written.has(frames[i][1]) && frames[i][1] !== frames[i - 1][1] + 1) seen.stimulated += 1;
    else check('frame counter: +1 per frame', [i32(frames[i][1] - frames[i - 1][1])], [1], `frame ${frames[i][0]}`);
  }
  return { seen, tally, problems };
}

if (process.argv[1] && process.argv[1].endsWith('verify_browser_icon_draw.mjs')) {
  let result;
  try { result = verify(process.argv[2]); } catch (error) { console.log(`verdict: PARTIAL ${error.message}`); process.exit(3); }
  const { seen, tally: t, problems: bad } = result;
  console.log(`build: ${BUILD_NAME}${process.env.CLOCK_VIDEO === 'pal' ? ' (PAL)' : ''}`);
  console.log(`items ${seen.items} (modes ${[...seen.modes].sort((a, b) => a - b).join(', ')}), draws ${seen.drawn}, culled ${seen.culled}, kicks ${seen.kicks}, weights compared ${seen.weightsCounted}, lights ${seen.lights} (${seen.unpaired} from other callers, not compared), draws not probed ${seen.skipped}, draws with another matrix than the page's VP ${seen.otherVp}`);
  console.log(`weights: ${seen.moving} of ${seen.weightsCounted} depend on the frame counter, ${seen.negative} at a negative counter; counter written by the capture: ${seen.stimulated} jump(s)`);
  let equalAll = true, compared = 0;
  for (const [name, v] of Object.entries(t)) {
    if (v.controlTotal) {
      console.log(`  ${name}: ${v.control} of ${v.controlTotal} recomputations differ from the console`);
      if (v.control === 0 && !name.startsWith('weights')) equalAll = false;
    } else {
      console.log(`  ${name}: ${v.equal} of ${v.total}`);
      if (v.equal !== v.total) equalAll = false;
      compared += v.total;
    }
  }
  for (const line of bad) console.log(`  PROBLEM ${line}`);
  const core = ['item: W = page matrix x L', 'VP: view-projection (MulMatrix)', 'draw: kick follows <=> loaded and not culled', 'weights: shape weights at the kick', 'lights: NormalLightMatrix', 'lights: 0x0023A580 stores the normal matrix'];
  const missing = core.filter((name) => !t[name]?.total);
  const ok = equalAll && compared > 0 && missing.length === 0 && bad.length === 0;
  if (missing.length) console.log(`  not compared: ${missing.join('; ')}`);
  console.log(`verdict: ${ok ? `FOUND ${compared} values equal` : 'PARTIAL'}`);
  process.exit(ok ? 0 : 3);
}
