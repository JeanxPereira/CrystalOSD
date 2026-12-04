// node tests/app/browser_flare_expected.mjs <out file>
// The oracle of BrowserFlareTest: synthetic inputs through the formulas of References/scripts/verify_browser_flare.mjs
// (HDD OSD 1.10U), each line `kind inputs | outputs` in hex words. No Sony data.
import * as fs from 'node:fs';
import * as path from 'node:path';
import { pathToFileURL, fileURLToPath } from 'node:url';

process.env.CLOCK_BUILD = 'hdd';
const root = fileURLToPath(new URL('../../', import.meta.url));
const href = (p) => pathToFileURL(path.join(root, p)).href;
const { add, sub, mul, div, f, toInt, floatBits, asFloat } = await import(href('References/lib/ee-float.mjs'));
const { combine, rotMatrix, transMatrix, unit } = await import(href('References/model/opening-lib.mjs'));
const { sinf } = await import(href('References/model/opening-libm.mjs'));

const out = process.argv[2];
if (!out) throw new Error('usage: node tests/app/browser_flare_expected.mjs <out file>');

const fl = (x) => Math.fround(x);
const W = (x) => floatBits(x) >>> 0;
const hex = (words) => words.map((w) => (w >>> 0).toString(16)).join(' ');
const lines = [];
const emit = (kind, inputs, outputs) => lines.push(`${kind} ${hex(inputs)} | ${hex(outputs)}`);
const flat = (m) => m.flat().map(W);
const U = (x) => x >>> 0;

const TURN = asFloat(0x40c90fdb), PI = asFloat(0x40490fdb), MINUS_PI = asFloat(0xc0490fdb);
function wrap(x) {
  let y = x;
  const outside = 0 < x ? TURN < x : TURN < -x;
  if (outside) y = sub(x, mul(f(toInt(div(x, TURN))), TURN));
  if (PI < y) return sub(y, TURN);
  if (y < MINUS_PI) return add(y, TURN);
  return y;
}

const ease = (n, cur, tgt) => sub(tgt, div(mul(sub(tgt, cur), f(n - 1)), f(n)));
const stepTo = (cur, tgt, s) => (cur < tgt ? (cur + s < tgt ? cur + s : tgt) : (cur - s < tgt ? tgt : cur - s));
const full = (pal) => (pal ? 21 : 26);

const resetPosition = (s) => { s.pos = [-106, add(f(s.aspect ? -12 : 0), -58), 400, 1]; };
function pageChange(s, mode) {
  if (mode === 0) { s.target = [118, 118, 118, 128]; s.f4 = 0; }
  else {
    if (s.mode === 0) { s.d8 = 0; s.pos = combine(s.page, s.pos); }
    s.target = [108, 108, 108, 128]; s.dc = s.focusStep; s.ec = 384; s.f4 = 0;
  }
  s.mode = mode; s.m = 0;
}
const enter = (s, empty) => { pageChange(s, 0); s.empty = empty; if (empty) { pageChange(s, 2); resetPosition(s); } };

function pageInRamp(s) {
  const c = s.pal ? 10 : 13;
  const q = div(f(s.pageIn - c), f(c));
  s.e8 = q < 0 ? mul(s.e8, 0) : mul(s.e8, q);
}

function deviceRow(s) {
  resetPosition(s);
  s.ec = add(f(toInt(mul(sinf(s.angle), 240))), 928);
  if (s.pageIn < full(s.pal)) pageInRamp(s);
  else if (s.m !== 0 && s.e4 >= 94) {
    const n = s.pal ? 25 : 30;
    const q = div(f(n - s.m), f(n));
    s.e8 = q < 0 ? mul(s.e8, 0) : mul(s.e8, q);
    if (s.f4 > 0) {
      const q2 = div(f(n - s.m), f(s.pal ? 50 : 60));
      s.f0 = q2 < 0 ? 0 : mul(q2, s.factor);
    }
  }
  s.cur = [...s.pos];
}

function grid(s, g) {
  let pos;
  if (g.slide === 0) {
    const cleared = !g.flagged || !(-g.cursor < g.count);
    if (cleared) { s.drawing = 0; return; }
    pos = g.item;
  } else {
    const d = g.cursor - g.first, rem = d % g.cols, quo = (d - rem) / g.cols;
    const x = add(add(add(-g.f0, 3), 12), mul(f(rem), 24));
    let y = add(add(add(-g.f4, 2), 12), mul(f(quo), 24));
    if (d < (g.rows - 1) * g.cols && !(g.cursor + g.cols < g.count)) y = add(y, g.slideFloat);
    pos = [x, y, s.pos[2], s.pos[3]];
  }
  s.pos = pos;
  s.cur = combine(s.page, pos);
  s.ec = add(f(toInt(mul(sinf(s.angle), 288))), 1088);
  const a1 = g.appear;
  if (a1 < (s.pal ? 14 : 16)) {
    const q = s.pal ? div(f(a1), 14) : mul(f(a1), 0.0625);
    s.e8 = q < 0 ? mul(s.e8, 0) : mul(s.e8, q);
  } else if (s.pageIn < full(s.pal)) pageInRamp(s);
  else if (s.m !== 0) {
    const q = div(f(s.m - 1), f(s.pal ? 25 : 30));
    s.e8 = q < 0 ? mul(s.e8, 0) : mul(s.e8, q);
  }
}

function tick(s, g) {
  s.drawing = 1;
  s.prev = [...s.cur];
  s.page = g.page;
  if (s.mode === 0 && s.empty) { pageChange(s, 2); if (s.pageIn !== full(s.pal)) resetPosition(s); }
  const wrapAt = s.pal ? 25 : 30;
  if (s.m !== 0) s.m = s.m === wrapAt ? 0 : s.m + 1;
  s.e4 = s.e4 + 1 < 95 ? s.e4 + 1 : 94;
  s.d8 = ease(24, s.d8, s.dc);
  s.e8 = ease(44, s.e8, s.ec);
  s.f0 = ease(44, s.f0, s.f4);
  s.colour = s.colour.map((c, k) => stepTo(c, s.target[k], 2));
  if (s.mode === 2) deviceRow(s);
  else grid(s, g);
}

const ident = unit().map((r) => r.map(fl));
const pageA = [[0.9, 0.1, 0, 0], [-0.1, 0.9, 0.25, 0], [0, -0.25, 1, 0], [5, 6, 7, 1]].map((r) => r.map(fl));
const pageB = rotMatrix(unit(), [fl(0.3), 0, 0]).map((r, i) => (i === 3 ? [0, fl(-8.5), fl(200), 1] : r)).map((r) => r.map(fl));

let seed = 12345;
const rand = (n) => { seed = (Math.imul(seed, 1103515245) + 12345) >>> 0; return (seed >>> 8) % n; };
const pick = (a) => a[rand(a.length)];

const tickInputs = (s, g) => [
  s.mode, s.pal, s.pageIn, s.m, s.e4, s.empty, s.aspect,
  W(s.d8), W(s.dc), W(s.e8), W(s.ec), W(s.f0), W(s.f4), W(s.angle), W(s.factor), W(s.focusStep),
  ...s.colour, ...s.target, ...s.pos.map(W), ...s.cur.map(W), ...flat(g.page),
  g.flagged, g.count, g.cursor, g.first, g.cols, g.rows, W(g.f0), W(g.f4), ...g.item.map(W), g.slide, W(g.slideFloat), g.appear,
];
const tickOutputs = (s) => [s.mode, s.m, s.e4, W(s.d8), W(s.dc), W(s.e8), W(s.ec), W(s.f0), W(s.f4), ...s.colour, ...s.target, ...s.pos.map(W), ...s.cur.map(W), ...s.prev.map(W), s.drawing];

const angles = [0, 0.5, 1.75, -2.5, 3.1, 6.2, 40.25].map(fl);
for (let n = 0; n < 260; n++) {
  const pal = pick([0, 1]);
  const mode = n < 40 ? 2 : pick([0, 0, 0, 2]);
  const slide = pick([0, 0, 0, 5, -7, 16, -16]);
  const cols = pick([1, 2, 3, 4, 5]), rows = pick([1, 2, 3, 4]);
  const count = pick([0, 1, 4, 9, 20, 25]);
  const cursor = rand(Math.max(count, 1));
  const first = pick([0, 0, cols, 2 * cols]);
  const s = {
    mode, pal, pageIn: pick([0, 3, 12, 13, 20, 21, 25, 26, 26]), m: pick([0, 0, 1, 5, pal ? 25 : 30, pal ? 24 : 29]),
    e4: pick([0, 10, 93, 94, 94]), empty: pick([0, 0, 0, 1]), aspect: pick([0, 0, 1]),
    d8: fl(rand(500) / 100), dc: fl(rand(500) / 100), e8: fl(rand(1200)), ec: fl(rand(1200)), f0: fl(rand(60)), f4: pick([0, 0, 41.6].map(fl)),
    angle: pick(angles), factor: fl(0.5 + rand(100) / 40), focusStep: fl(rand(900) / 1000),
    colour: [rand(140), rand(140), rand(140), rand(140)], target: [pick([108, 118]), pick([108, 118, 30]), 118, 128],
    pos: [fl(rand(300) - 150), fl(rand(200) - 100), fl(rand(500)), 1], cur: [fl(rand(300) - 150), fl(rand(200) - 100), fl(rand(500)), 1],
    page: pick([ident, pageA, pageB]), drawing: 1, prev: [0, 0, 0, 0],
  };
  const g = {
    flagged: pick([1, 1, 1, 0]), count, cursor, first, cols, rows, f0: fl(rand(80) / 2 + 3), f4: fl(rand(60) / 2 + 2),
    item: [fl(rand(160) - 80), fl(rand(100) - 50), 0, 1], slide, slideFloat: fl((rand(1000) - 500) / 20), appear: pick([0, 1, 5, 13, 14, 15, 16, 20]),
    page: s.page,
  };
  s.pos = s.pos.map(fl);
  const inputs = tickInputs(s, g);
  tick(s, g);
  emit('tick', inputs, tickOutputs(s));
}

const row = (kind, inputs, outputs) => emit(kind, inputs, outputs);
for (const pal of [0, 1]) {
  for (const slide of [-16, -8, 0, 1, 7, 16]) {
    const cells = mul(f(slide), 24);
    row('slide', [slide, pal], [W(pal ? div(cells, 14) : mul(cells, 0.0625))]);
  }
}
for (const [angle, step] of [[0, 0.025], [3.1, 0.2], [-3.1, -0.2], [6.2, 0.1], [100, 0.05], [3.14, 0.01]].map((p) => p.map(fl))) row('angle', [W(angle), W(step)], [W(wrap(add(angle, step)))]);
for (const [angle, y, depth] of [[0.5, -8.5, 200], [1.25, 3, 160.5], [0, 0, 0]].map((p) => p.map(fl))) row('page', [W(angle), W(y), W(depth)], flat(transMatrix(rotMatrix(unit(), [angle, 0, 0]), [0, y, depth])));
for (const [step, size, aspect] of [[0.44, 41.6, 0], [0.125, 7, 1]].map((p) => p.map((x, i) => (i < 2 ? fl(x) : x)))) {
  row('open', [W(step), W(size), aspect], [2, 0x30, 0x62, 0x80, 0x3c, W(step), W(576), W(size), ...[-106, add(f(aspect ? -12 : 0), -58), 400, 1].map(W)]);
}
for (const [from, to] of [[0, 2], [2, 2], [0, 0], [2, 0]]) {
  const s = { mode: from, d8: fl(3.5), dc: fl(1), ec: fl(1200), f4: fl(41.6), m: 4, pos: [fl(-12), fl(-12), 0, 1], page: pageA, focusStep: fl(0.75), target: [1, 2, 3, 4] };
  const inputs = [from, to, W(s.d8), W(s.dc), W(s.ec), W(s.f4), s.m, ...s.pos.map(W), ...flat(s.page), W(s.focusStep)];
  pageChange(s, to);
  row('change', inputs, [s.mode, s.m, W(s.d8), W(s.dc), W(s.ec), W(s.f4), ...s.target, ...s.pos.map(W)]);
}
for (const [from, empty, aspect] of [[2, 0, 0], [2, 1, 0], [0, 1, 1], [0, 0, 1]]) {
  const s = { mode: from, aspect, d8: fl(3.5), dc: fl(1), ec: fl(1200), f4: fl(41.6), m: 4, pos: [fl(-12), fl(-12), 0, 1], page: pageB, focusStep: fl(0.75), target: [1, 2, 3, 4] };
  const inputs = [from, empty, aspect, W(s.d8), W(s.dc), W(s.ec), W(s.f4), s.m, ...s.pos.map(W), ...flat(s.page), W(s.focusStep)];
  enter(s, empty);
  row('enter', inputs, [s.mode, s.empty, s.m, W(s.d8), W(s.dc), W(s.ec), W(s.f4), ...s.target, ...s.pos.map(W)]);
}

const vpA = [[1.9, 0, 0, 0], [0, -3.2, 0, 0], [0, 0, 0.0004, 1], [0, 0, -2, 0]].map((r) => r.map(fl));
const vpB = [[1.9, 0.1, 0, 0], [0.2, -3.2, 0, 0], [0, 0, 0.0004, 1], [30, -20, -2, 0]].map((r) => r.map(fl));
const flatVp = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 1], [0, 0, 0, 0]].map((r) => r.map(fl));
const drawCases = [
  { cur: [20, 10, 150, 1], vp: vpA, f0: 41.6, e8: 80, limit: 16777215 },
  { cur: [-40, 12.5, 90, 1], vp: vpA, f0: 0, e8: 33.25, limit: 16777215 },
  { cur: [5, 5, 100, 1], vp: vpB, f0: 12, e8: 0, limit: 16777215 },
  { cur: [5, 5, 100, 1], vp: vpB, f0: 0, e8: 0, limit: 16777215 },
  { cur: [1200, 0, 100, 1], vp: vpA, f0: 40, e8: 40, limit: 16777215 },
  { cur: [0, 0, -100, 1], vp: vpA, f0: 40, e8: 40, limit: 16777215 },
  { cur: [0, 0, 100, 1], vp: vpA, f0: 40, e8: 40, limit: 1 },
  { cur: [100, 50, 3, 1], vp: flatVp, f0: 300, e8: 20.75, limit: 16777215 },
  { cur: [4000, 4000, 3, 1], vp: flatVp, f0: 300, e8: 20.75, limit: 16777215 },
  { cur: [4095.9, 10, 3, 1], vp: flatVp, f0: 10, e8: 10, limit: 16777215 },
  { cur: [8, 10, 3, 0], vp: flatVp, f0: 10, e8: 10, limit: 16777215 },
];
for (const colour of [[0x30, 0x62, 0x80, 0x3c], [118, 118, 118, 128]]) {
  for (const drawing of [1, 0]) {
    for (const c of drawCases) {
      const cur = c.cur.map(fl), f0 = fl(c.f0), e8 = fl(c.e8), limit = fl(c.limit);
      const inputs = [drawing, ...cur.map(W), ...flat(c.vp), W(limit), ...colour, W(f0), W(e8)];
      const words = [];
      let n = 0;
      if (drawing) {
        const v = combine(c.vp, cur);
        const r = div(1, v[3]);
        const s = [mul(v[0], r), mul(v[1], r), mul(v[2], r)];
        const culled = s[2] <= 0 || limit <= s[2] || s[0] <= 0 || 4096 <= s[0] || s[1] <= 0 || 4096 <= s[1];
        if (!culled) {
          const X = f(toInt(mul(s[0], 16))), Y = f(toInt(mul(s[1], 16)));
          const rgbaq = (colour[0] | (colour[1] << 8) | (colour[2] << 16) | (colour[3] << 24)) >>> 0;
          for (const [sheet, size] of [[0, f0], [1, e8]]) {
            if (!(0 < size)) continue;
            const x0 = Math.trunc(sub(X, size)), x1 = Math.trunc(add(X, size));
            const y0 = Math.trunc(sub(Y, mul(size, 0.5))), y1 = Math.trunc(add(Y, mul(size, 0.5)));
            words.push(sheet, U(x0), U(y0), U(x1), U(y1), rgbaq);
            n++;
          }
        }
      }
      emit('draw', inputs, [n, ...words]);
    }
  }
}

fs.writeFileSync(out, lines.join('\n') + '\n');
console.log(`${lines.length} cases`);
