// node tests/app/browser_icon_vu1_expected.mjs <out file>
// The oracle of BrowserIconVu1Test: synthetic draws through the model that runs the microprogram instruction by instruction
// (References/model/browser_icon_vu1.mjs, loaded with the five programs of hddosd.elf from the data home). One machine runs every
// draw in order, so the registers and the VU memory carry from chunk to chunk and from draw to draw. Each line is
// `draw S vu words` (quadwords 0..27) or `chunk in words | kicked packet words`, in hex. No Sony data is written.
import * as fs from 'node:fs';
import { Machine } from './browser_icon_vu1_lib.mjs';
import { floatBits } from '../../References/lib/ee-float.mjs';
import { vertexPacket } from '../../References/model/browser_icons.mjs';

const out = process.argv[2];
if (!out) throw new Error('usage: node tests/app/browser_icon_vu1_expected.mjs <out file>');

let seed = 0x2468ace;
const rnd = () => { seed ^= seed << 13; seed >>>= 0; seed ^= seed >>> 17; seed ^= seed << 5; seed >>>= 0; return seed / 4294967296; };
const range = (low, high) => low + (high - low) * rnd();
const bits = (x) => floatBits(Math.fround(x));
const quad = (a, b, c, d) => [bits(a), bits(b), bits(c), bits(d)];
const hex = (words) => Array.from(words, (w) => (w >>> 0).toString(16)).join(' ');
const lines = [];
const machine = new Machine();
const stats = { chunks: 0, vertices: 0, adc: 0 };

const chunkSize = (S) => 3 * Math.floor(Math.floor(0x1f0 / (S + 6)) / 3);

function vuMemory(kind) {
  const rows = [];
  const big = kind === 'stress';
  for (let i = 0; i < 4; i++) rows.push(quad(range(-2, 2) * (big ? 1e30 : 1), range(-2, 2), range(-2, 2), i === 3 ? 1 : range(0, 0.2)));
  for (let i = 0; i < 4; i++) rows.push(quad(range(-1, 1), range(-1, 1), range(-1, 1), i === 3 ? 1 : 0));
  for (let i = 0; i < 4; i++) rows.push(quad(range(0, 1), range(0, 1), range(0, 1), 0));
  for (let i = 0; i < 4; i++) rows.push(quad(range(-1, 1), range(-1, 1), range(-1, 1), 0));
  for (let i = 0; i < 4; i++) rows.push([0, 0, 0, 0]);
  for (let i = 0; i < 8; i++) rows.push(quad(range(0, 1), range(0, 1), range(0, 1), range(0, 1)));
  rows[24][0] = bits(kind === 'cullall' ? 1e30 : kind === 'cullnone' ? -1e30 : range(-0.5, 0.5));
  return rows;
}

function vertexQuads(S, kind) {
  const rows = [];
  for (let s = 0; s < S; s++) rows.push(quad(Math.round(range(-12000, 12000)) / 1024, Math.round(range(-12000, 12000)) / 1024, Math.round(range(-12000, 12000)) / 1024, 1));
  rows.push(quad((Math.round(range(-4096, 4096)) || 0) / 4096, Math.round(range(-4096, 4096)) / 4096, Math.round(range(-4096, 4096)) / 4096, 1));
  rows.push(quad(Math.round(range(0, 4096)) / 4096, Math.round(range(0, 4096)) / 4096, 1, 0));
  rows.push(quad(Math.floor(range(0, 256)), Math.floor(range(0, 256)), Math.floor(range(0, 256)), Math.floor(range(0, 256))));
  if (kind === 'stress') {
    rows[0] = quad(range(-1e19, 1e19), range(-1e-20, 1e-20), range(-1e19, 1e19), 1);
    if (rnd() < 0.2) rows[rows.length - 3] = quad(0, 0, 0, 1);
  }
  return rows;
}

function chunk(S, n, first, kind) {
  const header = [0x8000 | n, (0x30418000 | (first ? 0x4000 : 0)) >>> 0, 0x412, 0];
  const rows = [header];
  for (let v = 0; v < n; v++) rows.push(...vertexQuads(S, kind));
  return rows;
}

function draw(S, sizes, kind = 'plain') {
  const vu = vuMemory(kind);
  const chunks = sizes.map((n, i) => chunk(S, n, i === 0, kind));
  const packets = machine.draw(S, vu, chunks);
  lines.push(`draw ${S} ${hex(vu.flat())}`);
  chunks.forEach((rows, i) => {
    const packet = packets[i];
    lines.push(`chunk ${hex(rows.flat())} | ${hex(packet)}`);
    stats.chunks++;
    for (let v = 0; v < sizes[i]; v++) { stats.vertices++; if (packet[4 * (3 + 3 * v) + 3] === 0x8000) stats.adc++; }
  });
}

for (const S of [1, 2, 4, 6, 8]) draw(S, [9, 6, 3]);
for (const S of [8, 6, 4, 2, 1]) draw(S, [chunkSize(S), 12, 3]);
for (const S of [1, 2, 4, 6, 8]) draw(S, [chunkSize(S), chunkSize(S) - 3, 6]);
for (const S of [1, 4, 8]) draw(S, [6, 3], 'cullall');
for (const S of [2, 6]) draw(S, [6, 3], 'cullnone');
for (const S of [1, 2, 4, 6, 8]) draw(S, [9, 3], 'stress');
for (const S of [4, 1, 6]) draw(S, [3, 3, 3, 3], 'plain');

function mesh(S, flags, count) {
  const vertices = [];
  const ints = { positions: [], normals: [], uvs: [], colours: [] };
  for (let v = 0; v < count; v++) {
    const positions = [];
    for (let k = 0; k < S; k++) {
      const p = [0, 1, 2].map(() => (Math.round(range(-20000, 20000)) || 0));
      positions.push(p);
      ints.positions.push(...p);
    }
    const normal = [0, 1, 2].map(() => (Math.round(range(-4096, 4096)) || 0));
    const uv = [0, 1].map(() => (Math.round(range(-300, 4500)) || 0));
    const colour = [0, 1, 2, 3].map(() => Math.floor(range(0, 256)));
    ints.normals.push(...normal); ints.uvs.push(...uv); ints.colours.push(...colour);
    vertices.push({ positions, normal, uv, colour });
  }
  const words = vertexPacket({ shapes: S, count, flags, vertices });
  const group = (g) => Array.from(words.subarray(4 * g, 4 * g + 4));
  const chunks = [];
  let g = 0;
  while (g * 4 < words.length) {
    g++;
    const tag = group(g++);
    g++;
    const n = tag[0] & 0x7fff;
    const per = S + 3;
    const rows = [tag];
    let held = 0;
    for (let v = 0; v < n; v++) {
      if (held + per >= 0x100) { g++; held = 0; }
      held += per;
      for (let k = 0; k < per; k++) rows.push(group(g++));
    }
    g++;
    chunks.push(rows);
  }
  const i16 = (list) => list.map((x) => x & 0xffff);
  const head = [S, flags, count, ints.positions.length, ints.normals.length, ints.uvs.length, ints.colours.length, ...i16(ints.positions), ...i16(ints.normals), ...i16(ints.uvs), ...ints.colours];
  lines.push(`mesh ${hex(head)} | ${hex([chunks.length, ...chunks.flatMap((rows) => [rows.length * 4, ...rows.flat()])])}`);
}
mesh(1, 5, 150);
mesh(8, 0, 70);
mesh(2, 1, 21);
mesh(4, 4, 99);
mesh(6, 5, 9);

fs.writeFileSync(out, lines.join('\n') + '\n');
console.log(`${lines.length} lines, ${stats.chunks} chunks, ${stats.vertices} vertices, ${stats.adc} with ADC`);
