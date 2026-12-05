// node tests/app/browser_transition_expected.mjs <out file>
// The oracle of BrowserTransitionTest: synthetic inputs through the formulas of References/scripts/verify_browser_transition.mjs
// (HDD OSD 1.10U, NTSC and PAL), each line `kind inputs | outputs` in hex words. No Sony data.
import * as fs from 'node:fs';
import * as path from 'node:path';
import { pathToFileURL, fileURLToPath } from 'node:url';

process.env.CLOCK_BUILD = 'hdd';
const root = fileURLToPath(new URL('../../', import.meta.url));
const href = (p) => pathToFileURL(path.join(root, p)).href;
const { add, sub, mul, div, f, floatBits } = await import(href('References/lib/ee-float.mjs'));
const { rotMatrix, transMatrix, unit, subVector } = await import(href('References/model/opening-lib.mjs'));

const out = process.argv[2];
if (!out) throw new Error('usage: node tests/app/browser_transition_expected.mjs <out file>');

const fl = (x) => Math.fround(x);
const W = (x) => floatBits(x) >>> 0;
const hex = (words) => words.map((w) => (w >>> 0).toString(16)).join(' ');
const lines = [];
const emit = (kind, inputs, outputs) => lines.push(`${kind} ${hex(inputs)} | ${hex(outputs)}`);
const flat = (m) => m.flat().map(W);
const lanes = (v) => v.map(W);

let seed = 24680;
const rand = (n) => { seed = (Math.imul(seed, 1103515245) + 12345) >>> 0; return (seed >>> 8) % n; };
const pick = (a) => a[rand(a.length)];
const real = (lo, hi) => fl(lo + (hi - lo) * (rand(100000) / 100000));

// 0x0024DA40 / 0x0024DB60: one step of the ease of a lane toward its target over n frames
const easeLane = (cur, target, n) => { const m = n > 0 ? n : 1; return sub(target, div(mul(sub(target, cur), f(m - 1)), f(m))); };

// 0x00254578: words 0x3707DC.. are 0
function pageTick(p) {
  let d = p.d.slice();
  let e = p.e.slice();
  if (p.mode === 1 || p.mode === 0) {
    const ne = p.mode === 1 ? p.ne : 16;
    const nd = p.mode === 1 ? p.nd : 24;
    e = e.map((x, i) => (i < 3 ? easeLane(x, p.te[i], ne) : x));
    d = d.map((x, i) => (i < 3 ? easeLane(x, p.td[i], nd) : x));
  }
  const rot = [sub(e[0], 0), e[1], add(e[2], 0), p.rot[3]];
  const pos = [d[0], add(d[1], 0), sub(d[2], 0), p.pos[3]];
  const matrix = transMatrix(rotMatrix(unit(), rot), pos);
  return { d, e, rot, pos, matrix };
}

const page = (mode) => ({
  mode, ne: pick([16, 12, 0, 20]), nd: pick([18, 24, 1, 30]),
  pos: [real(-50, 50), real(-30, 30), real(0, 300), 1], rot: [real(-1, 1), real(-1, 1), real(-1, 1), 1],
  td: [real(-50, 50), real(-30, 30), real(0, 300), 1], te: [real(-1, 1), real(-1, 1), real(-1, 1), 1],
  d: [real(-50, 50), real(-30, 30), real(0, 300), 1], e: [real(-1, 1), real(-1, 1), real(-1, 1), 1],
});
const pageWords = (p) => [p.mode, p.ne, p.nd, ...lanes(p.pos), ...lanes(p.rot), ...lanes(p.td), ...lanes(p.te), ...lanes(p.d), ...lanes(p.e)];

for (let n = 0; n < 120; n++) {
  const p = page(pick([0, 1, 1, 2, 5]));
  const t = pageTick(p);
  emit('tick', pageWords(p), [...lanes(t.d), ...lanes(t.e), ...lanes(t.rot), ...lanes(t.pos), ...flat(t.matrix)]);
}

// 0x002528D8 with 0x002544F8: the leave target
for (let n = 0; n < 24; n++) {
  const p = page(pick([0, 1]));
  const x = real(-60, 60), y = real(-40, 40), k = pick([1.1, 0.5, 2.25].map(fl));
  const t = { tp: [mul(-x, k), -y, 0, 1], tr: p.rot, d: p.pos, e: p.rot };
  emit('leave', [...lanes(p.pos), ...lanes(p.rot), W(x), W(y), W(k)], [...lanes(t.tp), ...lanes(t.tr), ...lanes(t.d), ...lanes(t.e), 1, 16, 0x12]);
}

// 0x00252A80: the slide start
for (let n = 0; n < 24; n++) {
  const p = page(pick([0, 1]));
  const cx = real(-60, 60), cy = real(-40, 40), k = real(-1, 1);
  const e = [k, 0, 0, 1];
  const d = [-cx, -cy, 0, p.d[3]];
  emit('slide', [W(cx), W(cy), W(k), ...lanes(p.d)], [...lanes(d), ...lanes(e), 1, 16, 0x12]);
}

// 0x002554B8 and 0x002555F8: the page at rest
for (let n = 0; n < 12; n++) {
  const angle = real(-1, 1), y = real(0, 5), depth = real(60, 300);
  const p = { mode: 0, ne: 16, nd: 18, pos: [0, 0, 0, 1], rot: [0, 0, 0, 1], te: [angle, 0, 0, 1], e: [angle, 0, 0, 1], td: [0, y, depth, 1], d: [0, y, depth, 1] };
  const t = pageTick(p);
  emit('enter', [W(angle), W(y), W(depth)], [...lanes(t.d), ...lanes(t.e), ...lanes(t.rot), ...lanes(t.pos), ...flat(t.matrix)]);
}

// 0x00252DD8, 0x00252E50, 0x00252F10, 0x00252F80
const KS = ['lift', 'l0', 'l1', 'r0', 'r1', 'c0', 'c1', 'spin', 'lx', 'rx', 'ry'];
function setter(which, angles, x, K) {
  const neg = x < 0;
  const base = [...angles, 1];
  let b;
  let delta;
  if (which === 0) {
    const v = base.slice();
    v[1] = add(v[1], K.lift);
    b = base;
    delta = subVector(v, base);
  } else if (which === 1) {
    const local = neg ? [K.l0, K.l1, 0, 1] : [K.r0, K.r1, 0, 1];
    b = base;
    delta = subVector(local, base);
  } else if (which === 2) {
    b = [K.c0, K.c1, 0, 1];
    delta = subVector([K.c0, 0, 0, 1], b);
  } else {
    b = neg ? [K.lx, K.spin, 0, 1] : [K.rx, K.ry, 0, 1];
    delta = subVector([K.spin, 0, 0, 1], b);
  }
  return { base: b.slice(0, 3), delta: delta.slice(0, 3) };
}
for (const which of [0, 1, 2, 3]) {
  for (let n = 0; n < 16; n++) {
    const K = Object.fromEntries(KS.map((k) => [k, real(-2, 2)]));
    const angles = [real(-3, 3), real(-3, 3), real(-3, 3)];
    const x = pick([real(-50, -1), real(1, 50), 0]);
    const r = setter(which, angles, x, K);
    emit('set', [which, ...lanes(angles), W(x), ...KS.map((k) => W(K[k]))], [0, 1, ...lanes(r.base), ...lanes(r.delta)]);
  }
}

// 0x00257860 with 0x002577A8: the angles of an item
for (let n = 0; n < 96; n++) {
  const pal = pick([0, 1]);
  const full = pal ? 21 : 26;
  const active = pick([0, 1, 1, 1]);
  const counter = pick([0, 1, 5, full - 2, full - 1]);
  const base = [real(-3, 3), real(-3, 3), real(-3, 3)];
  const delta = [real(-3, 3), real(-3, 3), real(-3, 3)];
  const angles = [real(-3, 3), real(-3, 3), real(-3, 3)];
  const itemAngle = real(1, 2);
  let a = angles;
  let c = counter;
  let on = active;
  if (active) {
    c += 1;
    const t = div(f(c), full);
    a = [0, 1, 2].map((i) => add(base[i], mul(delta[i], t)));
    if (c === full) on = 0;
  } else a = [itemAngle, 0, 0];
  emit('pose', [active, counter, ...lanes(base), ...lanes(delta), ...lanes(angles), pal, W(itemAngle)], [...lanes(a), c, on]);
}

// 0x00257860: the scale of an item through the page-in
function scale(v) {
  let f20 = 1;
  const pal = v.pal !== 0;
  const c = v.pageIn;
  if (pal ? c < 0x15 : c < 0x1a) {
    const wide = (k) => ((k - 2) >>> 0) < 8 || k === 1 || k >= 12;
    const cursorFactor = (kind) => {
      if (wide(kind)) return div(mul(f20, f((pal ? 0x1f : 0x27) - c)), pal ? 10 : 13);
      return div(mul(f20, f((pal ? 0x1a : 0x20) - c)), pal ? 5 : 6);
    };
    if (v.step < 0 && v.crossed === 1) {
      if (v.cursor && v.control !== 2) f20 = cursorFactor(v.kindNew);
    } else if (v.crossed === 0) {
      if (v.step >= 0) { if (v.cursor) f20 = cursorFactor(v.kindOld); }
      else {
        const ratio = div(f(c - (pal ? 10 : 13)), pal ? 10 : 13);
        f20 = ratio < 0 ? mul(f20, 0) : mul(f20, ratio);
      }
    }
  }
  return f20;
}
for (let n = 0; n < 480; n++) {
  const pal = pick([0, 1]);
  const full = pal ? 21 : 26;
  const v = {
    pal, pageIn: n < 100 ? n % (full + 1) : pick([0, 1, 5, 9, 10, 12, 13, 14, 20, 21, 24, 25, 26]),
    step: pick([-1, 1]), crossed: pick([0, 1]), kindNew: pick([0, 1, 2, 5, 9, 10, 11, 12, 13, -1]), kindOld: pick([0, 1, 2, 5, 9, 10, 11, 12, 13, -1]),
    control: pick([0, 0, 2]), cursor: pick([0, 1]),
  };
  emit('scale', [v.pal, v.pageIn, v.step, v.crossed, v.kindNew, v.kindOld, v.control, v.cursor], [W(scale(v))]);
}

// 0x00257860: the appear counter
for (let n = 0; n < 40; n++) {
  const pal = pick([0, 1]);
  const s = pick([1, 1, real(0, 3)]);
  const ac = n < 18 ? n % 18 : pick([0, 3, 13, 14, 15, 16]);
  const r = ac !== (pal ? 14 : 16) ? (pal ? mul(s, div(f(ac), 14)) : mul(s, mul(f(ac), 0.0625))) : s;
  emit('appear', [W(s), ac, pal], [W(r)]);
}

fs.writeFileSync(out, lines.join('\n') + '\n');
console.log(`${lines.length} cases`);
