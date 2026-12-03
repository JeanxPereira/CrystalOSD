// How the Browser loads a memory card save's own icon file into an icon slot, HDD OSD 1.10U.
//
//   request   0x0023F6F8: the page's step hands a record, "/" + the save's name, the name index (0: the list icon, 1: the copy
//             icon, 2: the delete icon, the three names of icon.sys at +0x104, +0x144, +0x184) and the save's mode
//   enter     0x0023E368: the path "<dir>/<icon file name>" becomes "mc%d:%s"; 0x0025B108 -> 0x0025A810 picks the slot from the
//             44 entries of the table at 0x002DA620 (1024 bytes each: the path, +0x3F0 a 64-bit stamp, +0x3F8 the in-use word):
//             a path equal to the entry's string is a hit (the word 0x00370B1C = 1: the slot is the entry's, no read), else the
//             free entry (+0x3F8 = 0) with the smallest stamp, the first one on a tie, and entry 0 when none is free (the
//             running minimum starts at 2^64 - 1 and entry 0 is the initial answer)
//             iconinfo+8 = 0 (2 for the device type 0x10B), iconinfo+0x10 = the slot; a hit then calls 0x0025AB58(slot, 1)
//             (in-use = 1, stamp = the frame counter 0x00370698 + 1); a miss sets the request word +4 to the slot and starts the
//             copy engine 0x0023C880 (card, path, destination 0x017C0000) and copies the path into the entry
//   complete  0x0023E578: 0x00256788(slot) frees a loaded slot (flag 0x004DA780[slot] = 1: 0x0023BFA8 clears its shape word
//             0x0041EEB4[slot] and counts down 0x0041EEB0; the flag is cleared), 0x0023E488 checks the header of the file at
//             0x017C0000 (size 0x00370B20), 0x0023AFC8 parses it into the slot (-1 when the slot's shape word is not 0 or the
//             parser rejects the file); invalid: 0x0025B050 clears the entry (1024 bytes) and the result is -4; valid:
//             0x00256770 sets the flag, 0x0025AB58(slot, 1), result 0
//   error     a result of -4 gives the error record, which loads the picture OSDPIC11 through the same table
//             (0x0023F970: "OSDPIC%d", the same allocator, 0x0023AFC8 from the resident ICOIMAGE member, 0x00256770, the name
//             into the entry, 0x0025AB58)
//   record    0x0025A1A8: record+0x684 = iconinfo+0x10 (the slot), record+0x680 = 0 for kind 18, else 1 (the 3D draw 0x00259240)
//   read      0x0023C880 opens the file, 0x0023C8C0 (state machine at 0x00427EC8) asks sceMcRead for 0x130000 bytes at 0x017C0000;
//             a count above 0x12FFFF (a file of 0x130000 bytes or more) ends the copy in -4: 0x0023F840 clears the slot's entry
//             (0x0025B050) and returns -4; otherwise the count is the size word 0x00370B20 and 0x0023E578 runs
//   page      0x002554B8 (every page setup) calls 0x00257788 -> 0x0025AFE8: the in-use word of the 44 entries of both tables is 0
//   exit      0x0023FA78 (from 0x0024ED38): 0x00256788 for each of the 44 slots, then 0x0025AC70 clears the three tables
// The icon file bytes, the save's directory and the file lengths come from the card image of the capture (<name>.ps2 beside the
// trace); the slot's vertex packet, box, header float and shape word are recomputed with References/model/browser_icons.mjs
// (the model verify_ico_decode.mjs holds against the console).
// ROM 2.30 has the same job with another table (0x003C2700, 44 entries of 0x970 bytes keyed by "mc%d:/<dir>", the slot is the
// entry's index, a hit copies the cached iconinfo and reads nothing; allocator 0x00238450, request 0x0023B460 ("mc%d:%s" at 0x00238560), completion
// 0x00238D60): not covered, no ROM capture of a save grid exists (the report names it).
// CLOCK_BUILD=hdd node verify_browser_save_icon_load.mjs <trace.jsonl>
import * as fs from 'node:fs';
import { readTraceFor, probesOf, pick, range, pc, BUILD, BUILD_NAME } from '../lib/index.mjs';
import { parseIco, vertexPacket, iconBox } from '../model/browser_icons.mjs';
import { superblock, fat, directory, chain, clusterBytes, readImage } from '../../tools/mc/read_card.mjs';

const TABLE = 0x2da620, ENTRY = 0x400, ENTRIES = 44;
const REQ = 0x470ee0, REQ_SIZE = 0x24;
const FLAGS = 0x4da780, COUNTS = 0x41eeb0, COUNTS_SIZE = 0xb4;
const RAW = 0x17c0000, RAW_SIZE = 0x400, READ_CAP = 0x130000;
const COUNTER = 0x370698;
const BUF0 = 0xb5c000, BUF0_STEP = 0x48000, BUF0_PROBED = 0x2000, SLOTS = 16;
const HEADERS = 0x2a8100, HEADER_STEP = 0xe0, BOX = 0x426d40;
const MAX = 0xffffffffffffffffn;
const DEVICES = 0x2e5620, DEVICE_STEP = 0x940;
const deviceFlags = () => Array.from({ length: ENTRIES }, (_, k) => range(DEVICES + DEVICE_STEP * k + 0x3f8, 4));

const SPEC = pick({
  hdd: [
    ['request', { pc: pc(0x23f6f8), ranges: ['a1:0x100'] }],
    ['enter', { pc: pc(0x23e368), ranges: ['a0:0x100', range(REQ, REQ_SIZE), range(0x470f00, 0x40)] }],
    ['alloc', { pc: pc(0x23e3f8), ranges: ['s3:0x100', range(TABLE, ENTRY * ENTRIES), range(FLAGS, ENTRIES), range(COUNTER, 8), range(REQ, REQ_SIZE), range(0x470f00, 0x40)] }],
    ['allocated', { pc: pc(0x23e404), ranges: [range(0x370b1c, 4)] }],
    ['hit', { pc: pc(0x23e410), ranges: ['s1:0x20'] }],
    ['miss', { pc: pc(0x23e438), ranges: ['s1:0x20'] }],
    ['issued', { pc: pc(0x23e450), ranges: [range(REQ, REQ_SIZE)] }],
    ['open', { pc: pc(0x23c880), ranges: ['a1:0x80', range(0x470efc, 4)] }],
    ['complete', { pc: pc(0x23e578), ranges: [range(REQ, REQ_SIZE), range(0x370b20, 4), range(RAW, RAW_SIZE), range(FLAGS, ENTRIES), range(COUNTS, COUNTS_SIZE)] }],
    ['header', { pc: pc(0x23e5a4), ranges: [range(FLAGS, ENTRIES), range(COUNTS, COUNTS_SIZE)] }],
    ['parsed', { pc: pc(0x23e5b8), ranges: [range(COUNTS, COUNTS_SIZE), range(FLAGS, ENTRIES), range(HEADERS, HEADER_STEP * ENTRIES), range(BOX, 32 * ENTRIES), ...Array.from({ length: SLOTS }, (_, s) => range(BUF0 + BUF0_STEP * s, BUF0_PROBED))] }],
    ['pollFail', { pc: pc(0x23f940), ranges: [range(TABLE, ENTRY * ENTRIES), range(REQ, REQ_SIZE)] }],
    ['pollFailed', { pc: pc(0x23f948), ranges: [range(TABLE, ENTRY * ENTRIES)] }],
    ['done', { pc: pc(0x23e5f0), ranges: [range(TABLE, ENTRY * ENTRIES), range(FLAGS, ENTRIES), range(COUNTS, COUNTS_SIZE), range(COUNTER, 8)] }],
    ['setup', { pc: pc(0x25a2b8), ranges: ['s0:0x6a0'] }],
    ['osd', { pc: pc(0x23f970), ranges: [] }],
    ['osdAlloc', { pc: pc(0x23f9b0), ranges: ['a0:0x20', range(TABLE, ENTRY * ENTRIES), range(COUNTER, 8)] }],
    ['osdAllocated', { pc: pc(0x23f9b8), ranges: ['sp:0x10'] }],
    ['osdEnd', { pc: pc(0x23fa54), ranges: [range(TABLE, ENTRY * ENTRIES), range(FLAGS, ENTRIES), range(COUNTS, COUNTS_SIZE), range(COUNTER, 8), 's0:0x20'] }],
    ['tagIn', { pc: pc(0x25ab58), ranges: [range(TABLE, ENTRY * ENTRIES), range(COUNTER, 8)] }],
    ['tagOut', { pc: pc(0x25ab80), ranges: [range(TABLE, ENTRY * ENTRIES)] }],
    ['clearIn', { pc: pc(0x257790), ranges: [range(TABLE, ENTRY * ENTRIES), ...deviceFlags()] }],
    ['clearOut', { pc: pc(0x257798), ranges: [range(TABLE, ENTRY * ENTRIES), ...deviceFlags()] }],
    ['exit', { pc: pc(0x23fa78), ranges: [range(FLAGS, ENTRIES), range(COUNTS, COUNTS_SIZE), range(TABLE, ENTRY * ENTRIES)] }],
    ['exited', { pc: pc(0x23faa4), ranges: [range(FLAGS, ENTRIES), range(COUNTS, COUNTS_SIZE)] }],
    ['cleared', { pc: pc(0x25acbc), ranges: [range(TABLE, ENTRY * ENTRIES)] }],
    ['draw', { pc: pc(0x2567d0), ranges: [range(FLAGS, ENTRIES)] }],
  ],
  rom: [],
});
export const PROBES = SPEC.map(([, probe]) => probe);
export const NAMES = SPEC.map(([name]) => name);

// ---- reading probed memory ----
const grab = (record, address, length) => {
  for (const m of record.mem) if (m.bytes && address >= m.address && address + length <= m.address + m.bytes.length) return m.bytes.subarray(address - m.address, address - m.address + length);
  return null;
};
const need = (record, address, length) => grab(record, address, length) ?? (() => { throw new Error(`0x${record.pc.toString(16)}: 0x${address.toString(16)}+0x${length.toString(16)} was not probed`); })();
const cstr = (bytes) => { const end = bytes.indexOf(0); return bytes.subarray(0, end < 0 ? bytes.length : end).toString('latin1'); };
const word = (record, address) => need(record, address, 4).readInt32LE(0);
const hex = (n) => `0x${(n >>> 0).toString(16)}`;

// ---- the card image ----
function loadCard(file) {
  const image = readImage(file);
  const sb = superblock(image);
  const table = fat(image, sb);
  const rootCount = clusterBytes(image, sb, sb.allocOffset + sb.rootdirCluster).readUInt32LE(4);
  const root = directory(image, sb, table, sb.rootdirCluster, rootCount);
  const bytesOf = (entry) => Buffer.concat(chain(table, entry.cluster).map((c) => clusterBytes(image, sb, sb.allocOffset + c))).subarray(0, entry.length);
  const fileOf = (dirName, fileName) => {
    const dir = root.find((e) => e.name === dirName && (e.mode & 0x20));
    const found = dir && directory(image, sb, table, dir.cluster, dir.length).find((e) => e.name === fileName && !(e.mode & 0x20));
    return found ? bytesOf(found) : null;
  };
  return { fileOf };
}

// ---- 0x0025A810: the allocator over the table, from the probed table ----
const entryOf = (table, k) => table.subarray(k << 10, (k + 1) << 10);
function allocate(table, name) {
  let best = MAX, pick = 0;
  for (let k = 0; k < ENTRIES; k++) {
    const entry = entryOf(table, k);
    if (cstr(entry) === name) return { slot: k, hit: true };
    if (BigInt(entry.readInt32LE(0x3f8)) !== 0n) continue;
    const stamp = BigInt(entry.readBigUInt64LE(0x3f0));
    if (stamp < best) { best = stamp; pick = k; }
  }
  return { slot: pick, hit: false };
}
// Wrong rules that the capture must tell apart from the allocator's: the first free entry, the largest stamp, no in-use test.
const WRONG = {
  firstFree: (table, name) => { for (let k = 0; k < ENTRIES; k++) { const e = entryOf(table, k); if (cstr(e) === name) return k; } for (let k = 0; k < ENTRIES; k++) if (entryOf(table, k).readInt32LE(0x3f8) === 0) return k; return 0; },
  largestStamp: (table, name) => { let best = -1n, pick = 0; for (let k = 0; k < ENTRIES; k++) { const e = entryOf(table, k); if (cstr(e) === name) return k; if (e.readInt32LE(0x3f8) === 0 && e.readBigUInt64LE(0x3f0) > best) { best = e.readBigUInt64LE(0x3f0); pick = k; } } return pick; },
  lastOnTie: (table, name) => { let best = MAX, pick = 0; for (let k = 0; k < ENTRIES; k++) { const e = entryOf(table, k); if (cstr(e) === name) return k; if (e.readInt32LE(0x3f8) === 0 && e.readBigUInt64LE(0x3f0) <= best) { best = e.readBigUInt64LE(0x3f0); pick = k; } } return pick; },
  ignoreInUse: (table, name) => { let best = MAX, pick = 0; for (let k = 0; k < ENTRIES; k++) { const e = entryOf(table, k); if (cstr(e) === name) return k; if (e.readBigUInt64LE(0x3f0) < best) { best = e.readBigUInt64LE(0x3f0); pick = k; } } return pick; },
};

// ---- 0x0023E488: the header check, from the file bytes laid over the probed memory at 0x017C0000 ----
function headerCheck(memory, size) {
  const at = (offset, length) => { if (offset < 0 || offset + length > memory.length) throw new Error(`header check reads 0x${offset.toString(16)}, beyond the probed memory`); return offset; };
  const i32 = (offset) => memory.readInt32LE(at(offset, 4));
  if (size < 0x14) return 0;
  if (memory[at(0, 1)] !== 0 || memory[at(1, 1)] !== 0 || memory[at(2, 1)] !== 1 || memory[at(3, 1)] !== 0) return 0;
  const shapes = i32(4);
  if (shapes >= 9) return 0;
  const vertices = i32(0x10);
  if (vertices >= 0x709) return 0;
  const stride = Math.imul(vertices, (shapes << 3) + 16);
  const frames = i32(stride + 0x14 + 0x10);
  if (frames >= 9) return 0;
  let end = stride + 0x28, p = stride + 0x14 + 0x14;
  for (let i = 0; i < frames; i++) {
    const keys = i32(p + 4);
    if (keys >= 11) return 0;
    p += (keys << 3) + 8;
    end += (keys << 3) + 8;
  }
  if ((i32(8) & 0xc) === 0xc) end += 4 + i32(p);
  return size >= end ? 1 : 0;
}

// ---- 0x0023E768: icon.sys ----
const sysResult = (sys) => (sys.length < 964 || sys.toString('latin1', 0, 4) !== 'PS2D' || sys[260] === 0 || sys[324] === 0 || sys[388] === 0 ? -4 : 1);

// ---- 0x00256788 and 0x0023BFA8: free a loaded slot ----
function freeSlot(flags, counts, slot) {
  const f = Buffer.from(flags), c = Buffer.from(counts);
  if (f[slot] === 1) {
    if (slot < ENTRIES && c.readInt32LE(4 + (slot << 2)) !== 0) { c.writeInt32LE(0, 4 + (slot << 2)); c.writeInt32LE(c.readInt32LE(0) - 1, 0); }
    f[slot] = 0;
  }
  return { flags: f, counts: c };
}

// ---- tallies ----
const tally = {};
const problems = [];
const check = (name, ok, why) => {
  const t = (tally[name] ??= { equal: 0, total: 0 });
  t.total += 1;
  if (ok) t.equal += 1;
  else if (problems.length < 20) problems.push(`${name}: ${why}`);
};
const seen = { requests: 0, loads: 0, hits: 0, misses: 0, valid: 0, invalid: 0, rejected: 0, osd: 0, osdHits: 0, tags: 0, clears: 0, exits: 0, setups: 0, draws: 0, packets: 0, controls: {}, skipped: [] };
const control = (name, differs) => { seen.controls[name] ??= { total: 0, differ: 0 }; seen.controls[name].total += 1; if (differs) seen.controls[name].differ += 1; };

export function verify(file) {
  const trace = readTraceFor(file, PROBES);
  if (!trace.complete) throw new Error(`${file}: ${trace.reason}`);
  const groups = probesOf(trace, PROBES);
  const order = new Map(trace.probes.map((r, i) => [r, i]));
  const events = groups.flatMap((g, i) => g.filter((r) => !r.preroll).map((rec) => ({ name: NAMES[i], rec, seq: order.get(rec) }))).sort((a, b) => a.seq - b.seq);
  const imageFile = file.replace(/\.trace\.jsonl(\.gz)?$/, '.ps2');
  if (!fs.existsSync(imageFile)) throw new Error(`${imageFile}: the card image of the capture is missing`);
  const card = loadCard(imageFile);
  const writes = (trace.inputs ?? []).filter((x) => x.type === 'write');

  // Group the events into requests (0x23F6F8), the loads inside them, the picture loads by their iconinfo pointer.
  const requests = [];
  const byInfo = new Map();
  let load = null;
  let lastRequest = null;
  const osdLoads = [];
  let osd = null;
  const tags = [];
  const clears = [];
  const exits = [];
  for (const { name, rec } of events) {
    if (name === 'request') {
      lastRequest = { rec, load: null, osds: [], infoPtr: rec.gpr[6] >>> 0 };
      requests.push(lastRequest);
      byInfo.set(lastRequest.infoPtr, lastRequest);
      load = null;
    } else if (name === 'enter') {
      load = { enter: rec, request: lastRequest, hit: null, miss: null, events: {} };
      if (lastRequest) lastRequest.load = load;
    } else if (['alloc', 'allocated', 'hit', 'miss', 'issued', 'complete', 'header', 'parsed', 'done', 'pollFail', 'pollFailed'].includes(name)) {
      if (!load) throw new Error(`${name} at frame ${rec.frame} without a 0x23E368 before it`);
      load.events[name] = rec;
    } else if (name === 'open') {
      if (load && word(rec, 0x470efc) === 1) load.open = rec;
    } else if (name === 'osd') {
      osd = { enter: rec, events: {}, infoPtr: rec.gpr[5] >>> 0 };
      osdLoads.push(osd);
      (byInfo.get(osd.infoPtr)?.osds ?? []).push(osd);
    } else if (['osdAlloc', 'osdAllocated', 'osdEnd'].includes(name)) {
      if (!osd) throw new Error(`${name} at frame ${rec.frame} without a 0x23F970 before it`);
      osd.events[name] = rec;
    } else if (name === 'tagIn') tags.push({ in: rec });
    else if (name === 'tagOut') tags.at(-1).out = rec;
    else if (name === 'clearIn') clears.push({ in: rec });
    else if (name === 'clearOut') clears.at(-1).out = rec;
    else if (name === 'exit') exits.push({ exit: rec });
    else if (name === 'exited') exits.at(-1).exited = rec;
    else if (name === 'cleared') exits.at(-1).cleared = rec;
  }

  // ---- each request: the route, the path, the slot, the read, the completion ----
  const loads = [];
  const infoSlots = new Map();
  for (const request of requests) {
    seen.requests += 1;
    const r = request.rec;
    const dir = cstr(need(r, r.gpr[5], 0x100));
    const type = r.gpr[8] | 0, mode = r.gpr[9] >>> 0, index = r.gpr[7] | 0, cardNumber = r.gpr[4] | 0;
    const where = `frame ${r.frame} ${dir}`;
    const sys = card.fileOf(dir.replace(/^\//, ''), 'icon.sys');
    const routed = !([1, 3, 5, 7].includes(type) || (mode & 0x1000)) && sys !== null && sysResult(sys) === 1;
    const special = sys !== null && /^B[IEA]DATA-SYSTEM$/.test(dir.replace(/^\//, '')) && cstr(sys.subarray(260 + 64 * index, 292 + 64 * index)).startsWith('sce');
    if (special) { seen.skipped.push(`${where}: the device-icon route`); continue; }
    check('route: 0x23E368 follows exactly when the type reads the icon.sys, the mode lacks 0x1000 and the icon.sys parses', (request.load ? 1 : 0) === (routed ? 1 : 0), `${where}: entered ${!!request.load}, expected ${routed}`);
    if (!request.load || !routed) continue;
    const L = request.load;
    loads.push(L);
    seen.loads += 1;
    const iconFile = cstr(sys.subarray(260 + 64 * index, 292 + 64 * index));
    const wantPath = `${dir}/${iconFile}`;
    const e = L.enter;
    check('path: 0x23E368 gets "<dir>/<name at +0x104 + 0x40 * index>"', cstr(need(e, e.gpr[4], 0x100)) === wantPath, `${where}: ${cstr(need(e, e.gpr[4], 0x100))}, wanted ${wantPath}`);
    check('path: iconinfo is the request\'s', (e.gpr[5] >>> 0) === request.infoPtr, `${where}: iconinfo ${hex(e.gpr[5])}`);
    const reqWords = (record) => [0, 4, 8, 0xc, 0x10, 0x14, 0x1c].map((o) => need(record, REQ + o, 4).readInt32LE(0));
    const rq = reqWords(e);
    check('request: card (+0x14, +0x10) and mode (+8) are the request\'s', rq[5] === cardNumber && rq[4] === cardNumber && (rq[2] >>> 0) === mode, `${where}: ${rq.join()}`);
    const a = L.events.alloc;
    const mcPath = `mc${cardNumber}:${wantPath}`;
    check('path: the allocator is given "mc%d:%s"', cstr(need(a, a.gpr[19], 0x100)) === mcPath, `${where}: ${cstr(need(a, a.gpr[19], 0x100))}, wanted ${mcPath}`);
    check('path: the device type 0x10B is not reached (a string from 0x470F00 would be used)', word(a, REQ + 0x10) !== 0x10b, where);
    const table = Buffer.from(need(a, TABLE, ENTRY * ENTRIES));
    const want = allocate(table, mcPath);
    const gotSlot = L.events.allocated.gpr[2] | 0;
    const gotHit = word(L.events.allocated, 0x370b1c) !== 0;
    check('alloc: slot = the entry of an equal path, else the free entry of the smallest stamp (entry 0 when none)', gotSlot === want.slot, `${where}: console ${gotSlot}, model ${want.slot}`);
    check('alloc: hit <=> an entry holds the path', gotHit === want.hit, `${where}: console ${gotHit}, model ${want.hit}`);
    for (const [wrongName, rule] of Object.entries(WRONG)) control(`alloc rule "${wrongName}" gives another slot`, rule(table, mcPath) !== gotSlot);
    const branch = gotHit ? L.events.hit : L.events.miss;
    check('alloc: the hit branch is taken <=> the word 0x370B1C is set; the other is not', !!branch && !(gotHit ? L.events.miss : L.events.hit), `${where}`);
    const info = need(branch, branch.gpr[17], 0x20);
    check('alloc: iconinfo+8 = 0 and iconinfo+0x10 = the slot', info.readInt32LE(8) === 0 && info.readInt32LE(0x10) === gotSlot && (branch.gpr[16] | 0) === gotSlot, `${where}: +8 ${info.readInt32LE(8)} +0x10 ${info.readInt32LE(0x10)}`);
    (infoSlots.get(request.infoPtr) ?? infoSlots.set(request.infoPtr, []).get(request.infoPtr)).push({ frame: r.frame, slot: gotSlot });
    L.slot = gotSlot;
    L.path = mcPath;
    L.table = table;
    L.where = where;
    L.wantFile = card.fileOf(dir.replace(/^\//, ''), iconFile);
    if (gotHit) {
      seen.hits += 1;
      check('hit: no read is started', !L.open && !L.events.issued && !L.events.complete, where);
      check('hit: the entry\'s path is the request\'s', cstr(entryOf(table, gotSlot)) === mcPath, where);
      check('hit: the slot is still loaded (flag 1)', need(a, FLAGS, ENTRIES)[gotSlot] === 1, where);
      continue;
    }
    seen.misses += 1;
    check('read: the copy engine is opened with the card, "<dir>/<name>" and 0x017C0000', !!L.open && (L.open.gpr[4] | 0) === cardNumber && cstr(need(L.open, L.open.gpr[5], 0x80)) === wantPath && (L.open.gpr[6] >>> 0) === RAW, `${where}`);
    check('read: the request word +4 is the slot and +0x1C is 1', !!L.events.issued && word(L.events.issued, REQ + 4) === gotSlot && word(L.events.issued, REQ + 0x1c) === 1, where);
    // 0x0023C8C0: the read is asked for 0x130000 bytes; a result above 0x12FFFF ends the copy in -4, 0x0023F840 clears the entry.
    const tooBig = L.wantFile !== null && L.wantFile.length >= READ_CAP;
    control('a file of 0x130000 bytes or more is read', tooBig);
    if (tooBig || L.events.pollFail) {
      const f = L.events.pollFail, g = L.events.pollFailed;
      check('read: a file of 0x130000 bytes or more ends the copy in -4: no completion, the entry of the slot cleared', !!f && !!g && !L.events.complete && (f.gpr[16] | 0) === -4 && word(f, REQ + 4) === gotSlot && entryOf(need(g, TABLE, ENTRY * ENTRIES), gotSlot).every((b) => b === 0) && [...Array(ENTRIES).keys()].filter((k) => k !== gotSlot).every((k) => entryOf(need(g, TABLE, ENTRY * ENTRIES), k).equals(entryOf(need(f, TABLE, ENTRY * ENTRIES), k))), where);
      check('read: only a file of 0x130000 bytes or more takes that path', tooBig === !!f, where);
      if (f && g) L.result = -4;
    }
  }

  // ---- completions ----
  for (const L of loads) {
    if (!L.events.complete || L.slot === undefined) continue;
    const c = L.events.complete, h = L.events.header, d = L.events.done;
    const where = L.where;
    if (!h || !d) { seen.skipped.push(`${where}: the capture ends before the completion returns`); continue; }
    const size = word(c, 0x370b20);
    const file = L.wantFile;
    check('read: the size word 0x370B20 = the bytes read = the file length', file !== null && file.length === size, `${where}: size ${size}, card ${file?.length}`);
    check('read: the request word +4 is the slot at the completion', word(c, REQ + 4) === L.slot, where);
    const memory = Buffer.from(need(c, RAW, RAW_SIZE));
    const n = Math.min(size, RAW_SIZE);
    check('read: the first bytes at 0x017C0000 are the file\'s', file !== null && memory.subarray(0, n).equals(file.subarray(0, n)), where);
    const image = Buffer.concat([file.subarray(0, Math.min(file.length, RAW_SIZE)), memory.subarray(Math.min(file.length, RAW_SIZE))]).subarray(0, RAW_SIZE);
    const flags0 = Buffer.from(need(c, FLAGS, ENTRIES)), counts0 = Buffer.from(need(c, COUNTS, COUNTS_SIZE));
    const freed = freeSlot(flags0, counts0, L.slot);
    check('complete: 0x00256788 frees the slot (flag 0, shape word 0, the total counted down)', need(h, FLAGS, ENTRIES).equals(freed.flags) && need(h, COUNTS, COUNTS_SIZE).equals(freed.counts), `${where}: flags/counts after the free differ`);
    control('the slot was loaded before the free (the free did something)', flags0[L.slot] === 1);
    const wantHeader = headerCheck(image, size);
    check('header: 0x0023E488 = the model of its tests', (h.gpr[2] | 0) === wantHeader, `${where}: console ${h.gpr[2] | 0}, model ${wantHeader}`);
    let result = -4, accepted = false, ico = null;
    if (wantHeader) {
      const p = L.events.parsed;
      check('parse: 0x0023AFC8 is called exactly when the header is valid', !!p, where);
      try { ico = parseIco(file.subarray(0, size)); } catch (error) { ico = { ok: false, why: `unreadable (${error.message})` }; }
      const shapeWordBusy = freed.counts.readInt32LE(4 + 4 * L.slot) !== 0;
      const gotParse = p ? (p.gpr[2] | 0) : null;
      const wantParse = ico.ok && !shapeWordBusy ? 0 : -1;
      check('parse: 0x0023AFC8 returns 0 for a file the model accepts and -1 for one it rejects', gotParse === wantParse, `${where}: console ${gotParse}, model ${wantParse} (${ico.why ?? 'accepted'})`);
      accepted = wantParse === 0;
      if (accepted && p) {
        seen.packets += 1;
        const counts = need(p, COUNTS, COUNTS_SIZE);
        check('slot: the shape word is the file\'s shape count and the total counts the slot', counts.readInt32LE(4 + 4 * L.slot) === ico.shapes && counts.readInt32LE(0) === freed.counts.readInt32LE(0) + 1, `${where}: ${counts.readInt32LE(4 + 4 * L.slot)} / ${ico.shapes}`);
        check('slot: the header float of the slot\'s block', need(p, HEADERS + HEADER_STEP * L.slot + 0x40, 4).readUInt32LE(0) === ico.headerFloat, where);
        const box = iconBox(ico);
        const gotBox = need(p, BOX + 32 * L.slot, 32);
        check('slot: the position box', box.min.concat(box.max).every((w, i) => gotBox.readUInt32LE(4 * i) === w), where);
        if (L.slot < SLOTS) {
          const packet = vertexPacket(ico);
          const bytes = Buffer.from(packet.buffer, packet.byteOffset, packet.byteLength);
          if (bytes.length > BUF0_PROBED) seen.skipped.push(`${where}: the vertex packet is ${bytes.length} bytes, more than the ${BUF0_PROBED} probed`);
          else {
            const got = need(p, BUF0 + BUF0_STEP * L.slot, bytes.length);
            check('slot: the vertex packet at 0x00B5C000 + 0x48000 * slot', got.equals(bytes), where);
            control('the vertex packet is not all zero', bytes.some((b) => b !== 0));
          }
        } else seen.skipped.push(`${where}: slot ${L.slot}: the packet is not compared`);
        if (ico.textured) seen.skipped.push(`${where}: the texture packet is not compared (the file claims a texture it does not carry)`);
      }
    }
    result = wantHeader && accepted ? 0 : -4;
    check('result: 0 for a valid file the parser takes, -4 otherwise', (d.gpr[2] | 0) === result, `${where}: console ${d.gpr[2] | 0}, model ${result}`);
    const after = need(d, TABLE, ENTRY * ENTRIES);
    const flagsAfter = need(d, FLAGS, ENTRIES);
    const countsAfter = need(d, COUNTS, COUNTS_SIZE);
    const counter = Number(need(d, COUNTER, 8).readBigUInt64LE(0));
    const others = (k) => k !== L.slot;
    check('post: the other entries of the table are unchanged', [...Array(ENTRIES).keys()].filter(others).every((k) => entryOf(after, k).equals(entryOf(L.table, k))), `${where}: another entry changed`);
    if (result === 0) {
      seen.valid += 1;
      const entry = entryOf(after, L.slot);
      check('post: valid: the entry holds the path, in-use 1, stamp = the frame counter + 1', cstr(entry) === L.path && entry.readInt32LE(0x3f8) === 1 && entry.readBigUInt64LE(0x3f0) === BigInt(counter) + 1n, `${where}: ${cstr(entry)} u ${entry.readInt32LE(0x3f8)} stamp ${entry.readBigUInt64LE(0x3f0)} counter ${counter}`);
      check('post: valid: the slot\'s flag is 1 and only it changed', flagsAfter[L.slot] === 1 && [...Array(ENTRIES).keys()].filter(others).every((k) => flagsAfter[k] === freed.flags[k]), where);
      check('post: valid: the shape word and the total stay as the parser left them', countsAfter.equals(need(L.events.parsed, COUNTS, COUNTS_SIZE)), where);
    } else {
      seen.invalid += 1;
      check('post: invalid: the entry is cleared (1024 zero bytes), the flag stays 0', entryOf(after, L.slot).every((b) => b === 0) && flagsAfter.equals(freed.flags), `${where}`);
      check('post: invalid: the shape word is 0 and the total as after the free', countsAfter.readInt32LE(4 + 4 * L.slot) === 0 && countsAfter.readInt32LE(0) === freed.counts.readInt32LE(0), where);
    }
    L.result = result;
    L.flagsAfter = flagsAfter;
  }

  // ---- the error picture: a result of -4 loads OSDPIC11 into the same table ----
  const osdModelled = [];
  for (const o of osdLoads) {
    const a = o.events.osdAlloc, al = o.events.osdAllocated, end = o.events.osdEnd;
    if (!a || !al || !end) { seen.skipped.push(`frame ${o.enter.frame}: a picture load the capture ends inside`); continue; }
    seen.osd += 1;
    const index = o.enter.gpr[4] | 0;
    const name = `OSDPIC${index}`;
    const where = `frame ${o.enter.frame} ${name}`;
    check('picture: the name is "OSDPIC%d"', cstr(need(a, a.gpr[4], 0x20)) === name, `${where}: ${cstr(need(a, a.gpr[4], 0x20))}`);
    const table = Buffer.from(need(a, TABLE, ENTRY * ENTRIES));
    const want = allocate(table, name);
    const slot = al.gpr[2] | 0, hit = word(al, al.gpr[29]) !== 0;
    check('picture: same allocator, same slot', slot === want.slot && hit === want.hit, `${where}: console ${slot}/${hit}, model ${want.slot}/${want.hit}`);
    for (const [wrongName, rule] of Object.entries(WRONG)) control(`alloc rule "${wrongName}" gives another slot (pictures)`, rule(table, name) !== slot);
    const info = need(end, end.gpr[16], 0x20);
    check('picture: iconinfo+0x10 = the slot, +0xC = the index, +8 = 0, result 0 or -1', info.readInt32LE(0x10) === slot && info.readInt32LE(0xc) === index && info.readInt32LE(8) === 0 && [0, -1].includes(end.gpr[2] | 0), `${where}`);
    const after = need(end, TABLE, ENTRY * ENTRIES);
    const counter = Number(need(end, COUNTER, 8).readBigUInt64LE(0));
    const entry = entryOf(after, slot);
    if ((end.gpr[2] | 0) === 0) {
      if (hit) seen.osdHits += 1;
      check('picture: loaded or hit: the entry holds the name, in-use 1, stamp = the counter + 1, the flag is 1', cstr(entry) === name && entry.readInt32LE(0x3f8) === 1 && entry.readBigUInt64LE(0x3f0) === BigInt(counter) + 1n && need(end, FLAGS, ENTRIES)[slot] === 1, `${where}: ${cstr(entry)} u ${entry.readInt32LE(0x3f8)}`);
    } else check('picture: failed: the entry is cleared', entry.every((b) => b === 0), where);
    check('picture: the other entries are unchanged', [...Array(ENTRIES).keys()].filter((k) => k !== slot).every((k) => entryOf(after, k).equals(entryOf(table, k))), where);
    (infoSlots.get(o.infoPtr) ?? infoSlots.set(o.infoPtr, []).get(o.infoPtr)).push({ frame: o.enter.frame, slot });
    osdModelled.push(o);
  }
  // A request that fails (a result of -4, or an icon.sys that does not parse) ends in the picture 11.
  for (const request of requests) {
    const r = request.rec;
    const dir = cstr(need(r, r.gpr[5], 0x100)).replace(/^\//, '');
    const sys = card.fileOf(dir, 'icon.sys');
    const type = r.gpr[8] | 0, mode = r.gpr[9] >>> 0;
    const where = `frame ${r.frame} ${dir}`;
    const L = request.load;
    let failed;
    if (L) {
      if (L.result === undefined) continue;
      failed = L.result === -4;
    } else if ([1, 3, 5, 7].includes(type) || (mode & 0x1000)) {
      seen.skipped.push(`${where}: the type and 0x1000 routes end in the picture by another path (not followed)`);
      continue;
    } else failed = sys === null || sysResult(sys) === -4;
    const pictures = request.osds.filter((o) => o.events.osdEnd);
    if (failed) check('error: a failed request loads exactly one picture, OSDPIC11', pictures.length === 1 && (pictures[0].enter.gpr[4] | 0) === 11, `${where}: ${pictures.map((o) => o.enter.gpr[4] | 0).join()}`);
    else check('error: a request that loaded the icon loads no picture', pictures.length === 0, where);
  }

  // ---- 0x0025AB58 ----
  for (const t of tags) {
    if (!t.out) continue;
    seen.tags += 1;
    const slot = t.in.gpr[4] | 0, flag = t.in.gpr[5] | 0;
    const before = need(t.in, TABLE, ENTRY * ENTRIES), after = need(t.out, TABLE, ENTRY * ENTRIES);
    const counter = Number(need(t.in, COUNTER, 8).readBigUInt64LE(0));
    const e = Buffer.from(entryOf(before, slot));
    e.writeInt32LE(flag, 0x3f8);
    if (flag !== 0) e.writeBigUInt64LE(BigInt(counter) + 1n, 0x3f0);
    const where = `frame ${t.in.frame} slot ${slot}`;
    check('tag: 0x0025AB58 sets in-use = a1 and, when a1 is not 0, the stamp = the frame counter + 1', entryOf(after, slot).equals(e), `${where}: ${entryOf(after, slot).subarray(0x3f0).toString('hex')} vs ${e.subarray(0x3f0).toString('hex')}`);
    check('tag: no other entry changes', [...Array(ENTRIES).keys()].filter((k) => k !== slot).every((k) => entryOf(after, k).equals(entryOf(before, k))), where);
    control('tag: a1 = 0 and a1 = 1 both occur', flag === 0);
  }

  // ---- the record: item+0x684 is the slot ----
  for (const { name, rec } of events) {
    if (name !== 'setup') continue;
    const record = need(rec, rec.gpr[16], 0x6a0);
    const info = rec.gpr[16] + 0x140;
    const given = (infoSlots.get(info >>> 0) ?? []).filter((x) => x.frame <= rec.frame).at(-1)?.slot;
    if (given === undefined) { seen.skipped.push(`setup of ${hex(rec.gpr[16])}: no load or picture in the capture gave it a slot`); continue; }
    seen.setups += 1;
    const where = `frame ${rec.frame} record ${hex(rec.gpr[16])}`;
    check('record: item+0x684 = iconinfo+0x10 = the slot the last load or picture gave it', record.readInt32LE(0x684) === record.readInt32LE(0x150) && record.readInt32LE(0x684) === given, `${where}: ${record.readInt32LE(0x684)} / ${record.readInt32LE(0x150)} / ${given}`);
    check('record: item+0x680 = 0 for kind 18, else 1', record.readInt32LE(0x680) === (record.readInt32LE(0xb0) === 0x12 ? 0 : 1), where);
  }

  // ---- the draw: only a loaded slot is drawn ----
  for (const { name, rec } of events) {
    if (name !== 'draw') continue;
    seen.draws += 1;
    const slot = rec.gpr[4] >>> 0;
    check('draw: 0x002567D0 is given a slot below 44', slot < ENTRIES, `slot ${slot}`);
  }

  // ---- 0x00257788 (page setup 0x002554B8): 0x0025AFE8 clears the in-use word of every entry of both tables ----
  for (const c of clears) {
    if (!c.out) continue;
    seen.clears += 1;
    const before = need(c.in, TABLE, ENTRY * ENTRIES), after = need(c.out, TABLE, ENTRY * ENTRIES);
    const want = Buffer.from(before);
    for (let k = 0; k < ENTRIES; k++) want.writeInt32LE(0, (k << 10) + 0x3f8);
    check('page setup: 0x0025AFE8 clears the in-use word of the 44 entries and nothing else', after.equals(want), `frame ${c.in.frame}: the table differs`);
    check('page setup: and of the 44 entries of the device table', Array.from({ length: ENTRIES }, (_, k) => word(c.out, DEVICES + DEVICE_STEP * k + 0x3f8)).every((w) => w === 0), `frame ${c.in.frame}`);
    control('page setup: some in-use word was set before the clear', Array.from({ length: ENTRIES }, (_, k) => entryOf(before, k).readInt32LE(0x3f8)).some((w) => w !== 0));
  }

  // ---- the exit ----
  for (const x of exits) {
    if (!x.exited || !x.cleared) { seen.skipped.push('an exit the capture ends inside'); continue; }
    seen.exits += 1;
    let flags = Buffer.from(need(x.exit, FLAGS, ENTRIES)), counts = Buffer.from(need(x.exit, COUNTS, COUNTS_SIZE));
    for (let k = 0; k < ENTRIES; k++) ({ flags, counts } = freeSlot(flags, counts, k));
    check('exit: 0x00256788 for each slot: every flag 0, the shape words and the total as the free leaves them', need(x.exited, FLAGS, ENTRIES).equals(flags) && need(x.exited, COUNTS, COUNTS_SIZE).equals(counts), 'flags/counts after the loop differ');
    check('exit: every slot loaded before has its shape word 0 and the total is 0 (nothing left over)', counts.readInt32LE(0) === 0 && !flags.some((f) => f !== 0), 'a slot is still loaded');
    check('exit: 0x0025AC70 clears the table (every entry zero, in-use words too)', need(x.cleared, TABLE, ENTRY * ENTRIES).every((b) => b === 0), 'the table is not zero');
    const before = need(x.exit, TABLE, ENTRY * ENTRIES);
    control('exit: the table held entries before it was cleared', before.some((b) => b !== 0));
  }
  return { trace, writes };
}

if (process.argv[1] && process.argv[1].endsWith('verify_browser_save_icon_load.mjs')) {
  const files = process.argv.slice(2);
  if (BUILD !== 'hdd') { console.log(`build: ${BUILD_NAME}`); console.log('verdict: PARTIAL ROM 2.30 has no path table; run CLOCK_BUILD=hdd'); process.exit(3); }
  for (const file of files) {
    try { verify(file); } catch (error) { console.log(`verdict: PARTIAL ${error.message}`); process.exit(3); }
  }
  console.log(`build: ${BUILD_NAME}`);
  console.log(`requests ${seen.requests}, loads ${seen.loads} (hits ${seen.hits}, misses ${seen.misses}; valid ${seen.valid}, invalid ${seen.invalid}), pictures ${seen.osd} (hits ${seen.osdHits}), 0x25AB58 calls ${seen.tags}, page-setup clears ${seen.clears}, records ${seen.setups}, draws ${seen.draws}, exits ${seen.exits}, packets compared ${seen.packets}`);
  let equalAll = true, compared = 0;
  for (const [name, v] of Object.entries(tally)) {
    console.log(`  ${name}: ${v.equal} of ${v.total}`);
    if (v.equal !== v.total) equalAll = false;
    compared += v.total;
  }
  for (const [name, v] of Object.entries(seen.controls)) console.log(`  control ${name}: ${v.differ} of ${v.total}`);
  for (const line of problems) console.log(`  PROBLEM ${line}`);
  for (const line of [...new Set(seen.skipped)].slice(0, 8)) console.log(`  not compared: ${line}`);
  const ok = equalAll && compared > 0 && seen.loads > 0 && seen.setups > 0 && problems.length === 0;
  console.log(`verdict: ${ok ? `FOUND ${compared} values equal in ${seen.loads} loads` : 'PARTIAL'}`);
  process.exit(ok ? 0 : 3);
}
