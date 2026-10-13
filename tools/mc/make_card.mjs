// node make_card.mjs <dir>: writes blank.ps2 and formatted-empty.ps2 (raw 528-byte pages).
// The layout is the public memory card format description (References/readings/mc-format-sources.md);
// the superblock words past 0x152 and the block-1023 copy are not in it and come from the OSD's own
// formatted image (verify_mc_image.mjs lists them).
import * as fs from 'node:fs';
import * as path from 'node:path';
import { eccPage } from './ecc.mjs';
import { MAGIC, PAGE, RAW_PAGE, RAW_SIZE } from './read_card.mjs';

export const DIR_MODE = 0x8427;
export const PARENT_MODE = 0xa426;

export const timeOf = (date) => ({ sec: date.getSeconds(), min: date.getMinutes(), hour: date.getHours(), day: date.getDate(), month: date.getMonth() + 1, year: date.getFullYear() });

export const blankImage = () => Buffer.alloc(RAW_SIZE, 0xff);

function putTime(buffer, at, t) {
  buffer[at] = 0;
  buffer[at + 1] = t.sec;
  buffer[at + 2] = t.min;
  buffer[at + 3] = t.hour;
  buffer[at + 4] = t.day;
  buffer[at + 5] = t.month;
  buffer.writeUInt16LE(t.year, at + 6);
}

const CLUSTER = 2 * PAGE;
const CLUSTERS = 8192;
const ALLOC_OFFSET = 41;
const IFC_CLUSTER = 8;
const FAT_ENTRY = 4;
const FAT_CLUSTERS = (CLUSTERS * FAT_ENTRY) / CLUSTER;
const ALLOC_END = 8135;
const TAIL_WORDS = [0x400, 0x100, 8, 0xffffffff, 0, 0, 0, 8001, 0, 0, 0xffffffff, 0];

export function superblockPage() {
  const d = Buffer.alloc(PAGE);
  d.fill(0xff, 0xd0);
  d.write(MAGIC, 0, 'latin1');
  d.write('1.2.0.0', 0x1c, 'latin1');
  d.writeUInt16LE(PAGE, 0x28);
  d.writeUInt16LE(2, 0x2a);
  d.writeUInt16LE(16, 0x2c);
  d.writeUInt16LE(0xff00, 0x2e);
  d.writeUInt32LE(CLUSTERS, 0x30);
  d.writeUInt32LE(ALLOC_OFFSET, 0x34);
  d.writeUInt32LE(ALLOC_END, 0x38);
  d.writeUInt32LE(1023, 0x40);
  d.writeUInt32LE(1022, 0x44);
  d.writeUInt32LE(IFC_CLUSTER, 0x50);
  d.set([2, 0x2b, 0, 0], 0x150);
  TAIL_WORDS.forEach((word, i) => d.writeUInt32LE(word, 0x154 + 4 * i));
  return d;
}

const FILE_MODE = 0x8497;
const ENTRIES_PER_CLUSTER = CLUSTER / PAGE;
const FREE = 0x7fffffff;
const LAST = 0xffffffff;

function entryBuffer({ mode, length, created, modified, cluster = 0, dirEntry = 0, name }) {
  const e = Buffer.alloc(PAGE);
  e.writeUInt16LE(mode, 0);
  e.writeUInt32LE(length, 4);
  putTime(e, 8, created);
  e.writeUInt32LE(cluster, 0x10);
  e.writeUInt32LE(dirEntry, 0x14);
  putTime(e, 0x18, modified);
  e.write(name, 0x40, 'latin1');
  return e;
}

export function newCard(time) {
  const fat = new Uint32Array(CLUSTERS);
  for (let c = 0; c < CLUSTERS; c++) fat[c] = c === 0 || c >= ALLOC_END ? LAST : FREE;
  const root = [
    entryBuffer({ mode: DIR_MODE, length: 2, created: time, modified: time, name: '.' }),
    entryBuffer({ mode: PARENT_MODE, length: 0, created: time, modified: time, name: '..' }),
  ];
  const card = { time, fat, data: new Map(), root, rootChain: [0] };
  writeEntries(card, root, card.rootChain);
  return card;
}

function allocate(card) {
  for (let c = 1; c < ALLOC_END; c++) {
    if (card.fat[c] === FREE) {
      card.fat[c] = LAST;
      return c;
    }
  }
  throw new Error('card full');
}

function extend(card, chain, clusters) {
  while (chain.length < clusters) {
    const c = allocate(card);
    card.fat[chain[chain.length - 1]] = 0x80000000 | c;
    chain.push(c);
  }
}

function writeEntries(card, entries, chain) {
  extend(card, chain, Math.ceil(entries.length / ENTRIES_PER_CLUSTER));
  chain.forEach((c, i) => {
    const bytes = Buffer.alloc(CLUSTER);
    for (let k = 0; k < ENTRIES_PER_CLUSTER && i * ENTRIES_PER_CLUSTER + k < entries.length; k++) entries[i * ENTRIES_PER_CLUSTER + k].copy(bytes, k * PAGE);
    card.data.set(c, bytes);
  });
}

function writeFile(card, bytes) {
  if (bytes.length === 0) throw new Error('empty file');
  const first = allocate(card);
  const chain = [first];
  extend(card, chain, Math.ceil(bytes.length / CLUSTER));
  chain.forEach((c, i) => {
    const part = Buffer.alloc(CLUSTER);
    bytes.copy(part, 0, i * CLUSTER, Math.min(bytes.length, (i + 1) * CLUSTER));
    card.data.set(c, part);
  });
  return first;
}

/** Adds a directory to the root holding files [{ name, data, created?, modified? }]; clusters come from the FAT. */
export function addDirectory(card, { name, files, mode = DIR_MODE, created = card.time, modified = created }) {
  const index = card.root.length;
  const count = 2 + files.length;
  const dirChain = [allocate(card)];
  const self = { mode, length: count, created, modified, dirEntry: index, name: '.' };
  const entries = [entryBuffer(self), entryBuffer({ mode: PARENT_MODE, length: 0, created, modified, name: '..' })];
  for (const f of files) {
    const first = writeFile(card, f.data);
    entries.push(entryBuffer({ mode: FILE_MODE, length: f.data.length, created: f.created ?? created, modified: f.modified ?? modified, cluster: first, name: f.name }));
  }
  writeEntries(card, entries, dirChain);
  card.root.push(entryBuffer({ mode, length: count, created, modified, cluster: dirChain[0], name }));
  card.root[0].writeUInt32LE(card.root.length, 4);
  writeEntries(card, card.root, card.rootChain);
  return card;
}

export function renderCard(card) {
  const image = blankImage();
  const logical = new Map();
  const cluster = (n, bytes) => {
    if (bytes.length !== CLUSTER) throw new Error(`cluster ${n}: ${bytes.length} bytes`);
    logical.set(n * 2, bytes.subarray(0, PAGE));
    logical.set(n * 2 + 1, bytes.subarray(PAGE));
  };

  logical.set(0, superblockPage());
  for (const [c, bytes] of card.data) cluster(ALLOC_OFFSET + c, bytes);

  const entries = Buffer.alloc(FAT_CLUSTERS * CLUSTER);
  for (let c = 0; c < CLUSTERS; c++) entries.writeUInt32LE(card.fat[c], c * FAT_ENTRY);
  const ifc = Buffer.alloc(CLUSTER, 0xff);
  for (let i = 0; i < FAT_CLUSTERS; i++) {
    ifc.writeUInt32LE(IFC_CLUSTER + 1 + i, i * FAT_ENTRY);
    cluster(IFC_CLUSTER + 1 + i, entries.subarray(i * CLUSTER, (i + 1) * CLUSTER));
  }
  cluster(IFC_CLUSTER, ifc);

  const put = (page, data) => {
    data.copy(image, page * RAW_PAGE);
    Buffer.from(eccPage(data)).copy(image, page * RAW_PAGE + PAGE);
    image.fill(0, page * RAW_PAGE + PAGE + 12, (page + 1) * RAW_PAGE);
  };
  const erased = Buffer.alloc(PAGE, 0xff);
  const blocks = new Set([0, 1, 2, 3, 4, 5]);
  for (const page of logical.keys()) blocks.add(Math.floor(page / 16));
  for (const block of blocks) for (let p = block * 16; p < block * 16 + 16; p++) put(p, logical.get(p) ?? erased);
  for (let p = 0; p < 16; p++) put(1023 * 16 + p, logical.get(p) ?? erased);
  return image;
}

export const formattedEmpty = (time) => renderCard(newCard(time));

if (process.argv[2] && process.argv[1].endsWith('make_card.mjs')) {
  const dir = process.argv[2];
  fs.mkdirSync(dir, { recursive: true });
  fs.writeFileSync(path.join(dir, 'blank.ps2'), blankImage());
  fs.writeFileSync(path.join(dir, 'formatted-empty.ps2'), formattedEmpty(timeOf(new Date())));
  console.log(`wrote ${dir}/blank.ps2 and ${dir}/formatted-empty.ps2`);
}
