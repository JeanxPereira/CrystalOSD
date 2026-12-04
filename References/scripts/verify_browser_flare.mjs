// The Browser's selection flare, bit for bit, per frame: the per-frame tick (the position the flare follows, the three
// eases, the tint), the position code of the page's mode, and the two sprites it draws, every GS word.
//
//                         HDD OSD 1.10U   ROM 2.30
//   tick                  0x00250A40      0x00249E60   byte 0x3706D4 := 1, CopyVector(prev, pos), counter, three eases
//                                                      (0x0024DA40 / 0x00247560), colour step 0x0024DC00 / 0x00247720, mode dispatch
//   counter               0x00250980      0x00249D20   the m counter 0x3706E0 and the appear counter 0x3706E4
//   device-row position   0x0024FEB0      0x00248FF0   HDD OSD mode 2: fixed position, EC from sinf; ROM mode 1: a random start (a gate on the frame
//                                                      counter, rand % 80, rand % 40) the position drifts toward; both: the E8 and F0 ramps
//   grid position         0x002501B8      0x002494D8   the cursor item's cell (slide) or the item's own vector, ApplyMatrix with the
//                                                      page matrix, EC from sinf, the E8 ramp by the item's appear counter +0xAC
//   draw                  0x00250B00      0x00249F20   blend packet, VP * position / w, FTOI4, cull, texture + sprite (F0), texture + sprite (E8)
//
// The inputs are what the console had in memory at each entry (probes); every output is recomputed and compared with
// what it wrote or sent. The page change (0x00250768, 0x00249B58) is counted, not compared; so is the drift toward (60, 0, 400, 1)
// (HDD mode 3, 0x0024FDA0; ROM mode 2, 0x002493C8): only browser_transition_start_execute_app (0x0024EC50, the hand-off
// to a program) sets it on HDD, so no navigation of the Browser reaches it.
// A capture whose name contains -stim- has state written by memory writes (in the domain of the counter, not reached by play);
// every other capture is natural. The verdict line says which.
// CLOCK_BUILD=hdd|rom [CLOCK_VIDEO=pal] node verify_browser_flare.mjs <trace.jsonl>
import { readTraceFor, writesOf, add, sub, mul, div, sqrt, f, toInt, floatBits, asFloat, REG, matrix } from '../lib/index.mjs';
import { pick, range, pc, BUILD, BUILD_NAME, PAL } from './builds.mjs';
import { combine, root, quotient } from '../model/opening-lib.mjs';
import { sinf } from '../model/opening-libm.mjs';

const A = pick({
  hdd: {
    tick: 0x250a40, copied: 0x250a64, cin: 0x250980, cout: 0x250a6c, eased: 0x250ab8, tinted: 0x250ac0,
    devIn: 0x24feb0, devOut: 0x2501a0,
    gridIn: 0x2501b8, gridPre: 0x2502d4, gridClr: 0x250318, gridSet: 0x250324, gridApplied: 0x250334, gridOut: 0x250588,
    draw: 0x250b00, drawEnd: 0x250d80,
    block: 0x3706d0, flag761: 0x370761, pal: 0x3706b0, pageIn: 0x37072c, page: 0x370728, cursor: 0x3707c8, bases: 0x370838, angle: 0x370850,
    aspect: 0x370668, factor: 0x36fdf0, limit: 0x36fdbc, pointer: null, devMode: 2, driftMode: 3,
    pos: 0x2bd250, prev: 0x2bd280, cur: 0x2bd270, tint: 0x2bd2c0, vp: 0x2bb360, sheets: 0x2bd910, blend: 0x2bcfc0,
    P0: 0x2bd420, stride: 0x1c0, first: 0x198, count: 0x1a0, cols: 0x1a4, rows: 0x1a8, Preg: 16, Ireg: 17,
  },
  rom: {
    tick: 0x249e60, copied: 0x249e84, cin: 0x249d20, cout: 0x249e8c, eased: 0x249ed8, tinted: 0x249ee0,
    devIn: 0x248ff0, devOut: 0x2493a8,
    gridIn: 0x2494d8, gridPre: 0x249600, gridClr: 0x249644, gridSet: 0x249650, gridApplied: 0x249660, gridOut: 0x2499b8,
    draw: 0x249f20, drawEnd: 0x24a1a0,
    block: 0x2c8c34, flag761: 0x2c8cfd, pal: 0x2c8c08, pageIn: 0x2c8ccc, page: 0x2c8cc8, cursor: 0x2c8d64, bases: 0x2c8da8, angle: 0x2c8db8,
    aspect: null, factor: 0x2c83d8, limit: 0x2c83ac, pointer: 0x2c8c28,
    devMode: 1, driftMode: 2, gate: 0x249014, rand1: 0x249024, rand2: 0x249058, qword: 0x2c8bf0, step: 0x2c8c3c, target: 0x2ad800, vel: 0x2ad810,
    pos: 0x2ad7c0, prev: 0x2ad7f0, cur: 0x2ad7e0, tint: 0x2ad820, vp: 0x29bd90, sheets: 0x2ade80, blend: 0x2ad500,
    P0: 0x2ada20, stride: 0x160, first: 0x138, count: 0x140, cols: 0x144, rows: 0x148, Preg: 18, Ireg: 19,
  },
});
const B = A.block, OFF = { mode: 0, byte: 4, d8: 8, dc: 0xc, e0: 0x10, e4: 0x14, e8: 0x18, ec: 0x1c, f0: 0x20, f4: 0x24 };
const SLIDE = A.angle + 8, SLIDE_F = A.angle + 4;

const SPEC = [
  ['tick', A.tick, [[A.cur, 0x10]]],
  ['copied', A.copied, [[A.prev, 0x10], [A.cur, 0x10]]],
  ['cin', A.cin, [[B, 0x28], [A.flag761 & ~3, 8], [A.pal, 4], [A.pageIn, 4]]],
  ['cout', A.cout, [[B, 0x28]]],
  ['eased', A.eased, [[B, 0x28], [A.tint, 0x20]]],
  ['tinted', A.tinted, [[A.tint, 0x20], [B, 4]]],
  ...(A.devIn ? [
    ...(BUILD === 'hdd' ? [
      ['devIn', A.devIn, [[A.aspect, 4], [A.pal, 4], [A.pageIn, 4], [B, 0x28], [A.angle, 4], [A.factor, 4], [A.pos, 0x10]]],
      ['devOut', A.devOut, [[A.pos, 0x10], [B, 0x28]]],
    ] : [
      ['devIn', A.devIn, [[A.pal, 4], [A.pageIn, 4], [B, 0x28], [A.factor, 4], [A.pos, 0x10], [A.target, 0x10], [A.vel, 0x10], [A.step, 4], [A.qword, 8]]],
      ['gate', A.gate, []], ['rand1', A.rand1, []], ['rand2', A.rand2, []],
      ['devOut', A.devOut, [[A.pos, 0x10], [A.target, 0x10], [A.vel, 0x10], [A.cur, 0x10], [B, 0x28]]],
    ]),
  ] : []),
  ['gridIn', A.gridIn, [[A.page, 4], [A.cursor, 4], [A.bases, 0x10], [A.angle, 0x10], [A.pal, 4], [A.pageIn, 4], [B, 0x28], [A.pos, 0x10], ...(A.pointer ? [[A.pointer, 4]] : [])]],
  ['gridPre', A.gridPre, [`s${A.Ireg - 16}:0xb0`, `s${A.Preg - 16}:${'0x' + A.stride.toString(16)}`]],
  ['gridClr', A.gridClr, []],
  ['gridSet', A.gridSet, [`s${A.Ireg - 16}:0xb0`, `s${A.Preg - 16}:${'0x' + A.stride.toString(16)}`, [A.pos, 0x10]]],
  ['gridApplied', A.gridApplied, [[A.cur, 0x10]]],
  ['gridOut', A.gridOut, [[B, 0x28], [A.pos, 0x10], [A.cur, 0x10]]],
  ['draw', A.draw, [[B, 0x28], [A.tint, 0x10], [A.cur, 0x10], [A.vp, 0x40], [A.limit, 4], [A.sheets, 0x38], [A.blend, 0x30]]],
  ['drawEnd', A.drawEnd, []],
];
export const PROBES = SPEC.map(([, address, regions]) => ({ pc: pc(address), ranges: regions.map((r) => (typeof r === 'string' ? r : range(r[0], r[1]))) }));
const NAME = new Map(SPEC.map(([name, address]) => [address, name]));

// ---- reading probes ----
let PERTURB = false;
const HITS = new Map();
const hit = (name) => { if (!PERTURB) HITS.set(name, (HITS.get(name) ?? 0) + 1); };
const grab = (record, address, length) => {
  for (const m of record.mem) if (m.bytes && address >= m.address && address + length <= m.address + m.bytes.length) return m.bytes.subarray(address - m.address, address - m.address + length);
  // A moved input may point outside what was probed: the control reads zeros there and must then differ.
  if (PERTURB) return Buffer.alloc(length);
  throw new Error(`0x${record.pc.toString(16)}: 0x${address.toString(16)}+${length} was not probed`);
};
const nudge = (x) => (x === 0 ? 1 : asFloat(floatBits(x) + 1));
const W = (r, a) => grab(r, a, 4).readInt32LE(0);
const U = (r, a) => grab(r, a, 4).readUInt32LE(0);
const FL = (r, a) => grab(r, a, 4).readFloatLE(0);
const VEC = (r, a) => [0, 4, 8, 12].map((k) => FL(r, a + k));
// An input read: with the perturbation on, every one is moved one step.
const inW = (r, a) => W(r, a) + (PERTURB ? 1 : 0);
const inF = (r, a) => (PERTURB ? nudge(FL(r, a)) : FL(r, a));
// The random numbers come back masked with 0x7FFFFFFF (0x00267760), so the register holds them non-negative.
const inR = (r) => r.gpr[2] + (PERTURB ? 1 : 0);
const inV = (r, a) => (PERTURB ? VEC(r, a).map(nudge) : VEC(r, a));
const sameF = (a, b) => Object.is(a, b);
const sameV = (a, b) => a.length === b.length && a.every((x, i) => sameF(x, b[i]));
const imul = (a, b) => Math.imul(a, b);

// ---- the arithmetic of each function ----
// 0x0024DA40(n, current, target): target - (target - current) * (n - 1) / n, single precision. The function keeps n at 1 or more;
// the tick passes the literals 0x18 and 0x2C, so that guard is not reached and not modelled.
const ease = (n, cur, tgt) => sub(tgt, div(mul(sub(tgt, cur), f(n - 1)), f(n)));
// 0x0024DBD8: one component of the colour step (signed words).
const stepTo = (cur, tgt, s) => (cur < tgt ? (cur + s < tgt ? cur + s : tgt) : (cur - s < tgt ? tgt : cur - s));
// The ramp the page-in uses on E8 (device row and grid): (pageIn - c) / c with c = 13 (NTSC) or 10 (PAL); a negative factor gives E8 * 0.
const pageInRamp = (e8, pageIn, pal) => { const c = pal ? 10 : 13; const q = div(f(pageIn - c), f(c)); hit(q < 0 ? 'page-in below c' : 'page-in above c'); return q < 0 ? mul(e8, 0) : mul(e8, q); };

// The counter 0x3706E0 (m) and 0x3706E4. Returns null for the paths that call the page change.
function counter(s) {
  const wrap = s.pal ? 25 : 30;
  const advance = (m) => { hit(m === 0 ? 'm idle' : m === wrap ? 'm wraps' : 'm counts'); return m === 0 ? 0 : m === wrap ? 0 : m + 1; };
  const e4 = s.e4 + 1 < 95 ? s.e4 + 1 : 94;
  hit(s.e4 + 1 < 95 ? 'appear counts' : 'appear saturated');
  if (BUILD === 'hdd') return s.mode === 0 && s.b761 !== 0 ? { detour: true, e4 } : { e0: advance(s.e0), e4 };
  if (s.mode === 0 && s.b761 !== 0) return { detour: true, e4 };
  if (s.mode === 1 && s.b761 === 0) {
    if (s.e0 === 0) return s.e4 >= 94 ? { e0: 2, e4 } : { e0: 0, e4 };
    if (s.e0 === wrap) return { detour: true, e4 };
  }
  return { e0: advance(s.e0), e4 };
}

// ---- one tick ----
function checkTick(t, tally, problem, found) {
  const frame = (t.entry ?? t.cin ?? t.cout)?.frame;
  const tell = (cat, ok, what) => { tally.bump(cat, ok); if (!ok) problem(`${cat}: frame ${frame}: ${what}`); };
  if (t.entry && t.copied) tell('copy', sameV(VEC(t.copied, A.prev), inV(t.entry, A.cur)) && sameV(VEC(t.copied, A.cur), VEC(t.entry, A.cur)), 'CopyVector(prev, position)');
  if (!t.cin || !t.cout || !t.eased || !t.tinted) { if (t.cin) tally.bump('incomplete', true); return; }
  tell('copy', grab(t.eased, B + OFF.byte, 1)[0] === 1, 'byte 0x3706D4 := 1 by the tick');
  const mode = W(t.cin, B + OFF.mode);
  const pal = W(t.cin, A.pal) !== 0;
  const b761 = grab(t.cin, A.flag761, 1)[0];
  const want = counter({ mode: mode + (PERTURB ? 1 : 0), b761, e0: inW(t.cin, B + OFF.e0), e4: inW(t.cin, B + OFF.e4), pal });
  if (want.detour) tally.bump('detour', true);
  else tell('counter', W(t.cout, B + OFF.e0) === want.e0, `E0 ${W(t.cin, B + OFF.e0)} -> ${W(t.cout, B + OFF.e0)}, want ${want.e0}`);
  tell('counter', W(t.cout, B + OFF.e4) === want.e4, `E4 ${W(t.cin, B + OFF.e4)} -> ${W(t.cout, B + OFF.e4)}, want ${want.e4}`);
  // The three eases: D8 toward DC over 24, E8 toward EC over 44, F0 toward F4 over 44.
  const eases = [['D8', 24, OFF.d8, OFF.dc], ['E8', 44, OFF.e8, OFF.ec], ['F0', 44, OFF.f0, OFF.f4]];
  for (const [label, n, cur, tgt] of eases) {
    const wantE = ease(n, inF(t.cout, B + cur), inF(t.cout, B + tgt));
    const gotE = FL(t.eased, B + cur);
    tell('ease', sameF(gotE, wantE), `${label} ${FL(t.cout, B + cur)} -> ${gotE}, want ${wantE} (target ${FL(t.cout, B + tgt)})`);
  }
  // The colour step (step 2) on the four components.
  for (let k = 0; k < 4; k++) {
    const cur = inW(t.eased, A.tint + 4 * k), tgt = W(t.eased, A.tint + 0x10 + 4 * k);
    tell('colour', W(t.tinted, A.tint + 4 * k) === stepTo(cur, tgt, 2), `colour ${k}: ${cur} toward ${tgt} gave ${W(t.tinted, A.tint + 4 * k)}`);
  }
  const mode2 = W(t.tinted, B);
  let final = null;
  if (mode2 === A.devMode) {
    if (!t.devIn || !t.devOut) { tell('dispatch', false, 'device-row mode without its position code'); return; }
    final = BUILD === 'hdd' ? deviceRow(t, tell, pal) : deviceRowDrift(t, tell, pal);
  } else if (mode2 === A.driftMode) {
    tally.bump('drift', true); tell('dispatch', !t.gridIn && !t.devIn, `drift mode ${mode2} ran the grid code`);
  } else {
    if (!t.gridIn) { tell('dispatch', false, `mode ${mode2} without the grid code`); return; }
    final = grid(t, tell, pal, tally);
  }
  t.final = final;
}

// The E8 and F0 ramps both device rows apply after the position (HDD 0x0024FEB0, ROM 0x00248FF0): the page-in ramp on E8
// while the page-in counter is below 26 (21 PAL); then, with the counter m not zero and the appear counter at 94, E8 times
// (n - m) / n and, when F4 is positive, F0 = (n - m) / 60 (50 PAL) times the factor (HDD 0x0036FDF0, ROM 0x002C83D8).
function deviceRamps(i, pal) {
  const e8in = inF(i, B + OFF.e8);
  const pageIn = inW(i, A.pageIn), m = inW(i, B + OFF.e0), e4 = inW(i, B + OFF.e4), n = pal ? 25 : 30;
  let e8 = e8in, f0 = inF(i, B + OFF.f0);
  if (pageIn < (pal ? 21 : 26)) { hit('devrow page-in'); e8 = pageInRamp(e8in, pageIn, pal); }
  else if (m !== 0 && e4 >= 94) {
    hit('devrow m ramp');
    const q = div(f(n - m), f(n));
    hit(q < 0 ? 'devrow m negative' : 'devrow m positive');
    e8 = q < 0 ? mul(e8in, 0) : mul(e8in, q);
    if (inF(i, B + OFF.f4) > 0) {
      const d = pal ? 50 : 60, q2 = div(f(n - m), f(d));
      hit(q2 < 0 ? 'devrow F0 zero' : 'devrow F0 ramp');
      f0 = q2 < 0 ? 0 : mul(q2, inF(i, A.factor));
    }
  }
  return { e8, f0, e8in, pageIn, m };
}
function tellRamps(o, i, tell, r) {
  tell('devrow', sameF(FL(o, B + OFF.e8), r.e8), `E8 ${r.e8in} -> ${FL(o, B + OFF.e8)}, want ${r.e8} (page-in ${r.pageIn}, m ${r.m})`);
  tell('devrow', sameF(FL(o, B + OFF.f0), r.f0), `F0 ${FL(i, B + OFF.f0)} -> ${FL(o, B + OFF.f0)}, want ${r.f0}`);
}

// Mode 2 (HDD OSD): 0x0024FEB0.
function deviceRow(t, tell, pal) {
  const i = t.devIn, o = t.devOut;
  const aspect = W(i, A.aspect);
  const y = add(f(aspect === 1 ? -12 : 0), -58);
  hit(aspect === 1 ? 'devrow aspect 1' : 'devrow aspect 0');
  const pos = [-106, y, 400, 1];
  const ec = add(f(toInt(mul(sinf(inF(i, A.angle)), 240))), 928);
  const r = deviceRamps(i, pal);
  tell('devrow', sameV(VEC(o, A.pos), pos), `position ${VEC(o, A.pos)}, want ${pos}`);
  tell('devrow', sameF(FL(o, B + OFF.ec), ec), `EC ${FL(o, B + OFF.ec)}, want ${ec} (angle ${FL(i, A.angle)})`);
  tellRamps(o, i, tell, r);
  return VEC(o, A.pos);
}

// sceVu0Normalize (HDD 0x0027AED8, ROM 0x0027381C; verify_view_matrix.mjs): x*x + y*y, + z*z; Q = sqrt; Q = 1 / that; xyz * Q; w is cleared.
const normalize = (v) => {
  const length = add(0, root(add(add(mul(v[0], v[0]), mul(v[1], v[1])), mul(v[2], v[2]))));
  const q = quotient(1, length);
  return [mul(v[0], q), mul(v[1], q), mul(v[2], q), 0];
};
// ROM 0x00247900 (HDD 0x0024DDE0): out = target - position, the absolute values of x, y, z taken before out is normalized, and
// the distance: 2^31 when their sum exceeds 4000, else the square root of the sum of their squares. The callers only ask whether
// the distance exceeds 64 (ROM mode 1) or 2 (mode 2). A sum of absolute values above 4000 gives a sum of squares above 4000^2 / 3,
// a square root above 2309, so that branch answers "farther" exactly as the square root does and is not modelled apart.
const aim = (target, pos) => {
  // vsub.xyzw also computes the w lane; nothing reads it (normalize clears w, the sums use x, y, z).
  const out = [0, 1, 2].map((k) => sub(target[k], pos[k]));
  const distance = sqrt(add(add(mul(out[0], out[0]), mul(out[1], out[1])), mul(out[2], out[2])));
  return { direction: normalize(out), distance };
};

// Mode 1 (ROM 2.30): 0x00248FF0. When the frame counter qword 0x002C8BF0 is a multiple of 300 (0x00263CE0, a 64-bit
// remainder) a new target is drawn: (rand % 80 - 40, rand % 40 - 20, 200, 1) (0x00267760; the two results are probed as
// inputs). The position drifts toward the target: when the distance exceeds 64 the velocity 0x002AD810 is normalized and eased
// toward the direction over 36 frames (0x00247680, the ease of 0x00247560), then position += velocity * step (0x002C8C3C).
function deviceRowDrift(t, tell, pal) {
  const i = t.devIn, o = t.devOut;
  const counter = grab(i, A.qword, 8).readBigInt64LE(0) + (PERTURB ? 1n : 0n);
  const again = counter % 300n === 0n;
  hit(again ? 'drift new target' : 'drift same target');
  tell('devrow', (t.gate ? (t.gate.gpr[2] | 0) === 0 : false) === again, `gate ${t.gate ? t.gate.gpr[2] | 0 : 'missing'} for counter ${counter}`);
  let target = inV(i, A.target);
  if (again) {
    if (!t.rand1 || !t.rand2) { tell('devrow', false, 'a new target without its two random numbers'); return null; }
    target = [add(f(inR(t.rand1) % 80), -40), add(f(inR(t.rand2) % 40), -20), 200, 1];
  }
  const pos = inV(i, A.pos);
  const { direction, distance } = aim(target, pos);
  let vel = inV(i, A.vel);
  hit(64 < distance ? 'drift far' : 'drift near');
  if (64 < distance) {
    const unit = normalize(vel);
    vel = [ease(36, unit[0], direction[0]), ease(36, unit[1], direction[1]), ease(36, unit[2], direction[2]), unit[3]];
  }
  const step = inF(i, A.step);
  const moved = [add(pos[0], mul(vel[0], step)), add(pos[1], mul(vel[1], step)), add(pos[2], mul(vel[2], step)), pos[3]];
  tell('devrow', sameV(VEC(o, A.target), target), `target ${VEC(o, A.target)}, want ${target}`);
  tell('devrow', sameV(VEC(o, A.vel), vel), `velocity ${VEC(o, A.vel)}, want ${vel}`);
  tell('devrow', sameV(VEC(o, A.pos), moved), `position ${VEC(o, A.pos)}, want ${moved}`);
  tell('devrow', sameV(VEC(o, A.cur), moved), `copy ${VEC(o, A.cur)}, want ${moved}`);
  tellRamps(o, i, tell, deviceRamps(i, pal));
  return moved;
}

// Mode 0 and the others: 0x002501B8 (ROM 0x002494D8).
function grid(t, tell, pal, tally) {
  const g = t.gridIn;
  if (A.pointer && W(g, A.pointer) !== 0) { tally.bump('pointer', true); return null; }
  const page = W(g, A.page), cursor = inW(g, A.cursor);
  const base = U(g, A.bases + 4 * page);
  const item = (base + imul(0x6a0, cursor)) >>> 0;
  const slide = W(g, SLIDE) !== 0;
  const e8in = inF(g, B + OFF.e8), pageIn = inW(g, A.pageIn), m = inW(g, B + OFF.e0);
  const out = t.gridOut;
  if (!out) { tell('grid', false, 'no return'); return null; }
  let pos, record = null, P = null;
  const set = t.gridSet, pre = t.gridPre;
  const rec = set ?? pre;
  if (rec) {
    P = Number(rec.gpr[A.Preg]) >>> 0;
    record = Number(rec.gpr[A.Ireg]) >>> 0;
    tell('grid', P === ((A.P0 + A.stride * page) >>> 0) && record === item, `records ${P.toString(16)}, ${record.toString(16)}; want ${(A.P0 + A.stride * page).toString(16)}, ${item.toString(16)}`);
  }
  let cleared;
  hit(slide ? 'grid slide' : 'grid item vector');
  if (!slide) {
    // The item's own vector, when its flag 4 is set and its index is inside the page's list.
    if (!pre) { tell('grid', false, 'no item probe'); return null; }
    const flags = U(pre, item + 0x90);
    const index = imul((base - item) | 0, 0x8c13521d | 0) >> 5;
    cleared = !(flags & 4) || !(index < W(pre, P + A.count));
    hit(cleared ? (flags & 4 ? 'grid clear by index' : 'grid clear by flag') : 'grid set from item');
    if (!cleared) pos = inV(pre, item + 0x10);
  } else {
    if (!set) { tell('grid', false, 'no position probe'); return null; }
    const first = W(set, P + A.first), cols = W(set, P + A.cols), rows = W(set, P + A.rows), count = W(set, P + A.count);
    if (cols === 0) { tell('grid', false, 'columns 0'); return null; }
    const d = cursor - first, rem = d % cols, quo = (d - rem) / cols;
    const x = add(add(add(-inF(set, P + 0xf0), 3), 12), mul(f(rem), 24));
    let y = add(add(add(-inF(set, P + 0xf4), 2), 12), mul(f(quo), 24));
    hit(d < imul(rows - 1, cols) ? (cursor + cols < count ? 'grid slide row kept' : 'grid slide row float') : 'grid slide last row');
    if (d < imul(rows - 1, cols) && !(cursor + cols < count)) y = add(y, inF(g, SLIDE_F));
    const old = inV(g, A.pos);
    pos = [x, y, old[2], old[3]];
    cleared = false;
  }
  if (cleared) {
    tell('grid', !!t.gridClr && !t.gridSet, 'the clear path');
    tell('grid', grab(out, B + OFF.byte, 1)[0] === 0, `byte 0x3706D4 after the clear: ${grab(out, B + OFF.byte, 1)[0]}`);
    tell('grid', sameF(FL(out, B + OFF.e8), FL(g, B + OFF.e8)) && sameF(FL(out, B + OFF.ec), FL(g, B + OFF.ec)), 'E8 and EC kept by the clear');
    return VEC(out, A.cur);
  }
  if (!set || !t.gridApplied) { tell('grid', false, 'no ApplyMatrix probe'); return null; }
  tell('grid', sameV(VEC(set, A.pos), pos), `position ${VEC(set, A.pos)}, want ${pos}`);
  const matrixP = matrix(grab(set, P + 0x30, 0x40));
  const applied = combine(PERTURB ? matrixP.map((r) => r.map(nudge)) : matrixP, pos);
  tell('grid', sameV(VEC(t.gridApplied, A.cur), applied), `ApplyMatrix ${VEC(t.gridApplied, A.cur)}, want ${applied}`);
  tell('grid', sameV(VEC(out, A.cur), applied), 'the position kept in the return');
  const ec = add(f(toInt(mul(sinf(inF(g, A.angle)), 288))), 1088);
  tell('grid', sameF(FL(out, B + OFF.ec), ec), `EC ${FL(out, B + OFF.ec)}, want ${ec} (angle ${FL(g, A.angle)})`);
  // E8: the item's appear counter below 16 (14 on PAL) scales it by the counter; otherwise the page-in ramp, then the m counter.
  const a1 = inW(set, record + 0xac);
  let e8;
  hit(a1 < (pal ? 14 : 16) ? 'grid appear ramp' : pageIn < (pal ? 21 : 26) ? 'grid page-in' : m === 0 ? 'grid m idle' : 'grid m ramp');
  if (a1 < (pal ? 14 : 16)) {
    const q = pal ? div(f(a1), 14) : mul(f(a1), 0.0625);
    hit(q < 0 ? 'grid appear negative' : 'grid appear positive');
    e8 = q < 0 ? mul(e8in, 0) : mul(e8in, q);
  } else if (pageIn < (pal ? 21 : 26)) e8 = pageInRamp(e8in, pageIn, pal);
  else if (m === 0) e8 = e8in;
  else {
    const n = pal ? 25 : 30, q = div(f(m - 1), f(n));
    hit(q < 0 ? 'grid m negative' : 'grid m positive');
    e8 = q < 0 ? mul(e8in, 0) : mul(e8in, q);
  }
  tell('grid', sameF(FL(out, B + OFF.e8), e8), `E8 ${e8in} -> ${FL(out, B + OFF.e8)}, want ${e8} (appear ${a1}, page-in ${pageIn}, m ${m})`);
  tell('grid', grab(out, B + OFF.byte, 1)[0] === 1, 'byte 0x3706D4 stays 1');
  return VEC(out, A.cur);
}

// ---- the draw: every GS word ----
const reg = (packet) => writesOf(packet).map((e) => [e.reg, e.value]);
const U64 = (x) => BigInt.asUintN(64, x);
function drawWords(d) {
  const flagByte = grab(d, B + OFF.byte, 1)[0];
  if (!flagByte) return [];
  const table = (mode, field) => grab(d, A.blend + 0x30 * mode + 8 * field, 8).readBigUInt64LE(0);
  const alpha = U64(table(0, 0) | (table(0, 1) << 2n) | (table(0, 2) << 4n) | (table(0, 3) << 6n) | (table(0, 4) << 32n));
  const packets = [[[REG.TEST, 0x30000n], [REG.ALPHA, alpha], [REG.CLAMP, 5n]]];
  const vp = matrix(grab(d, A.vp, 0x40));
  const v = combine(PERTURB ? vp.map((r) => r.map(nudge)) : vp, inV(d, A.cur));
  const r = div(1, v[3]);
  // The console also scales w (w * (1 / w)); nothing reads it afterwards.
  const s = [mul(v[0], r), mul(v[1], r), mul(v[2], r)];
  const limit = inF(d, A.limit);
  // 0x0024DD68: out of the view when z <= 0, limit <= z, x <= 0, 4096 <= x, y <= 0 or 4096 <= y.
  const out = s[2] <= 0 || limit <= s[2] || s[0] <= 0 || 4096 <= s[0] || s[1] <= 0 || 4096 <= s[1];
  if (out) { hit(`draw culled (z ${s[2] <= 0 ? '<=0' : limit <= s[2] ? '>=limit' : 'ok'})`); return { packets, out }; }
  const X = f(toInt(mul(s[0], 16))), Y = f(toInt(mul(s[1], 16)));
  const colour = [0, 1, 2, 3].map((k) => BigInt(W(d, A.tint + 4 * k)));
  const sheet = (index) => {
    const at = A.sheets + 0x1c * index;
    const tbp = BigInt(U(d, at)), psm = BigInt(U(d, at + 8)), tbw = BigInt(U(d, at + 0xc)), tw = BigInt(U(d, at + 0x10)), th = BigInt(U(d, at + 0x14)), cbp = BigInt(U(d, at + 0x18));
    const field = psm === 1n ? 0n : psm;
    const tex0 = U64(tbp | (0x8000n << 37n) | (tw << 26n) | (0x8000n << 19n) | (tbw << 14n) | (field << 20n) | (th << 30n) | (cbp << 37n) | (0x8200n << 46n));
    return [[REG.TEX0, tex0], [REG.CLAMP, 5n], [REG.TEX1, 0x61n]];
  };
  const sprite = (size) => {
    const x0 = BigInt(Math.trunc(sub(X, size))), x1 = BigInt(Math.trunc(add(X, size)));
    const y0 = BigInt(Math.trunc(sub(Y, mul(size, 0.5)))), y1 = BigInt(Math.trunc(add(Y, mul(size, 0.5))));
    const rgbaq = U64((colour[0] | (colour[3] << 24n)) | ((colour[2] << 16n) | (colour[1] << 8n)));
    return [[REG.PRIM, 0x156n], [REG.RGBAQ, rgbaq], [REG.UV, 0n], [REG.XYZ2, U64(x0 | (y0 << 16n) | (7n << 32n))], [REG.UV, 0x3f003f0n], [REG.XYZ2, U64(x1 | (y1 << 16n) | (7n << 32n))]];
  };
  const f0 = inF(d, B + OFF.f0), e8 = inF(d, B + OFF.e8);
  hit(`draw sprites ${(0 < f0 ? 1 : 0) + (0 < e8 ? 1 : 0)}`);
  if (0 < f0) packets.push(sheet(0), sprite(f0));
  if (0 < e8) packets.push(sheet(1), sprite(e8));
  return { packets, out };
}
const sameWrites = (a, b) => a.length === b.length && a.every((w, i) => w[0] === b[i][0] && w[1] === b[i][1]);

export function verify(file, { perturb = false } = {}) {
  PERTURB = perturb;
  HITS.clear();
  const trace = readTraceFor(file, PROBES);
  if (!trace.complete) throw new Error(`${file}: ${trace.reason}`);
  const counts = {}, bad = {}, problems = [];
  const tally = { bump: (cat, ok) => { counts[cat] = (counts[cat] ?? 0) + 1; if (!ok) bad[cat] = (bad[cat] ?? 0) + 1; } };
  const problem = (text) => { if (problems.length < 14) problems.push(text); };
  const modes = new Map();
  let tick = null, openDraw = null;
  const closeTick = () => {
    if (tick) {
      checkTick(tick, tally, problem);
      const mode = tick.tinted ? W(tick.tinted, B) : null;
      if (mode !== null) modes.set(mode, (modes.get(mode) ?? 0) + 1);
      // The draws after a tick read the position it left.
      if (tick.final) for (const d of tick.draws) { const same = sameV(VEC(d, A.cur), tick.final); tally.bump('chain', same); if (!same) problem(`chain: frame ${d.frame}: the draw reads ${VEC(d, A.cur)}, the tick left ${tick.final}`); }
    }
    tick = null;
  };
  for (const record of trace.probes) {
    if (record.preroll) continue;
    const name = NAME.get(record.pc);
    if (name === undefined) continue;
    if (name === 'tick') { closeTick(); tick = { entry: record, draws: [] }; continue; }
    if (name === 'draw') { openDraw = record; continue; }
    if (name === 'drawEnd') {
      if (!openDraw) continue;
      const d = openDraw; openDraw = null;
      const packets = trace.packets.slice(d.at, record.at).map(reg);
      const want = drawWords(d);
      if (Array.isArray(want)) { tally.bump('draw off', packets.length === 0); continue; }
      const ok = packets.length === want.packets.length && packets.every((p, i) => sameWrites(p, want.packets[i]));
      tally.bump(want.out ? 'draw culled' : 'draw', ok);
      if (!ok) problem(`draw: frame ${d.frame}: ${packets.length} packets, want ${want.packets.length}; got ${JSON.stringify(packets, (k, v) => (typeof v === 'bigint' ? v.toString(16) : v))}`);
      if (tick) tick.draws.push(d);
      continue;
    }
    if (!tick) continue;
    tick[name] = record;
  }
  closeTick();
  return { counts, bad, problems, modes, frames: trace.frame, hits: new Map(HITS) };
}

const CHECKED = ['copy', 'counter', 'ease', 'colour', 'devrow', 'grid', 'draw', 'draw culled', 'draw off', 'chain', 'dispatch'];
if (process.argv[1] && process.argv[1].endsWith('verify_browser_flare.mjs')) {
  const file = process.argv[2];
  const r = verify(file), control = verify(file, { perturb: true });
  const line = (c) => CHECKED.concat(['detour', 'drift', 'pointer', 'incomplete']).filter((k) => c.counts[k]).map((k) => `${k} ${c.counts[k]}${c.bad[k] ? ` (${c.bad[k]} differ)` : ''}`).join('; ');
  const stimulated = /-stim-/.test(file);
  console.log(`build: ${BUILD_NAME}${PAL ? ' PAL' : ''}; capture: ${stimulated ? 'stimulated (state written by memory writes, inside the counters domain)' : 'natural (nothing written)'}`);
  console.log(`modes by tick: ${[...r.modes].map(([k, v]) => `${k}: ${v}`).join(', ')}`);
  console.log(line(r));
  console.log(`${stimulated ? 'branches (reached by the writes, not by play)' : 'branches (natural)'}: ${[...r.hits].sort().map(([k, v]) => `${k} ${v}`).join('; ')}`);
  for (const p of r.problems) console.log(`  ${p}`);
  const mismatches = CHECKED.reduce((n, k) => n + (r.bad[k] ?? 0), 0);
  const controlBad = CHECKED.reduce((n, k) => n + (control.bad[k] ?? 0), 0);
  const compared = CHECKED.reduce((n, k) => n + (r.counts[k] ?? 0), 0);
  console.log(`control (every input moved one step): ${controlBad} differ; per kind ${CHECKED.filter((k) => control.bad[k]).map((k) => `${k} ${control.bad[k]}`).join(', ')}`);
  const sensitive = CHECKED.filter((k) => r.counts[k] && !control.bad[k]);
  const ok = compared > 0 && mismatches === 0 && controlBad > 0 && (r.counts.draw ?? 0) > 0;
  console.log(`not sensitive to the control: ${sensitive.join(', ') || 'none'}`);
  console.log(`verdict: ${ok ? `FOUND ${compared} comparisons equal, ${r.counts.draw ?? 0} draws word for word${stimulated ? ' (stimulated: a refuter of the arithmetic, not a state the console reaches)' : ''}` : 'PARTIAL'}`);
  process.exit(ok ? 0 : 3);
}
