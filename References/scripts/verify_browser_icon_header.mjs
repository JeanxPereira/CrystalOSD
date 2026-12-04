// The Browser card page's header icon (top left of a memory card page), EE side, bit for bit: the per-frame update of its
// record, the world matrix, the view-projection it is drawn with and the arguments of its draw.
//
//                    HDD OSD 1.10U   ROM 2.30
//   update           0x00259540      0x00251ED0   [R+0xAC] = min(c + 1, 16) (PAL 14) unless flags & 8; R = (pi/4, 0, 0), P = (0, 0, 400, 1);
//                                                   [R+0x60] = s * c/16 (PAL s * c/14), s = (cnt - 13)/13 (PAL (cnt - 10)/10, floor 0) while
//                                                   the page-in counter cnt < 26 (PAL 21) and its step is negative, else 1; only with flags & 4
//   gate             0x00259710      0x002520A0   no world code and no draw when the device word is 10 (ROM 1), the detail counter is 30
//                                                   (PAL 25), the view word is 2 (ROM 1) and [0x370460] != 2 (ROM: the byte 0x2C8A41 is 0)
//   world + draw     0x00258F38      0x00251C10   L = TransMatrix(Scale(RotMatrix(TransMatrix(I, (0, 10, 0)), wrap R), size * S), P) with
//                                                   P.y -= 6.4 and size *= 1.1 in the modes 1 and 12 (light 0x00256520, ROM 0x0024FC60),
//                                                   S = 0x00264498 (HDD only); W = MulMatrix(I, L) into record + 0x20 (not the page matrix);
//                                                   Y from the jump table at 0x00366570 (ROM 0x002C57E0, 7 entries), each target a block
//                                                   starting with lui $at, Y; T = (X = -271, (Y + (aspect 1 ? -14 : 0)) * (PAL 1.15), 400, 1);
//                                                   VPp = MulMatrix(TransMatrix(I, T), VP); draw 0x002567D0 (ROM 0x0024FF30)(slot, W, VPp,
//                                                   frame, stamp) when the lui immediate 40.0 < root.z
//   caller           0x002599C8 at 0x00259DE0 (ROM 0x00252E48), only while the device word is not 0, with the record
//                    [0x00370840 + 4 * page] (ROM [0x002C8DA0 + 4 * page]) and the page record as root.
//
// Every input is what the console had in memory at the entry (probes); every output is recomputed with the lib's float and
// libvu0 arithmetic and compared with what the console wrote at the next probe, or called. The captures drive paths the
// menus do not reach by memory writes (the record's mode, flags and angles; the device, detail counter and view words; the
// page word; the aspect and fade words; the immediate of the 40.0 compare), recorded in each trace's header.
// node verify_browser_icon_header.mjs <trace.jsonl>   (CLOCK_BUILD=hdd|rom; CLOCK_VIDEO=pal for a PAL capture)
import { readTraceFor, add, sub, mul, div, f, toInt, floatBits, asFloat, BUILD_NAME } from '../lib/index.mjs';
import { pick, range, pc, BUILD, PAL } from './builds.mjs';
import { mulMatrix, rotMatrix, transMatrix, unit } from '../model/opening-lib.mjs';

const A = pick({
  hdd: {
    upd: 0x259540, post: 0x259710, tail: 0x25975c, ret: 0x259764, entry: 0x258f38, modes: 0x2590c0, scaled: 0x2590c8,
    local: 0x2590ec, world: 0x2590fc, ytab: 0x259180, vp: 0x2591e8, light: 0x256520, draw: 0x2567d0,
    raLight: [0x259070, 0x259080], raDraw: 0x259218, nearCode: 0x2591ec, mode: 0x130,
    pose: 0x36ff10, pal: 0x3706b0, pageWord: 0x370728, headers: 0x370840, page: 0x37072c, step: 0x370734, device: 0x370740, count: 0x370730, view: 0x3706f8, other: 0x370460,
    aspect: 0x370668, consts: 0x36fee8, constWords: 5, wrapK: 0x36fdc0, wrapWords: 7, vars: [0x3709a0, 0x370960], vp0: 0x2bb360, frame: 0x370698,
    table: 0x366570, tableCount: 15, fallback: 0x259174, code: 0x259124, codeLength: 0x5c, scaleWord: [0x4e70fc, 0x310ce8], pageArg: 3,
  },
  rom: {
    upd: 0x251ed0, post: 0x2520a0, tail: 0x2520ec, ret: 0x2520f4, entry: 0x251c10, modes: 0x251d6c, scaled: null,
    local: 0x251d8c, world: 0x251d9c, ytab: 0x251e10, vp: 0x251e78, light: 0x24fc60, draw: 0x24ff30,
    raLight: [0x251d48, 0x251d58], raDraw: 0x251ea8, nearCode: 0x251e7c, mode: 0x110,
    pose: 0x2c84f4, pal: 0x2c8c08, pageWord: 0x2c8cc8, headers: 0x2c8da0, page: 0x2c8ccc, step: 0x2c8cd4, device: 0x2c8ce4, count: 0x2c8cd0, view: 0x2c8ce0, other: 0x2c8a41,
    aspect: 0x2c8bb8, consts: 0x2c84e4, constWords: 4, wrapK: 0x2c83b0, wrapWords: 5, vars: [0x2c8e44, 0x2c8df8], vp0: 0x29bd90, frame: 0x2c8bf0,
    table: 0x2c57e0, tableCount: 7, fallback: 0x251e04, code: 0x251dc4, codeLength: 0x4c, scaleWord: null, pageArg: 2,
  },
});
const W4 = (a) => range(a, 4);
export const PROBES = [
  { pc: pc(A.upd), ranges: ['a0:0x6a0', 'a1:0x10', ...[A.pose, A.pal, A.pageWord, A.page, A.step, A.device, A.count, A.view, A.other].map(W4), range(A.headers, 8)] },
  { pc: pc(A.post), ranges: ['a0:0x6a0'] },
  { pc: pc(A.tail), ranges: [] },
  { pc: pc(A.ret), ranges: [] },
  { pc: pc(A.entry), ranges: ['a0:0x6a0', 'a1:0x10', range(A.consts, A.constWords * 4), range(A.wrapK, A.wrapWords * 4), ...(BUILD === 'rom' ? [range(0x2c5768, 8)] : []),
    ...[A.aspect, A.pal, ...A.vars, A.view, A.frame].map(W4), range(A.vp0, 0x40), range(A.table, A.tableCount * 4), range(A.code, A.codeLength), range(A.nearCode, 4)] },
  { pc: pc(A.modes), ranges: ['sp:0xa0', 's0:0x70'] },
  ...(A.scaled ? [{ pc: pc(A.scaled), ranges: A.scaleWord.map(W4) }] : []),
  { pc: pc(A.local), ranges: ['sp:0xa0'] },
  { pc: pc(A.world), ranges: ['s3:0x40'] },
  { pc: pc(A.ytab), ranges: ['sp:0xa0'] },
  { pc: pc(A.vp), ranges: ['sp:0xa0'] },
  { pc: pc(A.light), ranges: [] },
  { pc: pc(A.draw), ranges: ['a1:0x40', 'a2:0x40'] },
];

// ---- reading a record ----
const grab = (record, address, length) => {
  for (const m of record.mem) if (m.bytes && address >= m.address && address + length <= m.address + m.bytes.length) return m.bytes.subarray(address - m.address, address - m.address + length);
  return null;
};
const need = (record, address, length) => grab(record, address, length) ?? (() => { throw new Error(`0x${record.pc.toString(16)}: 0x${address.toString(16)}+0x${length.toString(16)} was not probed`); })();
const vec = (b, at) => [0, 4, 8, 12].map((k) => b.readFloatLE(at + k));
const mat = (b, at) => [0, 16, 32, 48].map((k) => vec(b, at + k));
const words = (b, at, count) => Array.from({ length: count }, (_, i) => b.readFloatLE(at + i * 4));
const word = (record, address) => need(record, address, 4).readInt32LE(0);
const nudge = (x) => asFloat(floatBits(x) + 1);
const i32 = (x) => x | 0;
const reg = (record, n) => record.gpr[n] >>> 0;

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
const control = (name, got, wantMoved) => {
  const t = (tally[name] ??= { equal: 0, total: 0, control: 0, controlTotal: 0 });
  t.controlTotal += 1;
  if (wantMoved.some((x, i) => floatBits(x) !== floatBits(got[i]))) t.control += 1;
};
const bytesAsInts = (b) => Array.from({ length: b.length >> 2 }, (_, i) => b.readInt32LE(i * 4));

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

// ---- the update: HDD OSD 0x00259540 (ROM 0x00251ED0) ----
const LUI_400 = 0x43c80000, LUI_1 = 0x3f800000;
function update(R0, w, ctl) {
  const out = Buffer.from(R0);
  const flags = R0.readInt32LE(0x90);
  if (!(flags & 4)) return out;
  let c = R0.readInt32LE(0xac);
  if (!(flags & 8)) c = w.pal ? (c + 1 < 14 ? c + 1 : 14) : (c + 1 < 16 ? c + 1 : 16);
  if (!(flags & 8)) out.writeInt32LE(c, 0xac);
  out.writeFloatLE(ctl ? nudge(w.pose) : w.pose, 0);
  out.writeFloatLE(asFloat(LUI_400), 0x18);
  out.writeFloatLE(asFloat(LUI_1), 0x1c);
  for (const at of [4, 8, 0x10, 0x14]) out.writeInt32LE(0, at);
  let s = asFloat(LUI_1);
  if (w.page < (w.pal ? 21 : 26) && w.step < 0) {
    const K = w.pal ? 10 : 13;
    const q = div(f(w.page - K), f(K));
    s = q < 0 ? mul(s, 0) : mul(s, q);
  }
  if (w.pal ? c !== 14 : c !== 16) s = w.pal ? mul(s, div(f(c), f(14))) : mul(s, mul(f(c), asFloat(0x3d800000)));
  out.writeFloatLE(s, 0x60);
  return out;
}
// The tail: the gate before the world matrix and the draw.
function skipped(w) {
  if (BUILD === 'hdd') return w.device === 10 && w.count === (w.pal ? 25 : 30) && w.view === 2 && w.other !== w.view;
  return w.device === 1 && w.count === (w.pal ? 25 : 30) && w.view === 1 && (w.other & 0xff) === 0;
}

// ---- the world matrix and the draw's matrices: HDD OSD 0x00258F38 (ROM 0x00251C10) ----
function world(g, R, ctl) {
  const e = g.entry;
  const K = { c: words(need(e, A.wrapK, A.wrapWords * 4), 0, A.wrapWords) };
  if (BUILD === 'rom') K.double = need(e, 0x2c5768, 8).readDoubleLE(0);
  // HDD OSD: drop, grow, pi/8, X, the PAL factor at 0x0036FEE8..; ROM 2.30 has no pi/8: drop, grow, X, the PAL factor at 0x002C84E4..
  const k = words(need(e, A.consts, A.constWords * 4), 0, A.constWords);
  const [drop, grow] = k, [eighth, X, palFactor] = BUILD === 'hdd' ? k.slice(2) : [0, ...k.slice(2)];
  const [base, span] = A.vars.map((a) => word(e, a));
  const view = word(e, A.view), aspect = word(e, A.aspect), pal = word(e, A.pal) !== 0;
  const mode = R.readInt32LE(A.mode), flags = R.readInt32LE(0x90), stamp = R.readInt32LE(0x94), index = R.readInt32LE(0x694);
  const angles = [0, 4, 8].map((at, k) => wrap(ctl === 'angle' && k === 0 ? nudge(R.readFloatLE(at)) : R.readFloatLE(at), K));
  const P = vec(R, 0x10);
  let size = R.readFloatLE(0x60), lightArg = null, indexPath = false;
  const lit = mode === 1 || mode === 12;
  if (lit) {
    P[1] = sub(P[1], drop);
    indexPath = (flags & 0x4000) !== 0 || i32(stamp - base) < span || view === A.pageArg;
    lightArg = indexPath ? i32(index - 1) : 23;
    size = mul(size, grow);
  }
  // The angle word the modes leave at sp + 0x84. It is written after RotMatrix has read the angles: it does not reach L.
  let yStack = angles[1];
  if (BUILD === 'hdd') {
    if (lit) yStack = wrap(add(R.readFloatLE(4), 0), K);
    else if (mode === 0) yStack = wrap(add(angles[1], eighth), K);
  }
  let S = 1;
  if (BUILD === 'hdd') {
    const offset = word(g.scaled, A.scaleWord[0]), state = word(g.scaled, A.scaleWord[1]);
    if (state !== 5) S = mul(f(128 - offset), asFloat(0x3c000000));
  }
  const scale = BUILD === 'hdd' ? mul(size, S) : size;
  const rotated = rotMatrix(transMatrix(unit(), [0, asFloat(0x41200000), 0]), [...angles, 1]);
  const L = transMatrix(rotated.map((row, r) => (r < 3 ? row.map((x) => mul(x, scale)) : row)), P);
  const W = mulMatrix(unit(), L);
  // The Y of the mode: the jump table's target is a block whose first instruction is lui $at, imm.
  const table = need(e, A.table, A.tableCount * 4), code = need(e, A.code, A.codeLength);
  const target = mode >>> 0 < A.tableCount ? table.readUInt32LE(4 * mode) : A.fallback;
  const lui = code.readUInt32LE(target - A.code);
  if (lui >>> 16 !== 0x3c01) throw new Error(`mode ${mode}: 0x${target.toString(16)} does not start with lui $at`);
  const Y = asFloat(((lui & 0xffff) << 16) >>> 0);
  const shifted = add(ctl === 'y' ? nudge(Y) : Y, aspect === 1 ? asFloat(0xc1600000) : 0);
  const Yp = pal ? mul(shifted, palFactor) : shifted;
  const T = [X, Yp, asFloat(LUI_400), asFloat(LUI_1)];
  const VP = mat(need(e, A.vp0, 0x40), 0);
  if (ctl === 'vp') VP[0][0] = nudge(VP[0][0]);
  const VPp = mulMatrix(transMatrix(unit(), T), VP);
  return { mode, lit, lightArg, indexPath, angles, yStack, P, size, S, L, W, Y, T, VPp, pal, frame: word(e, A.frame), slot: R.readInt32LE(0x684), stamp };
}

// ---- the pass over a capture ----
export function verify(file) {
  const trace = readTraceFor(file, PROBES);
  if (!trace.complete) throw new Error(`${file}: ${trace.reason}`);
  const records = trace.probes.filter((r) => !r.preroll);
  const seen = { groups: 0, updated: 0, frozen: 0, ramps: 0, partials: 0, tails: 0, returns: 0, skips: 0, draws: 0, far: 0, lights: 0, modes: new Set(), records: new Set(), slots: new Set(), pal: new Set(), paths: new Set(), counters: new Set() };
  const groups = [];
  let g = null;
  const byPc = { [A.post]: 'post', [A.tail]: 'tail', [A.ret]: 'ret', [A.entry]: 'entry', [A.modes]: 'modes', [A.scaled]: 'scaled', [A.local]: 'local', [A.world]: 'world', [A.ytab]: 'ytab', [A.vp]: 'vp' };
  for (const r of records) {
    if (r.pc === A.upd) { g = { upd: r }; groups.push(g); continue; }
    if (!g) continue;
    if (r.pc === A.light) { if (g.entry && !g.modes && A.raLight.includes(reg(r, 31))) g.light = r; continue; }
    if (r.pc === A.draw) { if (reg(r, 31) === A.raDraw && g.vp && !g.draw) g.draw = r; continue; }
    const key = byPc[r.pc];
    if (key && !g[key]) g[key] = r;
  }
  groups.forEach((gr, n) => {
    const where = `frame ${gr.upd.frame}`;
    const last = n === groups.length - 1;
    if (!gr.post) { if (!last) problems.push(`${where}: no record at the end of the update`); return; }
    seen.groups += 1;
    const e = gr.upd;
    const at = reg(e, 4);
    const R0 = need(e, at, 0x6a0);
    const w = { pal: word(e, A.pal) !== 0, page: word(e, A.page), step: word(e, A.step), device: word(e, A.device), count: word(e, A.count), view: word(e, A.view), other: word(e, A.other), pose: need(e, A.pose, 4).readFloatLE(0) };
    seen.pal.add(w.pal);
    seen.records.add(at);
    const headers = need(e, A.headers, 8), pageWord = word(e, A.pageWord);
    seen.slots.add(pageWord);
    checkInt('caller: the record is the header table entry of the page', [at], [pageWord === 0 || pageWord === 1 ? headers.readUInt32LE(4 * pageWord) : -1], where);
    checkInt('caller: the update runs only while the device word is not 0', [w.device !== 0 ? 1 : 0], [1], where);
    check('video: the PAL word equals the capture\'s video mode', [w.pal ? 1 : 0], [PAL ? 1 : 0], where, true);
    const flags = R0.readInt32LE(0x90);
    // update
    const want = update(R0, w, false);
    const got = need(gr.post, at, 0x6a0);
    if (flags & 4) seen.updated += 1;
    if (flags & 8) seen.frozen += 1;
    if (flags & 4 && w.page < (w.pal ? 21 : 26) && w.step < 0) seen.ramps += 1;
    checkInt('update: the whole record (words)', bytesAsInts(got), bytesAsInts(want), where);
    if (flags & 4) {
      const counter = got.readInt32LE(0xac);
      seen.counters.add(counter);
      if (counter !== (w.pal ? 14 : 16)) seen.partials += 1;
      check('update: scale +0x60', [got.readFloatLE(0x60)], [want.readFloatLE(0x60)], where);
      checkInt('update: counter +0xAC', [got.readInt32LE(0xac)], [want.readInt32LE(0xac)], where);
      check('update: pose (R.x, P)', [got.readFloatLE(0), ...vec(got, 0x10)], [w.pose, ...vec(want, 0x10)], where);
      control('update: control (the pose angle moved)', [got.readFloatLE(0)], [update(R0, w, true).readFloatLE(0)]);
    }
    // gate
    const skip = skipped(w);
    checkInt('gate: the world matrix and the draw are skipped exactly when the gate holds', [gr.ret ? 1 : 0, gr.tail ? 1 : 0, gr.entry ? 1 : 0], [skip ? 1 : 0, skip ? 0 : 1, skip ? 0 : 1], where);
    if (skip) { seen.skips += 1; seen.returns += 1; return; }
    if (!gr.entry) { if (!last) problems.push(`${where}: the tail was taken and 0x${A.entry.toString(16)} has no record`); return; }
    seen.tails += 1;
    // the record the world code received is the updated one
    checkInt('entry: the record at the world code is the updated one', bytesAsInts(need(gr.entry, at, 0x6a0)), bytesAsInts(got), where);
    checkInt('entry: arguments (record, root)', [reg(gr.entry, 4), reg(gr.entry, 5)], [at, reg(e, 5)], where);
    const m = world(gr, got, null);
    seen.modes.add(m.mode);
    if (!gr.modes || !gr.local || !gr.world || !gr.ytab || !gr.vp) { if (!last) problems.push(`${where}: the world code stopped early`); return; }
    // lights
    checkInt('light: 0x00256520 called exactly when the mode is 1 or 12', [gr.light ? 1 : 0], [m.lit ? 1 : 0], where);
    if (gr.light) {
      seen.lights += 1;
      const first = reg(gr.light, 31) === A.raLight[0];
      seen.paths.add(first ? 'index' : 'fixed');
      checkInt('light: argument', [i32(gr.light.gpr[4])], [m.lightArg], where);
      checkInt('light: the call site is the index path exactly when the test passes', [first ? 1 : 0], [m.indexPath ? 1 : 0], where);
    }
    // the stack after the modes: angles, the position, the record's size
    const sp = need(gr.modes, reg(gr.modes, 29), 0xa0);
    check('modes: the wrapped angles (x, z) and the position (x, y, z)', [sp.readFloatLE(0x80), sp.readFloatLE(0x88), ...[0x90, 0x94, 0x98].map((at) => sp.readFloatLE(at))], [m.angles[0], m.angles[2], m.P[0], m.P[1], m.P[2]], where);
    check('modes: the y angle left at sp + 0x84 (dead after RotMatrix)', [sp.readFloatLE(0x84)], [m.yStack], where);
    check('modes: size +0x60 (grown in the modes 1 and 12)', [need(gr.modes, reg(gr.modes, 16), 0x70).readFloatLE(0x60)], [m.size], where);
    if (gr.scaled && BUILD === 'hdd') check('modes: S (0x00264498)', [asFloat(gr.scaled.fpr[0])], [m.S], where);
    // L, W
    const L = mat(need(gr.local, reg(gr.local, 29), 0x40), 0).flat();
    check('world: L = TransMatrix(Scale(RotMatrix(TransMatrix(I, (0, 10, 0)), R), size * S), P)', L, m.L.flat(), where);
    check('world: W = MulMatrix(I, L) at +0x20', mat(need(gr.world, reg(gr.world, 19), 0x40), 0).flat(), m.W.flat(), where);
    checkInt('world: W is the record + 0x20', [reg(gr.world, 19)], [at + 0x20], where);
    const rolled = world(gr, got, 'angle');
    control('world: control (R.x moved by one step)', mat(need(gr.world, reg(gr.world, 19), 0x40), 0).flat(), rolled.W.flat());
    // Y, the view-projection
    check('view: Y of the mode (jump table, block constant)', [need(gr.ytab, reg(gr.ytab, 29), 0xa0).readFloatLE(0x94)], [m.Y], where);
    const spv = need(gr.vp, reg(gr.vp, 29), 0xa0);
    check('view: T = (X, Y shifted and scaled, 400, 1)', vec(spv, 0x90), m.T, where);
    check('view: VPp = MulMatrix(TransMatrix(I, T), VP)', mat(spv, 0).flat(), m.VPp.flat(), where);
    control('view: control (VP moved by one step)', mat(spv, 0).flat(), world(gr, got, 'vp').VPp.flat());
    control('view: control (Y moved by one step)', vec(spv, 0x90), world(gr, got, 'y').T);
    // the draw
    // The threshold is the immediate of the lui before the compare (40.0 in both builds).
    const lui = need(gr.entry, A.nearCode, 4).readUInt32LE(0);
    if (lui >>> 16 !== 0x3c01) throw new Error(`0x${A.nearCode.toString(16)} is not lui $at`);
    const near = asFloat(((lui & 0xffff) << 16) >>> 0) < need(gr.entry, reg(gr.entry, 5), 0x10).readFloatLE(8);
    checkInt('draw: 0x002567D0 called exactly when 40.0 < root.z (the lui immediate before the compare)', [gr.draw ? 1 : 0], [near ? 1 : 0], where);
    if (!near) seen.far += 1;
    if (gr.draw) {
      seen.draws += 1;
      const d = gr.draw;
      checkInt('draw: arguments (slot, W, VPp, frame, stamp)', [d.gpr[4], d.gpr[5], d.gpr[6], d.gpr[7], d.gpr[8]].map(i32), [m.slot, at + 0x20, reg(gr.vp, 29), m.frame, m.stamp].map(i32), where);
      check('draw: W as passed', mat(need(d, reg(d, 5), 0x40), 0).flat(), m.W.flat(), where);
      check('draw: VPp as passed', mat(need(d, reg(d, 6), 0x40), 0).flat(), m.VPp.flat(), where);
    }
  });
  return { seen, tally, problems };
}

if (process.argv[1] && process.argv[1].endsWith('verify_browser_icon_header.mjs')) {
  let result;
  try { result = verify(process.argv[2]); } catch (error) { console.log(`verdict: PARTIAL ${error.message}`); process.exit(3); }
  const { seen, tally: t, problems: bad } = result;
  const list = (s) => [...s].sort((a, b) => a - b).join(', ');
  console.log(`build: ${BUILD_NAME}${PAL ? ' (PAL)' : ''}`);
  console.log(`updates ${seen.groups} (record flags with bit 4: ${seen.updated}, counter frozen by bit 8: ${seen.frozen}, leave-ramp frames: ${seen.ramps}, counter not yet full: ${seen.partials}); world code ${seen.tails}, gate returns ${seen.returns}, draws ${seen.draws}, far ${seen.far}, lights ${seen.lights}`);
  console.log(`modes ${list(seen.modes)}; records ${[...seen.records].map((a) => `0x${a.toString(16)}`).join(', ')}; pages ${list(seen.slots)}; light paths ${[...seen.paths].join(', ') || '-'}; counters ${list(seen.counters)}`);
  let equalAll = true, compared = 0;
  for (const [name, v] of Object.entries(t)) {
    if (v.controlTotal) {
      console.log(`  ${name}: ${v.control} of ${v.controlTotal} recomputations differ from the console`);
      if (v.control === 0) equalAll = false;
    } else {
      console.log(`  ${name}: ${v.equal} of ${v.total}`);
      if (v.equal !== v.total) equalAll = false;
      compared += v.total;
    }
  }
  for (const line of bad.slice(0, 14)) console.log(`  PROBLEM ${line}`);
  if (bad.length > 14) console.log(`  ... and ${bad.length - 14} more problems`);
  const core = ['update: the whole record (words)', 'update: scale +0x60', 'world: W = MulMatrix(I, L) at +0x20', 'view: VPp = MulMatrix(TransMatrix(I, T), VP)', 'draw: arguments (slot, W, VPp, frame, stamp)', 'view: Y of the mode (jump table, block constant)'];
  const missing = core.filter((name) => !t[name]?.total);
  const ok = equalAll && compared > 0 && missing.length === 0 && bad.length === 0;
  if (missing.length) console.log(`  not compared: ${missing.join('; ')}`);
  console.log(`verdict: ${ok ? `FOUND ${compared} values equal` : 'PARTIAL'}`);
  process.exit(ok ? 0 : 3);
}
