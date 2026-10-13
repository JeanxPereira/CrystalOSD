// node make_saves.mjs <dir>: writes synthetic formatted card images that hold saves (the Browser's save grid captures).
// Everything is synthetic. The Browser reads only icon.sys for the grid (References/readings/browser-saves-scout.md,
// section 7 and 8); the icon files it names exist as small placeholders and are never opened.
// The title is Shift-JIS full-width, the encoding the icon.sys format description gives for the title: the Browser
// takes a title in pairs of bytes and replaces a single ASCII byte by a full-width space (0x2BB800 table, 0x24A0C0).
import * as fs from 'node:fs';
import * as path from 'node:path';
import { newCard, addDirectory, renderCard } from './make_card.mjs';

export const ICON_SYS_SIZE = 964;
export const ICON_NAME = 'icon.ico';

export function sjisTitle(text) {
  const out = [];
  for (const ch of text) {
    const c = ch.charCodeAt(0);
    if (ch === ' ') out.push(0x81, 0x40);
    else if (c >= 0x30 && c <= 0x39) out.push(0x82, 0x4f + c - 0x30);
    else if (c >= 0x41 && c <= 0x5a) out.push(0x82, 0x60 + c - 0x41);
    else if (c >= 0x61 && c <= 0x7a) out.push(0x82, 0x81 + c - 0x61);
    else throw new Error(`no full-width form for ${JSON.stringify(ch)}`);
  }
  return Buffer.from(out);
}

const at = (year, month, day, hour, min, sec) => ({ year, month, day, hour, min, sec });

export function iconSys({ title, titleBytes, lineBreak = 0, magic = 'PS2D', size = ICON_SYS_SIZE, half4 = 0, half14 = 0 }) {
  const b = Buffer.alloc(ICON_SYS_SIZE);
  b.write(magic, 0, 'latin1');
  b.writeUInt16LE(half4, 4);
  b.writeUInt16LE(lineBreak, 6);
  b.writeUInt16LE(0x40, 12);
  b.writeUInt16LE(half14, 14);
  const corners = [[0x80, 0x20, 0x20], [0x20, 0x80, 0x20], [0x20, 0x20, 0x80], [0x60, 0x60, 0x60]];
  corners.forEach((rgb, i) => [...rgb, 0x40].forEach((v, k) => b.writeUInt32LE(v, 16 + 16 * i + 4 * k)));
  const lights = [[0, 0, 1], [0.5, 0.5, 0.5], [-0.5, -0.5, -0.5]];
  lights.forEach((v, i) => [...v, 0].forEach((f, k) => b.writeFloatLE(f, 80 + 16 * i + 4 * k)));
  [[0.5, 0.5, 0.5], [0.25, 0.25, 0.25], [0.125, 0.125, 0.125]].forEach((v, i) => [...v, 0].forEach((f, k) => b.writeFloatLE(f, 128 + 16 * i + 4 * k)));
  [0.5, 0.5, 0.5, 0].forEach((f, k) => b.writeFloatLE(f, 176 + 4 * k));
  const text = titleBytes ?? sjisTitle(title);
  if (text.length > 64) throw new Error('title over 64 bytes');
  text.copy(b, 192);
  for (const off of [260, 324, 388]) b.write(ICON_NAME, off, 'latin1');
  return b.subarray(0, size);
}

export function iconSysWithoutName(offset) {
  const b = Buffer.from(iconSys({ title: 'Name empty' }));
  b[offset] = 0;
  return b;
}

export function iconPlaceholder() {
  const b = Buffer.alloc(20 + 3 * 24 + 20 + 8 + 8);
  b.writeUInt32LE(0x010000, 0);
  b.writeUInt32LE(1, 4);
  b.writeUInt32LE(7, 8);
  b.writeFloatLE(1, 12);
  b.writeUInt32LE(3, 16);
  for (let v = 0; v < 3; v++) {
    const o = 20 + 24 * v;
    b.writeInt16LE(v * 256, o);
    b.writeInt16LE(v === 2 ? 256 : 0, o + 2);
    b.writeInt16LE(0x1000, o + 14);
    b.writeUInt32LE(0x80808080, o + 20);
  }
  const a = 20 + 3 * 24;
  b.writeUInt32LE(1, a);
  b.writeUInt32LE(1, a + 4);
  b.writeFloatLE(1, a + 8);
  b.writeUInt32LE(0, a + 12);
  b.writeUInt32LE(1, a + 16);
  b.writeUInt32LE(1, a + 20);
  b.writeUInt32LE(1, a + 24);
  b.writeFloatLE(1, a + 28);
  b.writeFloatLE(1, a + 32);
  return b;
}

// An icon file with all the bytes the header check (0x23E488) asks for: `shapes` animation shapes, `vertices` vertices
// (8 * shapes + 16 bytes each), then one animation frame per entry of `frames` holding that many keys.
export function iconBuilt({ shapes = 1, vertices = 3, frames = [1] }) {
  const head = Buffer.alloc(20);
  head.writeUInt32LE(0x010000, 0);
  head.writeUInt32LE(shapes, 4);
  head.writeUInt32LE(7, 8);
  head.writeFloatLE(1, 12);
  head.writeUInt32LE(vertices, 16);
  const vertex = Buffer.alloc(8 * shapes + 16);
  vertex.writeInt16LE(0x1000, 8 * shapes + 6);
  vertex.writeUInt32LE(0x80808080, 8 * shapes + 12);
  const animation = Buffer.alloc(20);
  animation.writeUInt32LE(1, 0);
  animation.writeUInt32LE(1, 4);
  animation.writeFloatLE(1, 8);
  animation.writeUInt32LE(frames.length, 16);
  const frame = (keys) => { const f = Buffer.alloc(8 + 8 * keys); f.writeUInt32LE(1, 0); f.writeUInt32LE(keys, 4); for (let k = 0; k < keys; k++) { f.writeFloatLE(1, 8 + 8 * k); f.writeFloatLE(1, 12 + 8 * k); } return f; };
  return Buffer.concat([head, ...Array.from({ length: vertices }, () => vertex), animation, ...frames.map(frame)]);
}

// Two animation frames (two keys, then one key): the header check sums 8 + 8 * keys per frame.
function twoFrames(base, cut) {
  const animation = 20 + 3 * 24;
  const head = Buffer.from(base.subarray(0, animation + 20));
  head.writeUInt32LE(2, animation + 16);
  const frame = (keys) => { const f = Buffer.alloc(8 + 8 * keys); f.writeUInt32LE(1, 0); f.writeUInt32LE(keys, 4); for (let k = 0; k < keys; k++) { f.writeFloatLE(1, 8 + 8 * k); f.writeFloatLE(1, 12 + 8 * k); } return f; };
  const all = Buffer.concat([head, frame(2), frame(1)]);
  return all.subarray(0, all.length - cut);
}

// An icon file the Browser rejects at one test of its header check (0x23E488), the rest of the file as the placeholder.
export function iconVariant(name) {
  const b = Buffer.from(iconPlaceholder());
  const animation = 20 + 3 * 24;
  switch (name) {
    case 'valid': return b;
    case 'short19': return b.subarray(0, 19);
    case 'magic0': b[0] = 1; return b;
    case 'magic1': b[1] = 1; return b;
    case 'magic2': b[2] = 2; return b;
    case 'magic3': b[3] = 1; return b;
    case 'shapes9': b.writeUInt32LE(9, 4); return b;
    case 'vertices1801': b.writeUInt32LE(0x709, 0x10); return b;
    case 'frames9': b.writeUInt32LE(9, animation + 16); return b;
    case 'keys11': b.writeUInt32LE(11, animation + 24); return b;
    case 'cut8': return b.subarray(0, b.length - 8);
    case 'twoframes': return twoFrames(b, 0);
    case 'twoframesShort': return twoFrames(b, 1);
    default: throw new Error(`no icon variant ${name}`);
  }
}

const save = (name, title, lineBreak, modified, extra = {}) => ({
  name,
  title,
  lineBreak,
  created: at(modified.year - 1, 1, 1, 0, 0, 0),
  modified,
  mode: extra.mode,
  sys: extra.sys ?? iconSys({ title, titleBytes: extra.titleBytes, lineBreak, half4: extra.half4, half14: extra.half14 }),
  ico: extra.ico,
});

export const SAVES = {
  'saves-1': [save('SYNSAVE0001', 'Synthetic Save One', 10, at(2026, 5, 20, 14, 30, 15))],
  'saves-3': [
    save('SYNSAVE0001', 'Alpha Middle Date', 6, at(2026, 3, 10, 12, 0, 0)),
    save('SYNSAVE0002', 'Beta Newest', 0, at(2026, 7, 1, 8, 30, 45)),
    save('SYNSAVE0003', 'Gamma Oldest Year', 6, at(2025, 12, 25, 23, 59, 59)),
  ],
  'saves-9': [
    ['Nine Grid Save 1', 9, at(2026, 4, 3, 6, 0, 0), {}],
    ['Alpha Beta Gamma Delta Epsilon', 0, at(2026, 9, 14, 10, 30, 0), { half4: 1 }],
    ['Abcdefghij Klmnopqrstuvwxyz', 0, at(2026, 9, 14, 10, 29, 59), { half4: 3 }],
    ['Ab Cd Ef Gh Ij Kl Mn Op Qr St', 40, at(2026, 9, 14, 9, 45, 12), { half4: 4 }],
    ['Fixed Break Even', 4, at(2026, 9, 14, 10, 30, 5), { half4: 5 }],
    ['Abcdefghijklmnopqrstuvwxyz Abcde', 0, at(2024, 11, 11, 23, 59, 59), { half4: 2 }],
    ['   Spaced Out   ', 0, at(2026, 9, 14, 10, 30, 5), { half14: 1 }],
    ['Nine Grid Save 8', 12, at(2026, 12, 1, 0, 0, 1), { mode: 0x842f }],
    ['Nine Grid Save 9', 32, at(2025, 6, 6, 12, 0, 0), {}],
  ].map(([title, lineBreak, modified, extra], i) => save(`SYNSAVE000${i + 1}`, title, lineBreak, modified, extra)),
  'saves-25': Array.from({ length: 25 }, (_, i) =>
    save(`SYNSAVE${String(i + 1).padStart(4, '0')}`, `Many Save ${i + 1}`, 0, at(2020 + Math.floor(i / 6) + (i % 2), 1 + (i * 5) % 12, 1 + (i * 7) % 28, (i * 3) % 24, (i * 11) % 60, (i * 13) % 60))),
  'saves-titles': [
    ['Seventeen Chars A', 0, {}],
    ['Abcdefghijklmn   Opqrstuvwxyz', 0, {}],
    ['Abcdefghijklmn  Opqrstuvwxyzabc', 0, {}],
    ['09AZaz', 12, {}],
    ['', 0, { titleBytes: Buffer.alloc(0) }],
    ['Plain ascii title', 8, { titleBytes: Buffer.from('Plain ascii title', 'latin1') }],
    ['Ascii title longer than thirty three bytes', 0, { titleBytes: Buffer.from('Ascii title longer than thirty three bytes', 'latin1') }],
    ['Control byte', 0, { titleBytes: Buffer.concat([Buffer.from([5]), Buffer.from('ontrol byte', 'latin1')]) }],
    ['Single then pairs', 0, { titleBytes: Buffer.concat([Buffer.from([0x41]), sjisTitle('BC')]) }],
    ['        ', 0, {}],
    ['A    ', 0, {}],
    ['Short', 20, {}],
    ['Auto Because Too Wide', 34, {}],
    ['Manual Break Thirty Two Wide Fit', 32, {}],
    ['Abcdefghijklmnopqrstuvwxyzabcdef', 30, {}],
    ['Manual two', 2, {}],
  ].map(([title, lineBreak, extra], i) => save(`SYNTITLE${String(i + 1).padStart(3, '0')}`, title, lineBreak, at(2026, 6, 15, 9, 30, (i * 7) % 16), extra)),
  'saves-icons': [
    ...['valid', 'short19', 'magic0', 'magic1', 'magic2', 'magic3', 'shapes9', 'vertices1801', 'frames9', 'keys11', 'cut8', 'twoframes', 'twoframesShort'].map((variant) => ({ variant, label: `Icon ${variant}`, extra: { ico: iconVariant(variant) } })),
    ...[260, 324, 388].map((offset) => ({ variant: `name${offset}`, label: `Name ${offset} empty`, extra: { sys: iconSysWithoutName(offset) } })),
  ].map(({ label, extra }, i) => save(`SYNICON${String(i + 1).padStart(4, '0')}`, label, 0, at(2026, 6, 15, 9, (i * 7) % 16, 0), extra)),
  'saves-iconlimits': [
    ['Shapes 8', { shapes: 8 }], ['Shapes 9', { shapes: 9 }], ['Vertices 1800', { vertices: 1800 }], ['Vertices 1801', { vertices: 1801 }],
    ['Frames 8', { frames: Array(8).fill(1) }], ['Frames 9', { frames: Array(9).fill(1) }], ['Keys 10', { frames: [10] }], ['Keys 11', { frames: [11] }],
    ['Two shapes', { shapes: 2 }],
  ].map(([label, spec], i) => save(`SYNLIMIT${String(i + 1).padStart(3, '0')}`, label, 0, at(2026, 6, 15, 9, (i * 7) % 16, 0), { ico: iconBuilt(spec) })),
  'saves-bad': [
    save('SYNGOOD0001', 'Good Save', 5, at(2026, 8, 3, 10, 0, 0)),
    save('SYNSHORT001', 'Short icon sys', 6, at(2026, 8, 2, 10, 0, 0), { sys: iconSys({ title: 'Short icon sys', lineBreak: 6, size: 900 }) }),
    save('SYNNOMAGIC1', 'No PS2D magic', 3, at(2026, 8, 1, 10, 0, 0), { sys: iconSys({ title: 'No PS2D magic', lineBreak: 3, magic: 'XXXX' }) }),
  ],
  'saves-1000': [save('SYNFLAG1000', 'Mode 0x1000 Save', 5, at(2026, 5, 20, 14, 30, 15), { mode: 0x8427 | 0x1000 })],
};

export function makeImage(saves, time = at(2026, 10, 13, 12, 0, 0)) {
  const card = newCard(time);
  for (const s of saves) {
    addDirectory(card, {
      name: s.name,
      mode: s.mode,
      created: s.created,
      modified: s.modified,
      files: [{ name: 'icon.sys', data: s.sys }, { name: ICON_NAME, data: s.ico ?? iconPlaceholder() }],
    });
  }
  return renderCard(card);
}

if (process.argv[2] && process.argv[1].endsWith('make_saves.mjs')) {
  const dir = process.argv[2];
  fs.mkdirSync(dir, { recursive: true });
  for (const [name, saves] of Object.entries(SAVES)) {
    fs.writeFileSync(path.join(dir, `${name}.ps2`), makeImage(saves));
    console.log(`wrote ${dir}/${name}.ps2 (${saves.length} saves)`);
  }
}
