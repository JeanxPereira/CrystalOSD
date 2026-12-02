// The Browser's save detail page (HDD OSD 1.10U): what opening it writes, recomputed from the record and the words the
// page reads at the entry of its body, and compared with what the console wrote.
//   0x254778 (called by the grid input 0x254840 at 0x2550C4 on Triangle): body 0x2425E8(*(*(rec+0x134)+0x124), rec,
//            mode, 0), then 0x3706F8 := 2, 0x251CF8, 0x370738 := 1, 0x370730 := 1
//   0x2425E8: the page words from the record (0x370440..0x370490, 0x370B2C..0x370B50); the date of the record's entry
//            (+9 second .. +0xE year) moved by the zone (0x2147E8: func_002149D8, func_00214728,
//            some_sort_of_lut_calc), do_format_date 0x214550, separator 0x370448, do_format_time 0x214640, into
//            0x471B30; the size request 0x2497B8 when rec+0xB8 is -1; the title copy 0x2BA5D0 and its break capped at
//            48; the four background colours rec+0x5C0 to 0x471AF0 (0x24E068); the 0x540 bytes from rec+0x140 to
//            0x2BAD50; the option table 0x2423F0; the timers 0x2BA768 (30, 25 when 0x3706B0); the vectors 0x2BA7E0,
//            0x2BA7F0 and 0x2BA800 (0x242560 for modes 0 and 2)
//   0x251CF8: 0x4DA350..0x4DA35C and 0x4DA370..0x4DA37C := -1, the bytes 0x370BA8..0x370BAB and the word 0x370770 := 0
// CLOCK_BUILD=hdd node verify_browser_detail.mjs <trace.jsonl>...
import { readTraceFor, probesOf, pick, range, pc } from '../lib/index.mjs';
import { secondsOf, zoned, dateOf } from '../model/clock_date.mjs';

const REC = 0x828000;
const REC_SIZE = 0x6a0;
const MAX_REC = 20;
const ENT = 0x472900;
const ENT_SIZE = 284;
const MAX_ENT = 28;
const STRINGS = 0x360d00;
const BODY_RETURN = 0x254798;
const LIGHTS = 0x36fc9c;

const SPEC = pick({
  hdd: [
    ['entry', { pc: pc(0x2425e8), ranges: ['a1:0x6a0', range(0x371818, 8), range(0x370740, 4), range(0x2bbd64, 0x20), range(0x370448, 8), range(STRINGS, 0x140), range(0x37086c, 4), range(0x3706b0, 4), range(0x36fd28, 4), range(ENT, ENT_SIZE * MAX_ENT), range(LIGHTS, 0x2c)] }],
    ['body', { pc: pc(BODY_RETURN), ranges: [range(0x370440, 0x58), range(0x370b28, 0x30), range(0x471b30, 0x60), range(0x2ba5d0, 0x80), range(0x471af0, 0x40), range(0x2bad50, 0x540), range(0x2ba738, 0x30), range(0x2ba768, 0x50), range(0x2ba7e0, 0x30), range(0x3705fc, 0x60), ...Array.from({ length: MAX_REC }, (_, i) => range(REC + REC_SIZE * i + 0xb8, 4))] }],
    ['open', { pc: pc(0x2547b4), ranges: [range(0x3706f8, 4), range(0x370738, 4), range(0x370730, 4), range(0x4da350, 0x30), range(0x370ba8, 4), range(0x370770, 4)] }],
  ],
  rom: [],
});
export const PROBES = SPEC.map(([, probe]) => probe);
const NAMES = SPEC.map(([name]) => name);

const hex = (n) => `0x${(n >>> 0).toString(16)}`;
const seq = new WeakMap();
const order = (record) => seq.get(record);
const after = (list, record) => list.find((r) => order(r) > order(record));
const cstr = (bytes, at = 0) => { const end = bytes.indexOf(0, at); return bytes.subarray(at, end < 0 ? bytes.length : end).toString('latin1'); };

// sprintf for the conversions the date and time strings use: %d with a zero flag and a width, %s.
function sprintf(format, args) {
  let k = 0;
  return format.replace(/%(0?)(\d*)([ds%])/g, (_, zero, width, kind) => {
    if (kind === '%') return '%';
    const value = args[k++];
    const text = kind === 's' ? value : String(value);
    return text.padStart(Number(width || 0), zero ? '0' : ' ');
  });
}

// do_format_date 0x214550 and do_format_time 0x214640, from the format strings at 0x360D00 (their addresses read from
// the two functions); a format outside 0..2 (date) or 0..1 (time) returns no string.
const STRING = { dateNone: 0x360d00, dateNoneOther: 0x360d38, yearFirst: 0x360d28, yearLast: 0x360d60, timeNone24: 0x360d70, timeNone12: 0x360db0, time24: 0x360d98, time12: 0x360df0, morning: 0x360e10, afternoon: 0x360e28 };
function formatDate(strings, year, month, day, format) {
  const s = (name) => cstr(strings, STRING[name] - STRINGS);
  if (format === 0) return year < 0 ? s('dateNone') : sprintf(s('yearFirst'), [year, month, day]);
  if (format === 1) return year < 0 ? s('dateNoneOther') : sprintf(s('yearLast'), [month, day, year]);
  if (format === 2) return year < 0 ? s('dateNoneOther') : sprintf(s('yearLast'), [day, month, year]);
  return null;
}
function formatTime(strings, hour, minute, second, format) {
  const s = (name) => cstr(strings, STRING[name] - STRINGS);
  if (format === 0) return hour < 0 ? s('timeNone24') : sprintf(s('time24'), [hour, minute, second]);
  if (format === 1) return hour < 0 ? s('timeNone12') : sprintf(s('time12'), [hour % 12 !== 0 ? hour % 12 : 12, minute, second, s(hour < 12 ? 'morning' : 'afternoon')]);
  return null;
}

// 0x23FAB0: the four background colours and 0x370B44 of a record that keeps no colours of its own.
function fixedColours(mode, kind) {
  const [corners, last, b44] = mode === 2 ? [[20, 40, 50], [20, 40, 50], 112] : kind === 1 || kind === 12 ? [[44, 44, 44], [128, 128, 128], 128] : [[20, 20, 60], [20, 20, 60], 115];
  const b = Buffer.alloc(0x40);
  [corners, corners, last, last].forEach((rgb, i) => [...rgb, 0].forEach((v, k) => b.writeInt32LE(v, 16 * i + 4 * k)));
  return { colours: b, b44 };
}

// 0x23FBE8: the light block of such a record (rec+0x140 + 0x4C0..0x52C) rewritten from the floats at 0x36FC9C..0x36FCC4,
// before the block is copied.
const HALF = 0x3f000000, MINUS_HALF = 0xbf000000, MINUS_ONE = 0xbf800000;
function lightStores(kind, constant) {
  const c = (address) => constant.readUInt32LE(address - LIGHTS);
  if (kind === 1 || kind === 12) {
    return [[0x4d8, HALF], [0x4e8, MINUS_HALF], [0x4f8, c(0x36fca0)], [0x508, c(0x36fc9c)], [0x528, c(0x36fca4)], [0x52c, 0], [0x4c0, HALF], [0x4c4, c(0x36fc9c)], [0x4c8, HALF], [0x4cc, 0],
      [0x4d0, HALF], [0x4d4, MINUS_HALF], [0x4dc, 0], [0x4e0, 0], [0x4e4, 0], [0x4ec, 0], [0x4f0, c(0x36fca0)], [0x4f4, c(0x36fca0)], [0x4fc, 0], [0x500, c(0x36fc9c)], [0x504, c(0x36fc9c)],
      [0x50c, 0], [0x510, 0], [0x514, 0], [0x518, 0], [0x51c, 0], [0x520, c(0x36fca4)], [0x524, c(0x36fca4)]];
  }
  return [[0x4d4, c(0x36fcb4)], [0x4d8, MINUS_ONE], [0x4e4, MINUS_HALF], [0x4f4, c(0x36fcac)], [0x4f8, c(0x36fcb8)], [0x500, c(0x36fcbc)], [0x504, c(0x36fcc0)], [0x508, HALF], [0x514, c(0x36fcb0)],
    [0x518, c(0x36fcc4)], [0x528, c(0x36fca8)], [0x52c, 0], [0x4c0, HALF], [0x4c4, HALF], [0x4c8, HALF], [0x4cc, 0], [0x4d0, 0], [0x4dc, 0], [0x4e0, MINUS_HALF], [0x4e8, HALF], [0x4ec, 0],
    [0x4f0, c(0x36fcac)], [0x4fc, 0], [0x50c, 0], [0x510, c(0x36fcb0)], [0x51c, 0], [0x520, c(0x36fca8)], [0x524, c(0x36fca8)]];
}

/** What 0x2425E8 and 0x254778 write for one record, from the words read at the body's entry. */
export function openDetail(input) {
  const { rec, recAt, device, mode, a3, param, dateWord, sizeGate, deviceTable, separator, strings, word86c, pal, float36fd28, lights, entryOf } = input;
  const r = (at) => rec.readInt32LE(at);
  const kind = r(0xb0);
  const out = { words: new Map(), bytes: new Map(), covered: [] };
  const word = (address, value) => out.words.set(address, value | 0);
  const bytes = (address, buffer) => out.bytes.set(address, buffer);

  word(0x370454, kind);
  word(0x370458, r(0x680));
  word(0x370b30, r(0x688));
  word(0x370b2c, r(0x68c));
  word(0x37046c, r(0x684));
  word(0x370b34, r(0x130));
  word(0x370478, r(0x90));
  word(0x370440, -1);
  word(0x370b38, word86c);
  word(0x370b50, 0);
  word(0x37045c, 0);
  word(0x370474, 0);
  word(0x370450, recAt);
  word(0x370460, mode);
  word(0x37047c, device);

  let date = '';
  let index = null;
  if (((kind - 17) >>> 0) < 2 || kind === 15 || kind === 16 || kind === 14) {
    index = device < 2 ? 264 : device < 12 ? device - 2 : device - 4;
    word(0x370480, index);
    const entryAt = r(0x138) >>> 0;
    const dateFormat = (dateWord & 3) < 3 ? dateWord & 3 : 0;
    const timeFormat = (param >>> 30) & 1;
    let y = -1, mo = 0, d = 0, h = -1, mi = 0, s = 0;
    if (entryAt !== 0 && (index >= 8 || deviceTable[index] === 2 || deviceTable[index] === 6)) {
      const e = entryOf(entryAt);
      if (!e) { out.covered.push(`an entry at ${hex(entryAt)} outside the probed list`); return out; }
      const base = kind === 14 ? 0 : 8;
      y = e.readUInt16LE(base + 6); mo = e[base + 5]; d = e[base + 4]; h = e[base + 3]; mi = e[base + 2]; s = e[base + 1];
      if (h >= 0 && y >= 0) [y, mo, d, h, mi, s] = dateOf(zoned(secondsOf(y, mo, d, h, mi, s), param));
    }
    const dateText = formatDate(strings, y, mo, d, dateFormat);
    const timeText = formatTime(strings, h, mi, s, timeFormat);
    date = dateText + cstr(separator) + timeText;
  }
  bytes(0x471b30, Buffer.from(date + '\0', 'latin1'));

  const size = r(0xb8);
  if (size === -1) {
    if (kind === 13) out.covered.push('the size of kind 13 (0x25BB08)');
    else if (kind === 14) out.recSize = 0;
    else if (((sizeGate - 2) >>> 0) < 8 || sizeGate === 1 || sizeGate > 11) {
      if (index === null) out.covered.push('a size request without a device index');
      else if (index < 8 || (index !== 264 && kind !== 15)) {
        out.job = { 0x8: 2, 0x2c: 9, 0x38: deviceTable[index] | 0, 0x48: recAt + 0x1c0, 0x54: recAt, 0x30: index, byte59: 0 };
        if (index >= 8) out.covered.push(`a size job for device index ${index}`);
      } else {
        out.covered.push(`the size of index ${index}, kind ${kind} (0x2497B8 without a job)`);
      }
    }
  }

  word(0x370484, r(0xb4));
  const titleEnd = rec.indexOf(0, 0xbc);
  bytes(0x2ba5d0, Buffer.concat([rec.subarray(0xbc, titleEnd), Buffer.from([0])]));
  word(0x370b48, r(0x124));
  word(0x370b4c, r(0x12c) > 48 ? 48 : r(0x12c));
  const block = Buffer.from(rec.subarray(0x140, 0x680));
  if (r(0x130) === -1 && (kind === 17 || kind === 15)) {
    bytes(0x471af0, Buffer.from(rec.subarray(0x5c0, 0x600)));
    word(0x370b44, r(0x158));
  } else {
    const { colours, b44 } = fixedColours(mode, kind);
    bytes(0x471af0, colours);
    word(0x370b44, b44);
    for (const [offset, value] of lightStores(kind, lights)) block.writeUInt32LE(value >>> 0, offset);
    out.fixedColours = true;
  }
  bytes(0x2bad50, block);
  if (a3 === 0) word(0x370464, 0);

  const flags = r(0x90);
  let options = null;
  if (mode === 2 && (kind === 13 || (kind !== 0 && kind !== 5 && kind !== 6))) out.covered.push(`mode 2 for kind ${kind}`);
  else if (mode === 2 || kind === 0) out.covered.push(`kind ${kind} in mode ${mode} (0x262260)`);
  else if (kind === 1 || kind === 12) out.covered.push(`kind ${kind} (0x2472A0)`);
  else if (flags & 0x10000) out.covered.push('flags 0x10000 (0x2424B0)');
  else if (kind === 14) out.covered.push('kind 14 (0x2424E0)');
  else {
    options = 5;
    word(0x2ba748, 2);
    word(0x2ba738, 0);
    word(0x2ba73c, 6);
    word(0x2ba740, 7);
    word(0x2ba744, 1);
    out.optionBytes = {
      0x2ba758: flags & 0x80 ? 0 : 1,
      0x2ba75e: flags & 0x80 ? 0 : 1,
      0x2ba75f: ((kind - 17) >>> 0) >= 2 && ((device - 2) >>> 0) >= 8 && kind !== 16 ? 1 : 0,
      0x2ba759: 1,
    };
  }
  if (options === null) return out;
  word(0x370468, options);
  word(0x370490, -1);
  out.timers = Array.from({ length: options }, () => (pal !== 0 ? 25 : 30));

  const vec = (x, y, z, w) => { const b = Buffer.alloc(16); [x, y, z, w].forEach((v, k) => b.writeFloatLE(v, 4 * k)); return b; };
  bytes(0x2ba7e0, vec(0, 0, 0, 1));
  if (mode === 0 || mode === 2) {
    let v = 1;
    if (r(0x680) !== 0) {
      const c = r(0x130);
      if (c === 1 || c === 12) v = 1;
      else if (c === -1 || kind === 14) v = 12;
      else v = c === 8 ? 8 : 4;
    }
    const b = vec(0, v, 112, 1);
    float36fd28.copy(b, 0);
    bytes(0x2ba800, b);
    bytes(0x2ba7f0, b);
  } else {
    let x = -12, y = -10;
    if (r(0x680) !== 0) {
      y = -7;
      if (kind === 0) { x = -16; y = 0; }
      else if (r(0x130) !== -1) y = r(0x130) === 8 ? -7 : -8;
    }
    bytes(0x2ba7f0, vec(x, y, 112, 1));
    bytes(0x2ba800, vec(x, y, 112, 1));
  }
  return out;
}

export function verify(files) {
  const failures = [];
  const counts = {};
  const note = (key, n = 1) => { counts[key] = (counts[key] ?? 0) + n; };
  const check = (section, ok, what) => { note(section); if (!ok) failures.push(`${section}: ${what}`); };
  for (const file of files) {
    const trace = readTraceFor(file, PROBES);
    if (!trace.complete) throw new Error(`${file}: ${trace.reason}`);
    trace.probes.forEach((r, i) => seq.set(r, i));
    const groups = probesOf(trace, PROBES);
    const g = Object.fromEntries(NAMES.map((n, i) => [n, groups[i].filter((r) => !r.preroll)]));

    for (const e of g.entry.filter((r) => (r.gpr[31] >>> 0) === BODY_RETURN)) {
      const body = after(g.body, e);
      const open = body && after(g.open, body);
      if (!body || !open) { check('pair', false, 'a body entry without its return or the end of 0x254778'); continue; }
      const m = e.mem.map((x) => x.bytes);
      const recAt = e.gpr[5] >>> 0;
      const slot = (recAt - REC) / REC_SIZE;
      const list = m[9];
      const input = {
        rec: m[0], recAt, device: e.gpr[4] | 0, mode: e.gpr[6] | 0, a3: e.gpr[7] | 0,
        param: m[1].readUInt32LE(0), dateWord: m[1].readUInt32LE(4), sizeGate: m[2].readInt32LE(0),
        deviceTable: Array.from({ length: 8 }, (_, i) => m[3].readInt32LE(4 * i)), separator: m[4], strings: m[5],
        word86c: m[6].readInt32LE(0), pal: m[7].readInt32LE(0), float36fd28: m[8], lights: m[10],
        entryOf: (at) => (at >= ENT && at + ENT_SIZE <= ENT + ENT_SIZE * MAX_ENT ? list.subarray(at - ENT, at - ENT + ENT_SIZE) : null),
      };
      const want = openDetail(input);
      const label = `record ${slot} (${cstr(m[0], 0xbc).length} title bytes, kind ${m[0].readInt32LE(0xb0)})`;
      for (const what of want.covered) check('covered', false, `${label}: the model does not cover ${what}`);
      note('opened');

      const b = body.mem.map((x) => x.bytes);
      const regions = [[0x370440, b[0]], [0x370b28, b[1]], [0x471b30, b[2]], [0x2ba5d0, b[3]], [0x471af0, b[4]], [0x2bad50, b[5]], [0x2ba738, b[6]], [0x2ba768, b[7]], [0x2ba7e0, b[8]], [0x3705fc, b[9]]];
      const at = (address, length) => {
        const found = regions.find(([base, buf]) => address >= base && address + length <= base + buf.length);
        if (!found) throw new Error(`${hex(address)} is not probed`);
        return found[1].subarray(address - found[0], address - found[0] + length);
      };
      for (const [address, value] of want.words) {
        const section = address >= 0x2ba700 && address < 0x2ba800 ? 'options' : 'words';
        check(section, at(address, 4).readInt32LE(0) === value, `${label}: ${hex(address)} ${at(address, 4).readInt32LE(0)}, wanted ${value}`);
      }
      for (const [address, buffer] of want.bytes) {
        const section = { [0x471b30]: 'date', [0x2ba5d0]: 'title', [0x471af0]: 'colours', [0x2bad50]: 'iconinfo' }[address] ?? 'vectors';
        const got = at(address, buffer.length);
        check(section, got.equals(buffer), `${label}: ${hex(address)} ${JSON.stringify(got.toString('latin1'))}, wanted ${JSON.stringify(buffer.toString('latin1'))}`);
        if (section === 'date') note(`date: ${buffer.toString('latin1').replace(/[^\x20-\x7e]/g, '.')}`);
      }
      if (want.optionBytes) for (const [address, value] of Object.entries(want.optionBytes)) check('options', at(Number(address), 1)[0] === value, `${label}: ${hex(Number(address))} ${at(Number(address), 1)[0]}, wanted ${value}`);
      if (want.timers) want.timers.forEach((value, i) => check('timers', b[7].readBigInt64LE(8 * i) === BigInt(value), `${label}: timer ${i} ${b[7].readBigInt64LE(8 * i)}, wanted ${value}`));
      if (want.fixedColours) note('colours.fixed');
      const size = Number.isInteger(slot) && slot < MAX_REC ? b[10 + slot].readInt32LE(0) : null;
      if (want.job) {
        const job = at(0x3705fc, 0x60);
        for (const [offset, value] of Object.entries(want.job)) {
          if (offset === 'byte59') check('size.job', job[0x59] === value, `${label}: 0x370655 ${job[0x59]}, wanted ${value}`);
          else check('size.job', job.readInt32LE(Number(offset)) === (value | 0), `${label}: 0x3705FC+${hex(Number(offset))} ${job.readInt32LE(Number(offset))}, wanted ${value | 0}`);
        }
        check('size.record', size === -1, `${label}: rec+0xB8 ${size} while its job is only requested`);
      } else if (want.recSize !== undefined) {
        check('size.record', size === want.recSize, `${label}: rec+0xB8 ${size}, wanted ${want.recSize}`);
      } else {
        check('size.record', size === m[0].readInt32LE(0xb8), `${label}: rec+0xB8 ${size}, it was ${m[0].readInt32LE(0xb8)} and no request was due`);
      }

      const o = open.mem.map((x) => x.bytes);
      check('open', o[0].readInt32LE(0) === 2 && o[1].readInt32LE(0) === 1 && o[2].readInt32LE(0) === 1, `${label}: 0x3706F8 ${o[0].readInt32LE(0)}, 0x370738 ${o[1].readInt32LE(0)}, 0x370730 ${o[2].readInt32LE(0)}`);
      const handles = [0, 4, 8, 12, 0x20, 0x24, 0x28, 0x2c].map((k) => o[3].readInt32LE(k));
      check('open.reset', handles.every((x) => x === -1) && o[4].readUInt32LE(0) === 0 && o[5].readInt32LE(0) === 0, `${label}: 0x4DA350 ${handles.join(' ')}, 0x370BA8 ${hex(o[4].readUInt32LE(0))}, 0x370770 ${o[5].readInt32LE(0)}`);
    }
  }
  return { failures, counts };
}

if (process.argv[2] && process.argv[1].endsWith('verify_browser_detail.mjs')) {
  const { failures, counts } = verify(process.argv.slice(2).filter((a) => !a.startsWith('--')));
  for (const [key, n] of Object.entries(counts)) console.log(`${key}: ${n}`);
  for (const failure of failures.slice(0, 40)) console.log(`DIFFERENT ${failure}`);
  const wanted = ['opened', 'words', 'date', 'title', 'colours', 'iconinfo', 'options', 'timers', 'vectors', 'size.record', 'open', 'open.reset'];
  const missing = wanted.filter((key) => !counts[key]);
  console.log(`verdict: ${failures.length === 0 && missing.length === 0 ? 'FOUND the save detail page opening' : `PARTIAL ${failures.length} different, nothing compared for: ${missing.join(', ') || '-'}`}`);
}
