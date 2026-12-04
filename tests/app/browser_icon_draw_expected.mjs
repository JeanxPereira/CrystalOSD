// node tests/app/browser_icon_draw_expected.mjs <out file>
// The oracle of BrowserIconDrawTest: synthetic inputs through the verifier's model (References/scripts/verify_browser_icon_draw.mjs:
// opening-lib, ee-float, opening-libm), each line `kind inputs | outputs` in hex words. No Sony data.
import * as fs from 'node:fs';
import * as path from 'node:path';
import { pathToFileURL, fileURLToPath } from 'node:url';

process.env.CLOCK_BUILD = 'hdd';
const root = fileURLToPath(new URL('../../', import.meta.url));
const href = (p) => pathToFileURL(path.join(root, p)).href;
const { add, sub, mul, div, sqrt, f, toInt, floatBits, asFloat } = await import(href('References/lib/ee-float.mjs'));
const { mulMatrix, rotMatrix, transMatrix, unit, cameraMatrix, viewScreenMatrix } = await import(href('References/model/opening-lib.mjs'));
const { sinf, cosf } = await import(href('References/model/opening-libm.mjs'));

const out = process.argv[2];
if (!out) throw new Error('usage: node tests/app/browser_icon_draw_expected.mjs <out file>');

const W = (x) => (floatBits(x) >>> 0);
const I = (x) => x >>> 0;
const hex = (words) => words.map((w) => (w >>> 0).toString(16)).join(' ');
const lines = [];
const emit = (kind, inputs, outputs) => lines.push(`${kind} ${hex(inputs)} | ${hex(outputs)}`);
const flat = (m) => m.flat().map(W);
const i32 = (x) => x | 0;

const K = { turn: asFloat(0x40c90fdb), pi: asFloat(0x40490fdb), minusPi: asFloat(0xc0490fdb) };
const DROP = asFloat(0x40cccccd), GROW = asFloat(0x3f8ccccd), EIGHTH = asFloat(0x3ec90fdb);
const YNTSC = asFloat(0x3ef0a3d7), YPAL = asFloat(0x3f0a5e35), DEPTH = asFloat(0x4b7fffff);
const fl = (x) => Math.fround(x);

function wrap(x) {
  let y = x;
  const outside = 0 < x ? K.turn < x : K.turn < -x;
  if (outside) y = sub(x, mul(f(toInt(div(x, K.turn))), K.turn));
  if (K.pi < y) return sub(y, K.turn);
  if (y < K.minusPi) return add(y, K.turn);
  return y;
}

const vpOf = (pos, ang, dist, pal) => {
  const [a, b, c] = ang;
  const zd = [mul(cosf(a), sinf(b)), sinf(a), mul(cosf(a), cosf(b)), 0];
  const yd = [sinf(c), cosf(c), 0, 0];
  const camera = cameraMatrix([...pos, 1], zd, yd);
  const screen = viewScreenMatrix(dist, 1, pal ? YPAL : YNTSC, 2048, 2048, 1, DEPTH, 1, 65536);
  return mulMatrix(screen, camera);
};
const VPS = [
  [[0, 0, 0], [0, 0, 0], 1024, 0],
  [[0, 0, 0], [0, 0, 0], 1024, 1],
  [[1.5, -2.25, 3], [0.1, 0.2, 0.3], 1024, 0],
  [[10, 20, -30], [-0.7, 1.9, -2.4], 900, 1],
];
for (const [pos0, ang0, dist0, pal] of VPS) { const pos = pos0.map(fl), ang = ang0.map(fl), dist = fl(dist0); emit('vp', [...pos.map(W), ...ang.map(W), W(dist), pal], flat(vpOf(pos, ang, dist, pal))); }

const page = (z) => [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [3, -4, z, 1]].map((r) => r.map(fl));
const pageMatrix = [[0.9, 0.1, 0, 0], [-0.1, 0.9, 0, 0], [0, 0, 1, 0], [5, 6, 7, 1]].map((r) => r.map(fl));
const ITEMS = [
  { ang: [Math.PI / 2, 0, 0], pos: [10, 20, 30], scale: 1, flags: 0x4, stamp: 100, mode: 3, index: 4, rootZ: 200, g: [0, 5, 0, 0, 0], page: page(0) },
  { ang: [Math.PI / 2, -0.06, 0], pos: [-10, 5, 12], scale: 1.5, flags: 0x406, stamp: 100, mode: 13, index: 4, rootZ: 200, g: [20, 3, 0, 0, 0], page: pageMatrix },
  { ang: [0.5, 1.25, -0.75], pos: [1, 2, 3], scale: 2, flags: 0, stamp: 50, mode: 0, index: 7, rootZ: 40.5, g: [0, 5, 0, 0, 0], page: pageMatrix },
  { ang: [0.5, 7.5, 0.25], pos: [1, 2, 3], scale: 0.5, flags: 0, stamp: 50, mode: 0, index: 7, rootZ: 40, g: [64, 3, 0, 0, 0], page: pageMatrix },
  { ang: [-8, 9, 13], pos: [0, 0, 0], scale: 1, flags: 0x4000, stamp: 10, mode: 1, index: 9, rootZ: 160, g: [0, 5, 0, 0, 0], page: pageMatrix },
  { ang: [3.5, -3.5, 0], pos: [4, 4, 4], scale: 1.25, flags: 0, stamp: 30, mode: 12, index: 0, rootZ: 160, g: [0, 5, 20, 20, 0], page: pageMatrix },
  { ang: [6.5, -6.5, 2], pos: [4, 4, 4], scale: 1.25, flags: 0, stamp: 31, mode: 12, index: 2, rootZ: 160, g: [0, 5, 20, 10, 0], page: pageMatrix },
  { ang: [0.1, 0.2, 0.3], pos: [4, 4, 4], scale: 1.25, flags: 0, stamp: 31, mode: 1, index: 2, rootZ: 160, g: [0, 5, 20, 10, 3], page: pageMatrix },
];
for (const it0 of ITEMS) {
  const it = { ...it0, ang: it0.ang.map(fl), pos: it0.pos.map(fl), scale: fl(it0.scale), rootZ: fl(it0.rootZ) };
  const [offset, state, base, span, pageState] = it.g;
  const R = [wrap(it.ang[0]), wrap(it.ang[1]), wrap(it.ang[2]), 1];
  const P = [...it.pos, 1];
  let size = it.scale, arg = null;
  if (it.mode === 1 || it.mode === 12) {
    P[1] = sub(P[1], DROP);
    arg = it.flags & 0x4000 || i32(it.stamp - base) < span || pageState === 3 ? i32(it.index - 1) : 23;
    R[1] = wrap(add(it.ang[1], 0));
    size = mul(size, GROW);
  } else if (it.mode === 0) R[1] = wrap(add(R[1], EIGHTH));
  const S = state !== 5 ? mul(f(128 - offset), 0.0078125) : 1;
  const scale = mul(size, S);
  const L = transMatrix(rotMatrix(unit(), R), P).map((row, r) => (r < 3 ? row.map((x) => mul(x, scale)) : row));
  const Wm = mulMatrix(it.page, L);
  emit('item', [...it.ang.map(W), ...it.pos.map(W), W(it.scale), I(it.flags), I(it.stamp), I(it.mode), I(it.index), ...flat(it.page), W(it.rootZ), ...it.g.map(I)],
    [...R.map(W), ...P.map(W), W(scale), W(size), arg === null ? 0 : 1, I(arg ?? 0), 40 < it.rootZ ? 1 : 0, ...flat(Wm)]);
}

const dirs0 = [[[0.3, -0.5, 0.8, 0], [-1, 0.25, 0.5, 0], [0.1, 0.9, -0.4, 0]], [[0.57, -0.57, 0.57, 0], [-0.2, 0.7, 0.1, 0], [0, -1, 0.3, 0]]];
const cols0 = [[[0.48, 0.48, 0.43, 1], [0.26, 0.33, 0.5, 1], [0.14, 0.14, 0.38, 1]], [[0.3, 0.2, 0.1, 1], [0.6, 0.5, 0.4, 1], [0.9, 0.8, 0.7, 1]]];
const amb0 = [[0.24, 0.24, 0.25, 1], [0.1, 0.2, 0.3, 0.75]];
const dirs = dirs0.map((a) => a.map((r) => r.map(fl))), cols = cols0.map((a) => a.map((r) => r.map(fl))), amb = amb0.map((r) => r.map(fl));
const normal = (ls) => {
  const rows = ls.map((l) => {
    const v = l.map((x) => mul(x, -1));
    const q = div(1, sqrt(add(add(mul(v[0], v[0]), mul(v[1], v[1])), mul(v[2], v[2]))));
    return [mul(v[0], q), mul(v[1], q), mul(v[2], q), 0];
  });
  rows.push([0, 0, 0, 1]);
  return [0, 1, 2, 3].map((r) => [0, 1, 2, 3].map((c) => rows[c][r]));
};
const cycle = (n) => { const r = n % 36; return r < 15 ? 128 - Math.trunc((r * 128) / 15) : r < 21 ? 0 : Math.trunc(((r - 21) * 128) / 15); };
const tableWords = [...dirs.flat(2).map(W), ...cols.flat(2).map(W), ...amb.flat().map(W)];
for (const a0 of [0, 10, 3]) {
  const k = Number(a0 === 10);
  const a = amb[k];
  emit('row', [I(a0), ...tableWords], [...flat([...cols[k].map((r) => r.map(fl)), [sub(a[0], 0), sub(a[1], 0), sub(a[2], 0), fl(a[3])]]), ...flat(normal(dirs[k].map((r) => r.map(fl))))]);
}
for (const arg of [0, 5, 23, 63, 98, 99, 100, 105, -1, 40, 17]) {
  const slot = (arg >>> 0) < 0x64 ? arg : 0;
  const ambient = [46, 58, 70].map((n) => mul(f(cycle(slot + n)), 0.0078125));
  emit('lights', [I(arg), ...tableWords], [...flat([...cols[1].map((r) => r.map(fl)), [...ambient, 1]]), ...flat(normal(dirs[1].map((r) => r.map(fl))))]);
}

const POSITIONS = [[-100, 200, 300, 400, -500, 50, 1024, -2048, 17], [3000, 0, -3000, -4000, 100, 4000, 5, 6, 7]];
for (const positions of POSITIONS) {
  const min = [10, 0, 10, 1], max = [-10, -20, -10, 1];
  for (let i = 0; i < positions.length; i += 3) {
    const p = [0, 1, 2].map((k) => mul(fl(positions[i + k]), 0.0009765625)).concat([1]);
    for (let k = 0; k < 4; k++) { min[k] = Math.min(min[k], p[k]); max[k] = Math.max(max[k], p[k]); }
  }
  emit('box', [positions.length, ...positions.map(I)], [...min.map(W), ...max.map(W)]);
}

const corners = (box, Wm, VP) => {
  const [lo, hi] = [box.slice(0, 4), box.slice(4)];
  const cs = [[hi[0], hi[1], hi[2]], [lo[0], hi[1], hi[2]], [lo[0], lo[1], hi[2]], [hi[0], lo[1], hi[2]], [hi[0], hi[1], lo[2]], [lo[0], hi[1], lo[2]], [lo[0], lo[1], lo[2]], [hi[0], lo[1], lo[2]]].map((c) => [...c, 1]);
  const M = mulMatrix(VP, Wm);
  const screen = cs.map((c) => {
    const row = [0, 1, 2, 3].map((i) => add(add(add(mul(M[0][i], c[0]), mul(M[1][i], c[1])), mul(M[2][i], c[2])), mul(M[3][i], c[3])));
    const q = div(1, row[3]);
    return [mul(row[0], q), mul(row[1], q), mul(row[2], q), row[3]].map((x) => toInt(mul(x, 16)));
  });
  return { screen, culled: screen.some((c) => c[0] >>> 0 > 0xffff || c[1] >>> 0 > 0xffff || c[2] >>> 0 > 0xfffffff) };
};
const VP0 = vpOf([0, 0, 0], [0, 0, 0], 1024, 0);
const place = (x, y, z, s) => [[s, 0, 0, 0], [0, s, 0, 0], [0, 0, s, 0], [x, y, z, 1]].map((r) => r.map(fl));
const BOXES = [[-0.5, -1, -0.5, 1, 0.5, 0.5, 0.5, 1]];
const PLACES = [[0, 0, 100, 1], [0, 0, 100, 0.01], [400, 300, 100, 1], [-4000, 0, 50, 1], [0, 0, 0.001, 1], [0, 0, 2000, 1], [30, -20, 120, 20], [0, 0, -50, 1]];
for (const box of BOXES) for (const [x, y, z, s] of PLACES) {
  const Wm = place(x, y, z, s);
  const c = corners(box.map(fl), Wm, VP0);
  emit('cull', [...box.map(W), ...flat(Wm), ...flat(VP0)], [c.culled ? 1 : 0, ...c.screen.flat().map(I)]);
}

function keyValue(keys, t) {
  if (keys.length === 0) return 0;
  const time = (i) => keys[i][0], value = (i) => keys[i][1];
  if (t < time(0)) return value(0);
  const last = keys.length - 1;
  let a = 0;
  if (last > 0 && !(t <= time(1))) for (a = 1; a < last; a += 1) if (time(a) <= t && t <= time(a + 1)) break;
  if (a === last) return value(last);
  const s = div(sub(t, time(a)), sub(time(a + 1), time(a)));
  return add(mul(s, value(a + 1)), mul(sub(1, s), value(a)));
}
const toFloat = (n) => { const v = n >>> 0; return v < 0x80000000 ? f(v) : add(f((v >>> 1) | (v & 1)), f((v >>> 1) | (v & 1))); };
const TRACKS = [
  { count: 4, head: 0.75, length: 360, speed: 1.5, offset: 10, shapes: [[0, [[0, 0], [100, 1], [200, 0.25], [360, 2]]], [2, [[50, 3]]]] },
  { count: 8, head: -0.5, length: 97, speed: 0.25, offset: -400, shapes: [[1, [[0, 1], [10, 0], [20, 5], [90, 4]]], [7, []], [3, [[30, 1], [40, 2]]]] },
];
for (const tr of TRACKS) for (const [counter, stamp] of [[0, 0], [7, 100], [100, 3], [-5, 11], [2147483647, 5], [-2147483648, 0], [12345, -77]]) {
  const time = counter | 0;
  const half = f(((time >>> 0) >>> 1) | (time & 1));
  const product = mul(time >= 0 ? f(time) : add(half, half), f(tr.speed));
  const sum = i32(i32(toInt(product) + tr.offset) + i32(stamp));
  const phase = toFloat((sum >>> 0) % tr.length);
  const w = new Array(56).fill(0);
  w[16] = tr.head;
  for (const [index, keys] of tr.shapes) w[index] = keyValue(keys.map(([a, b]) => [f(a), f(b)]), phase);
  const inputs = [tr.count, W(tr.head), tr.length, W(tr.speed), I(tr.offset), tr.shapes.length];
  for (const [index, keys] of tr.shapes) inputs.push(index, keys.length, ...keys.flatMap(([a, b]) => [W(a), W(b)]));
  inputs.push(I(counter), I(stamp));
  emit('weights', inputs, w.map(W));
}

// The header icon (References/scripts/verify_browser_icon_header.mjs, HDD OSD 0x00259540, 0x00259710, 0x00258F38).
const POSE = asFloat(0x3f490fdb), HX = asFloat(0xc3878000), HPAL = asFloat(0x3f933333);
const headerUpdate = (flags, counter, pageIn, step, pal, angle0, scale0, depth0) => {
  if (!(flags & 4)) return { counter, scale: scale0, angle: angle0, depth: depth0 };
  const cap = pal ? 14 : 16;
  let c = counter;
  if (!(flags & 8)) c = c + 1 < cap ? c + 1 : cap;
  let sc = 1;
  if (pageIn < (pal ? 21 : 26) && step < 0) {
    const k = pal ? 10 : 13;
    const q = div(f(pageIn - k), f(k));
    sc = q < 0 ? mul(sc, 0) : mul(sc, q);
  }
  if (c !== cap) sc = pal ? mul(sc, div(f(c), f(14))) : mul(sc, mul(f(c), asFloat(0x3d800000)));
  return { counter: c, scale: sc, angle: POSE, depth: asFloat(0x43c80000) };
};
const HUPDATES = [
  [4, 0, 26, 1, 0], [4, 5, 26, 1, 0], [4, 15, 26, 1, 0], [4, 16, 26, 1, 0], [4, 99, 26, 1, 0], [6, 0, 0, 1, 0], [6, 7, 25, 0, 0], [6, 3, 25, -1, 0], [6, 3, 13, -1, 0], [6, 3, 12, -1, 0],
  [6, 16, 20, -1, 0], [6, 16, 26, -1, 0], [0xc, 6, 26, 1, 0], [0xc, 16, 3, -1, 0], [0, 6, 26, 1, 0], [2, 9, 26, 1, 0],
  [4, 0, 21, 1, 1], [4, 5, 21, 1, 1], [4, 13, 21, 1, 1], [4, 14, 21, 1, 1], [6, 0, 0, 1, 1], [6, 4, 20, -1, 1], [6, 4, 10, -1, 1], [6, 4, 9, -1, 1], [6, 14, 15, -1, 1], [6, 14, 21, -1, 1], [0xc, 6, 21, 1, 1],
];
for (const [flags, counter, pageIn, step, pal] of HUPDATES) {
  const [angle0, scale0, depth0] = [fl(1.25), fl(0.375), fl(7)];
  const r = headerUpdate(flags, counter, pageIn, step, pal, angle0, scale0, depth0);
  emit('hupdate', [flags, counter, pageIn, step, pal, W(angle0), W(scale0), W(depth0)], [r.counter, W(r.scale), W(r.angle), W(r.depth)]);
}

const unitPage = unit().map((r) => r.map(fl));
for (const it0 of ITEMS) {
  const it = { ...it0, ang: it0.ang.map(fl), pos: it0.pos.map(fl), scale: fl(it0.scale), rootZ: fl(it0.rootZ) };
  const [offset, state, base, span, pageState] = it.g;
  const R = [wrap(it.ang[0]), wrap(it.ang[1]), wrap(it.ang[2]), 1];
  const P = [...it.pos, 1];
  let size = it.scale, arg = null;
  if (it.mode === 1 || it.mode === 12) {
    P[1] = sub(P[1], DROP);
    arg = it.flags & 0x4000 || i32(it.stamp - base) < span || pageState === 3 ? i32(it.index - 1) : 23;
    R[1] = wrap(add(it.ang[1], 0));
    size = mul(size, GROW);
  }
  const S = state !== 5 ? mul(f(128 - offset), 0.0078125) : 1;
  const scale = mul(size, S);
  const rotated = rotMatrix(transMatrix(unit(), [0, asFloat(0x41200000), 0]), R);
  const L = transMatrix(rotated.map((row, r) => (r < 3 ? row.map((x) => mul(x, scale)) : row)), P);
  const Wm = mulMatrix(unit(), L);
  emit('hworld', [...it.ang.map(W), ...it.pos.map(W), W(it.scale), I(it.flags), I(it.stamp), I(it.mode), I(it.index), ...flat(unitPage), W(it.rootZ), ...it.g.map(I)],
    [...R.map(W), ...P.map(W), W(scale), W(size), arg === null ? 0 : 1, I(arg ?? 0), 40 < it.rootZ ? 1 : 0, ...flat(Wm)]);
}
{
  const it = { ang: [POSE, 0, 0], pos: [0, 0, 400], scale: fl(0.375), flags: 6, stamp: 0, mode: 3, index: 2, rootZ: 240, g: [0, 5, 0, 0, 0] };
  const R = [it.ang[0], 0, 0, 1], P = [0, 0, 400, 1];
  const rotated = rotMatrix(transMatrix(unit(), [0, asFloat(0x41200000), 0]), R);
  const L = transMatrix(rotated.map((row, r) => (r < 3 ? row.map((x) => mul(x, it.scale)) : row)), P);
  emit('hworld', [...it.ang.map(W), ...it.pos.map(W), W(it.scale), I(it.flags), I(it.stamp), I(it.mode), I(it.index), ...flat(unitPage), W(240), ...it.g.map(I)],
    [...R.map(W), ...P.map(W), W(it.scale), W(it.scale), 0, 0, 1, ...flat(mulMatrix(unit(), L))]);
}

const HY = [-84, -70, -81, -81, -80, -84, -84, -70, -70, -70, -70, -70, -70, -77, -79, -70, -70];
for (const pal of [0, 1]) for (const aspect of [0, 1]) for (let mode = -1; mode <= 17; mode++) {
  const VP = vpOf([0, 0, 0], [0, 0, 0], 1024, pal);
  const Y = mode >>> 0 < 15 ? HY[mode] : -70;
  const shifted = add(f(Y), aspect === 1 ? asFloat(0xc1600000) : 0);
  const Yp = pal ? mul(shifted, HPAL) : shifted;
  emit('hview', [I(mode), aspect, pal, ...flat(VP)], [W(f(Y)), ...flat(mulMatrix(transMatrix(unit(), [HX, Yp, asFloat(0x43c80000), 1]), VP))]);
}

for (const [device, count, view, other, pal] of [[10, 30, 2, 1, 0], [10, 30, 2, 2, 0], [10, 29, 2, 1, 0], [10, 25, 2, 0, 0], [10, 25, 2, 0, 1], [10, 30, 2, 0, 1], [3, 30, 2, 1, 0], [10, 30, 1, 0, 0], [10, 30, 3, 0, 0]]) {
  const skip = device === 10 && count === (pal ? 25 : 30) && view === 2 && other !== view;
  emit('hgate', [device, count, view, other, pal], [skip ? 1 : 0]);
}

fs.writeFileSync(out, lines.join('\n') + '\n');
console.log(`${lines.length} lines`);
