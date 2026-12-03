// The Browser's save detail page (HDD OSD 1.10U): what the master draw's title and guide functions put on the
// screen while the page is open (view mode word 0x3706F8 == 2, page counter 0x370730), recomputed call by call from
// the words each function reads and compared with what the console called.
//   0x250DA0  left title (browser_cdplayer_player): the record's name shortened by 0x2433C8 and drawn by 0x24D630
//             while the counter is under 16 (PAL 13); the device's free-space line; the memory card's lines (device 10)
//   0x257370  right title: the record's two strings, right-aligned by 0x24D740 / 0x24D7A8, alpha from the counter
//   0x251DA0  guide ramp (called from 0x253488 after the counter step): the slot counters 0x4DA340 and steps 0x4DA350
//   0x2524D0  button guide: per slot with a counter, the label (get_lang_string) at x from the table 0x2BD2E0
//   calls checked: Font_SetColor via 0x2128C8 (style, alpha), Font_SetRatio 0x2127B8, measure 0x213EE8 (string, its
//   result), Font_PutsPackets 0x213BA8 (string, pen and text area of the font state 0x3979B0), each with its return address
// The text primitives are facts/text.md's; the page's words are facts/browser-detail.md's.
// CLOCK_BUILD=hdd node verify_browser_detail_chrome.mjs <trace.jsonl>...
import fs from 'node:fs';
import { readTraceFor, probesOf, f, mul, toInt, asFloat, dataPath } from '../lib/index.mjs';
import { pick, range, pc } from './builds.mjs';
import { elfImage, languageOf, languageTable, langPointer } from '../model/clock_text.mjs';

const OWN = 0x3979b0;
const WORDS = [[0x370430, 0x50], [0x3705f0, 0x210], [0x1f0cb4, 8], [0x371818, 4]];
const probe = (name, address, regions = []) => [name, { pc: pc(address), ranges: regions.map((r) => (typeof r === 'string' ? r : range(r[0], r[1]))) }, regions];
const SPEC = pick({
  hdd: [
    probe('ramp', 0x251da0, [[0x370430, 0x50], [0x3705f0, 0x210], [0x4da340, 0x20], [0x310ce8, 8]]),
    probe('rampStep', 0x251dd0),
    probe('callEnable', 0x251c10),
    probe('callDisable', 0x251ca8),
    probe('callBoth', 0x251c40),
    probe('callReset', 0x251cf8),
    probe('title', 0x250da0, [...WORDS, [0x2bd420, 0x700], [0x2bc188, 0xa60], [0x370970, 8]]),
    probe('titleEnd', 0x2516e4),
    probe('right', 0x257370, [...WORDS, [0x370830, 0x20]]),
    probe('rightRecord', 0x2573b8, ['s2:0x6a0']),
    probe('rightEnd', 0x25761c),
    probe('guide', 0x2524d0, [...WORDS, [0x4da340, 0x10], [0x2bd2e0, 0x80], [0x370b9c, 4], [0x2bc9d0, 4], [0x310ce8, 8]]),
    probe('guideMode', 0x252594),
    probe('vidmode', 0x252574),
    probe('slotType', 0x252680),
    probe('slot', 0x252754, ['s3:0x40']),
    probe('guideEnd', 0x2527a0),
    probe('color', 0x2128c8),
    probe('ratio', 0x2127b8),
    probe('measure', 0x213ee8, ['a0:0x100']),
    probe('measured', 0x213f4c),
    probe('puts', 0x213ba8, ['a0:0x100', range(OWN, 0x160)]),
  ],
  rom: [],
});
export const PROBES = SPEC.map(([, p]) => p);
const NAMES = SPEC.map(([name]) => name);
const REGIONS = new Map(SPEC.map(([name, , regions]) => [name, regions]));

const ELLIPSIS = '…';
const utf8 = (text) => Buffer.from(text, 'utf8').toString('latin1');
const half = (n) => Math.trunc(n / 2);
const cstr = (bytes, at = 0) => { const end = bytes.indexOf(0, at); return bytes.subarray(at, end < 0 ? bytes.length : end).toString('latin1'); };
const sprintf = (format, args) => { let k = 0; return format.replace(/%(0?)(\d*)d/g, (_, zero, width) => String(args[k++]).padStart(Number(width || 0), zero ? '0' : ' ')); };
const hex = (n) => `0x${(n >>> 0).toString(16)}`;

// ---- the rules ----

// 0x250E80..0x250F68, view mode 2: the alpha of the first colour call of the left title. Below the base (15, PAL 12)
// it falls as 127 * (base - c) / base; above it, unless the page is a device list or error (0x370460 == 1, 0x370454 == 1
// or 0xC), it rises as 127 * (c - base) / base.
export function titleAlpha({ count, pal, falling }) {
  const base = pal ? 12 : 15;
  if (count <= base) return Math.trunc((127 * (base - count)) / base);
  return falling ? 0 : Math.trunc((127 * (count - base)) / base);
}

// 0x25119C..0x2512C8, view mode 2: the free-space line's alpha, 127 * (base - c) / base while that is not negative.
export function lineAlpha({ count, pal }) {
  const base = pal ? 12 : 15;
  const alpha = Math.trunc((127 * (base - count)) / base);
  return alpha >= 0 ? alpha : 0;
}

// 0x251410..0x251584, view mode 2, device 10: the memory card lines' alpha, falling to 0 at 10 (PAL 8) and rising from
// 20 (PAL 16) to 127.
export function cardAlpha({ count, pal }) {
  if (pal) {
    if (count < 13) return count <= 8 ? Math.trunc((127 * (8 - count)) / 8) : 0;
    const alpha = Math.trunc((127 * (count - 16)) / 9);
    return alpha >= 0 ? alpha : 0;
  }
  if (count < 16) {
    const alpha = Math.trunc((127 * (10 - count)) / 10);
    return alpha >= 0 ? alpha : 0;
  }
  const alpha = Math.trunc((127 * (count - 20)) / 10);
  return alpha >= 0 ? alpha : 0;
}

// 0x2573D0..0x25752C, view mode 2: the right title's alpha, 128 * (base - c) / base while that is not negative.
export function rightAlpha({ count, pal }) {
  const base = pal ? 12 : 15;
  const alpha = Math.trunc((128 * (base - count)) / base);
  return alpha >= 0 ? alpha : 0;
}

// 0x264538: 0x263A78 (0x310CE8 != 5) answers 1; else 1 while 0x310CEC is positive, which it counts down.
export function stepDoubled({ gate, left }) {
  if (gate !== 5) return { doubled: true, left };
  if (left > 0) return { doubled: true, left: left - 1 };
  return { doubled: false, left };
}

// 0x24DFA8.
export const clamp = (value, low, high) => (value < low ? low : high < value ? high : value);

// 0x251DA0: the calls the ramp makes in view mode 0 or 2 (0x370460 != 1), as [kind, slot, return address].
export function rampCalls({ mode, count, pal, hold, state }) {
  if (mode === 1 || mode === 3) return null;
  if (hold !== 0) return [['callDisable', 2, 0x2536a0]];
  if (count !== (pal ? 25 : 30) || state !== -1) return [];
  return [['callBoth', 2, 0x25234c], ['callEnable', 2, 0x251c5c], ['callEnable', 1, 0x25234c], ['callDisable', 3, 0x2536a0]];
}

// 0x2433C8(out, text, width, count): the text cut to the width with an ellipsis; yields its measures.
function* shorten(source, width, count, mark) {
  const fits = yield { measure: utf8(ELLIPSIS), ra: 0x243444 };
  let header = ELLIPSIS;
  const room = width - fits;
  if (room < 0) mark('no room for the ellipsis');
  if (room >= 0) {
    header = '';
    let skip = 0;
    let left = count - 1;
    let kept = 0;
    for (const c of source) {
      header += c;
      if (left === 0) { mark('cut by the count'); header = header.slice(0, kept) + ELLIPSIS; break; }
      if (skip !== 0) { mark('characters skipped without a measure'); skip -= 1; kept = header.length; }
      else {
        const w = yield { measure: utf8(header), ra: 0x24348c };
        if (room < w) { if (width < w) { mark('cut by the width'); header = header.slice(0, kept) + ELLIPSIS; break; } }
        else { skip = (room - w) >> 5; kept = header.length; }
      }
      left -= 1;
    }
  }
  return header;
}

// 0x253FA0: the free-space text of a device, from the id and the kilobytes.
export function freeText(string, kb) {
  if (kb < 10000) return kb < 1000 ? sprintf(string(46), [kb]) : sprintf(string(47), [Math.trunc(kb / 1000), kb % 1000]);
  const m = (kb + 1023) >> 10;
  return m < 1000 ? sprintf(string(448), [m]) : sprintf(string(449), [Math.trunc(m / 1000), m % 1000]);
}

export function verify(files, { perturb = false } = {}) {
  const failures = [];
  const counts = {};
  const note = (key, n = 1) => { counts[key] = (counts[key] ?? 0) + n; };
  const fail = (section, text) => { note(`${section}.different`); failures.push(`${section}: ${text}`); };
  const image = elfImage(fs.readFileSync(dataPath('dumps/hddosd-host/hddosd.elf')));
  const bitsAt = (address) => image.word(address) >>> 0;
  const scaled = (pal, y, address) => (pal ? toInt(mul(f(y), asFloat(image.word(address)))) : y);
  const ONE = 0x3f800000;

  for (const file of files) {
    const trace = readTraceFor(file, PROBES);
    if (!trace.complete) throw new Error(`${file}: ${trace.reason}`);
    const groups = probesOf(trace, PROBES);
    const name = new Map();
    groups.forEach((g, i) => g.forEach((r) => name.set(r, NAMES[i])));
    const events = trace.probes.filter((r) => name.has(r) && !r.preroll).map((r) => ({ n: name.get(r), r }));
    const memory = (e) => {
      const regions = REGIONS.get(e.n);
      return (address, length) => {
        for (let k = 0; k < regions.length; k++) {
          const region = regions[k];
          if (typeof region === 'string') continue;
          if (address >= region[0] && address + length <= region[0] + region[1]) return e.r.mem[k].bytes.subarray(address - region[0], address - region[0] + length);
        }
        throw new Error(`0x${address.toString(16)} is not probed at ${e.n}`);
      };
    };
    const wordAt = (mem) => (address) => mem(address, 4).readInt32LE(0);
    const section = (from, to) => {
      const out = [];
      events.forEach((e, i) => {
        if (e.n !== from) return;
        const end = events.findIndex((x, k) => k > i && x.n === to);
        if (end < 0) return;
        out.push({ entry: e, at: i, calls: events.slice(i + 1, end) });
      });
      return out;
    };

    // One model against the calls of one function: every call in order, then nothing more.
    const same = (op, e) => {
      const r = e.r;
      if (op.color) return e.n === 'color' && (r.gpr[4] | 0) === op.color[0] && (r.gpr[5] | 0) === op.color[1] && (r.gpr[31] >>> 0) === op.ra ? null : `${e.n} colour (${r.gpr[4] | 0}, ${r.gpr[5] | 0}) from ${hex(r.gpr[31])}, wanted ${op.color} from ${hex(op.ra)}`;
      if (op.ratio !== undefined) return e.n === 'ratio' && (r.fpr[12] >>> 0) === op.ratio && (r.gpr[31] >>> 0) === op.ra ? null : `${e.n} ratio ${hex(r.fpr[12])} from ${hex(r.gpr[31])}, wanted ${hex(op.ratio)} from ${hex(op.ra)}`;
      if (op.measure !== undefined) return e.n === 'measure' && cstr(r.mem[0].bytes) === op.measure && (r.gpr[31] >>> 0) === op.ra ? null : `${e.n} ${JSON.stringify(e.n === 'measure' ? cstr(r.mem[0].bytes) : '')} from ${hex(r.gpr[31])}, wanted a measure of ${JSON.stringify(op.measure)} from ${hex(op.ra)}`;
      if (op.puts !== undefined) {
        const own = e.n === 'puts' ? r.mem[1].bytes : null;
        const got = own ? [cstr(r.mem[0].bytes), [own.readFloatLE(0x30), own.readFloatLE(0x34)], [own.readInt32LE(0x14), own.readInt32LE(0x18)], r.gpr[31] >>> 0] : null;
        return got && got[0] === op.puts && got[1].join() === op.pen.join() && got[2].join() === op.area.join() && got[3] === op.ra ? null : `${e.n} ${got ? JSON.stringify(got[0]) : ''} pen ${got ? got[1] : ''} area ${got ? got[2] : ''} from ${got ? hex(got[3]) : ''}, wanted ${JSON.stringify(op.puts)} pen ${op.pen} area ${op.area} from ${hex(op.ra)}`;
      }
      if (op.event) return e.n === op.event ? null : `${e.n}, wanted ${op.event}`;
      if (op.slot) {
        const got = [r.gpr[20] | 0, r.gpr[18] | 0, r.gpr[16] | 0, r.gpr[19] >>> 0];
        return e.n === 'slot' && got.join() === op.slot.join() ? null : `${e.n} slot (${got.map(hex)}), wanted (${op.slot.map(hex)})`;
      }
      return 'unknown op';
    };
    const consume = (gen, calls) => {
      let at = 0;
      let step = gen.next();
      while (!step.done) {
        const op = step.value;
        const e = calls[at++];
        if (!e) return { bad: `the console made no call where the model has ${JSON.stringify(op)}` };
        const bad = same(op, e);
        if (bad) return { bad };
        if (op.measure !== undefined) {
          const result = calls[at++];
          if (!result || result.n !== 'measured') return { bad: `the measure of ${JSON.stringify(op.measure)} has no result` };
          step = gen.next(result.r.gpr[2] | 0);
        } else if (op.event) step = gen.next(op.event === 'slotType' ? e.r.gpr[4] | 0 : e.r.gpr[2] | 0);
        else step = gen.next();
      }
      if (at < calls.length) return { bad: `${calls.length - at} calls after the model's last, the first ${calls[at].n}` };
      if (step.value && step.value.bad) return { bad: step.value.bad };
      return { uncovered: step.value };
    };
    const calls = (e) => e.calls.filter((x) => ['color', 'ratio', 'measure', 'measured', 'puts', 'vidmode', 'guideMode', 'slotType', 'slot'].includes(x.n));
    const stringsOf = (w) => {
      const table = languageTable(image, languageOf(w(0x371818) >>> 0));
      return { pointer: (id) => langPointer(image, table, id), string: (id) => image.string(langPointer(image, table, id)).toString('latin1') };
    };
    // get_lang_string (0x2081B8) swaps ids 0x56 and 0x55 when get_vidmode_with_fallback is not 0.
    const swapped = (id, vidmode) => (!vidmode ? id : id === 0x56 ? 0x55 : id === 0x55 ? 0x56 : id);

    // ---- the guide ramp ----
    const ramps = events.filter((e) => e.n === 'ramp');
    ramps.forEach((entry, k) => {
      const at = events.indexOf(entry);
      const next = ramps[k + 1];
      const until = next ? events.indexOf(next) : events.length;
      const between = events.slice(at + 1, until);
      const mem = memory(entry);
      const w = wordAt(mem);
      const mode = w(0x3706f8);
      const count = w(0x370730) + (perturb ? 1 : 0);
      const pal = w(0x3706b0) !== 0;
      const counters = [0, 4, 8, 12].map((o) => w(0x4da340 + o));
      const steps = [0, 4, 8, 12].map((o) => w(0x4da350 + o));
      const stepEvents = between.filter((x) => x.n === 'rampStep').slice(0, 4);
      const gate = w(0x310ce8);
      let left = w(0x310cec);
      const doubled = [0, 1, 2, 3].map(() => { const d = stepDoubled({ gate, left }); left = d.left; return d.doubled; });
      if (stepEvents.length === 4) {
        const same4 = stepEvents.every((x, i) => (x.r.gpr[2] | 0) === (doubled[i] ? 1 : 0));
        note('ramp.multiplier');
        if (!same4) fail('ramp', `frame ${entry.r.frame}: 0x264538 answers ${stepEvents.map((x) => x.r.gpr[2] | 0)}, the rule gives ${doubled.map(Number)}`);
        if (doubled.some(Boolean)) note('ramp.doubled');
      }
      const callNames = ['callEnable', 'callDisable', 'callBoth', 'callReset'];
      const calls4 = between.filter((x) => callNames.includes(x.n));
      const mine = [];
      const others = [];
      calls4.forEach((x, i) => {
        const ra = x.r.gpr[31] >>> 0;
        const inner = ra === 0x251c5c && i > 0 && mine.includes(calls4[i - 1]) && calls4[i - 1].n === 'callBoth';
        (x.n !== 'callReset' && ((ra >= 0x251da0 && ra < 0x252394) || ra === 0x2536a0 || inner) ? mine : others).push(x);
      });
      const want = rampCalls({ mode, count, pal, hold: w(0x370604), state: w(0x370440) });
      if (want && w(0x370460) !== 1) {
        const got = mine.map((x) => [x.n, x.r.gpr[4] | 0, x.r.gpr[31] >>> 0]);
        note('ramp.calls');
        if (JSON.stringify(got) !== JSON.stringify(want)) fail('ramp', `frame ${entry.r.frame}: calls ${JSON.stringify(got)}, wanted ${JSON.stringify(want)}`);
        else if (want.length) note(`ramp.calls ${want[0][0]}`);
      } else note(`ramp.calls not modelled: mode ${mode}, 0x370460 ${w(0x370460)}`);
      if (!next || next.r.frame !== entry.r.frame + 1) return;
      const after = wordAt(memory(next));
      const nextCounters = [0, 4, 8, 12].map((o) => after(0x4da340 + o));
      const wantCounters = counters.map((c, i) => clamp(c + steps[i] * (doubled[i] ? 2 : 1), 0, 24));
      note('ramp.counters');
      if (nextCounters.join() !== wantCounters.join()) fail('ramp', `frame ${entry.r.frame}: counters ${counters} step ${steps} -> ${nextCounters}, wanted ${wantCounters}`);
      const wantSteps = [...steps];
      for (const x of calls4) {
        if (x.n === 'callReset') wantSteps.fill(-1);
        else if (x.n !== 'callBoth') wantSteps[x.r.gpr[4] | 0] = x.n === 'callEnable' ? 1 : -1;
      }
      if (others.length > 0) note(`ramp.steps with ${others.map((x) => x.n).join('+')} from other callers`);
      const nextSteps = [0, 4, 8, 12].map((o) => after(0x4da350 + o));
      note('ramp.steps');
      if (nextSteps.join() !== wantSteps.join()) fail('ramp', `frame ${entry.r.frame}: steps ${steps} after calls ${JSON.stringify(calls4.map((x) => [x.n, x.r.gpr[4] | 0, hex(x.r.gpr[31])]))} -> ${nextSteps}, wanted ${wantSteps}`);
    });

    // ---- the left title ----
    for (const sec of section('title', 'titleEnd')) {
      const mem = memory(sec.entry);
      const w = wordAt(mem);
      const mode = w(0x3706f8);
      if (mode !== 2) { note(`title not modelled: mode ${mode}`); continue; }
      const pal = w(0x3706b0) !== 0;
      const count = w(0x370730) + (perturb ? 1 : 0);
      const device = w(0x370740);
      const width = w(0x1f0cb4);
      const { string } = stringsOf(w);
      const page = w(0x370728);
      const record = mem(0x2bd420 + 0x1c0 * page, 0x1c0);
      const name = Buffer.from(cstr(record, 0x12c), 'latin1').toString('utf8');
      const falling = w(0x370460) === 1 || w(0x370454) === 1 || w(0x370454) === 0xc;
      const style = w(0x3706d0) === 2 ? 1 : 0;
      const s1 = device !== 0 ? 0x38 : 0;
      const s2 = w(0x370668) === 1 ? -14 : 0;
      const s4 = w(0x370668) === 2 ? 0 : -13;
      const model = (function* () {
        yield { color: [style, titleAlpha({ count, pal, falling })], ra: style === 1 ? 0x250f80 : 0x250f90 };
        yield { ratio: bitsAt(0x36fe04), ra: 0x250f9c };
        const drawn = count < (pal ? 13 : 16);
        if (drawn) {
          note('title.drawn');
          yield { ratio: bitsAt(0x36fe08), ra: 0x250ff4 };
          const out = utf8(yield* shorten(name, half(width) - (s1 + 0x1c), 0x30, (what) => note(`title.name ${what}`)));
          const areaX = s1 + 24;
          const areaW = half(width) - 4 - areaX;
          for (let i = 3; i < 8; i++) {
            yield { ratio: bitsAt(0x2bd140 + 4 * i), ra: 0x24d43c };
            const fit = yield { measure: out, ra: 0x24d444 };
            if (fit < areaW) break;
          }
          yield { puts: out, pen: [areaX, scaled(pal, 31 + s2, 0x36fda0)], area: [areaX, areaW], ra: 0x251034 };
        }
        if (device >= 1 && device <= 9) {
          note('title.free-space line');
          const index = device < 2 ? 0x108 : device > 11 ? device - 4 : device - 2;
          const shown = w(0x2bb938 + 0xc74 + 4 * index) !== 0;
          const text = shown ? freeText(string, w(0x2bb938 + 0x850 + 4 * index)) : string(45);
          yield { color: [style, lineAlpha({ count, pal })], ra: style === 1 ? 0x2512dc : 0x2512ec };
          yield { ratio: bitsAt(0x36fe14), ra: 0x2512f8 };
          yield { puts: utf8(text), pen: [s1 + 0x18, scaled(pal, s2 + 0x2b, 0x36fd98)], area: [24, width - 48], ra: 0x251374 };
        } else if (device === 10) {
          const first = w(0x370970);
          if (w(0x370974) !== 0 || first > 2) return 'the card lines with a second line or a count above 2';
          note('title.card lines');
          yield { color: [0, cardAlpha({ count, pal })], ra: 0x251598 };
          yield { ratio: bitsAt(0x36fe18), ra: 0x2515a4 };
          const text = first === 0 ? '' : string(first === 1 ? 0x82 : 0x83);
          yield { puts: utf8(text), pen: [24, scaled(pal, 0xad - s4, 0x36fda0)], area: [24, width - 48], ra: 0x251608 };
          const gap = yield { measure: '', ra: 0x25169c };
          const place = yield { measure: '', ra: 0x214128 };
          const x = 24 + half(width - 48) - half(place) + (half(gap) - 0x102);
          yield { puts: '', pen: [x, scaled(pal, 0xa3 - s4, 0x36fdac)], area: [24, width - 48], ra: 0x2516bc };
        }
        yield { ratio: ONE, ra: 0x2516cc };
        return undefined;
      })();
      const result = consume(model, calls(sec));
      note('title');
      if (result.bad) fail('title', `frame ${sec.entry.r.frame}: ${result.bad}`);
      else if (result.uncovered) note(`title not modelled: ${result.uncovered}`);
      else { note('title.compared'); note(`title compared: device ${device}, ${count < (pal ? 13 : 16) ? 'name drawn' : 'name not drawn'}`); }
    }

    // ---- the right title ----
    for (const sec of section('right', 'rightEnd')) {
      const mem = memory(sec.entry);
      const w = wordAt(mem);
      const mode = w(0x3706f8);
      const recordEvent = sec.calls.find((x) => x.n === 'rightRecord');
      note('right title');
      if (!recordEvent) {
        if (mem(0x370761, 1)[0] === 0) fail('right title', `frame ${sec.entry.r.frame}: no record read and the byte 0x370761 is 0`);
        else note('right title.byte 0x370761 set: nothing drawn');
        if (calls(sec).length) fail('right title', `frame ${sec.entry.r.frame}: calls with the byte 0x370761 set`);
        continue;
      }
      const record = recordEvent.r.mem[0].bytes;
      const page = w(0x370728);
      const pointer = (w(0x370838 + 4 * page) + 0x6a0 * w(0x3707c8)) >>> 0;
      if ((recordEvent.r.gpr[18] >>> 0) !== pointer) { fail('right title', `frame ${sec.entry.r.frame}: the record is ${hex(recordEvent.r.gpr[18])}, 0x370838 and 0x3707C8 give ${hex(pointer)}`); continue; }
      const kind = record.readInt32LE(0xb0);
      if (kind === 0x13 || (record.readInt32LE(0x90) & 4) === 0) {
        note(`right title.record ${kind === 0x13 ? 'kind 0x13' : 'flag 4 clear'}: nothing drawn`);
        if (calls(sec).length) fail('right title', `frame ${sec.entry.r.frame}: calls for a record that is not drawn`);
        continue;
      }
      if (mode !== 2) { note(`right title not modelled: mode ${mode}`); continue; }
      const pal = w(0x3706b0) !== 0;
      const count = w(0x370730) + (perturb ? 1 : 0);
      const width = w(0x1f0cb4);
      const s3 = w(0x370668) === 1 ? -14 : 0;
      const cut = (offset) => { const bytes = record.subarray(offset, offset + 0x30); const end = bytes.indexOf(0); return (end < 0 ? bytes : bytes.subarray(0, end)).toString('latin1'); };
      const two = record.readInt32LE(0x128) === 2;
      const at = record.readInt32LE(0x12c);
      if (two && (at < 0 || at > 0x30)) { note('right title not modelled: break outside the first string'); continue; }
      const first = two ? cut(0xbc).slice(0, at) : cut(0xbc);
      const second = two ? cut(0xbc + at) : '';
      const line = kind === 0x11 || kind === 0x12;
      const areaX = half(width) + 8;
      const areaW = width - 24 - areaX;
      const place = (y, text, ra) => ({ puts: text, pen: [0, y], area: [areaX, areaW], ra, text });
      const model = (function* () {
        yield { color: [1, rightAlpha({ count, pal })], ra: 0x2575a4 };
        for (let i = 2; i < 8; i++) {
          yield { ratio: bitsAt(0x2bd140 + 4 * i), ra: 0x24d4cc };
          const a = yield { measure: first, ra: 0x24d4d4 };
          if (a < areaW) {
            const b = yield { measure: second, ra: 0x24d4e8 };
            if (b < areaW) break;
          }
        }
        const scale = line ? 0x36fdb4 : 0x36fda4;
        const measureRa = line ? 0x2140c8 : 0x214018;
        for (const [text, y, ra] of [[first, s3 + 31, line ? 0x24d7e8 : 0x24d780], [second, s3 + 45, line ? 0x2575d4 : 0x2575f0]]) {
          const wide = yield { measure: text, ra: measureRa };
          const op = place(scaled(pal, y, scale), text, ra);
          op.pen = [areaX + areaW - wide, op.pen[1]];
          yield op;
        }
        yield { ratio: ONE, ra: 0x257608 };
        return undefined;
      })();
      const result = consume(model, calls(sec));
      if (result.bad) fail('right title', `frame ${sec.entry.r.frame}: ${result.bad}`);
      else { note('right title.compared'); note(`right title compared: kind ${kind}, ${second === '' ? 'one string' : 'two strings'}`); }
    }

    // ---- the button guide ----
    const guides = section('guide', 'guideEnd');
    guides.forEach((sec) => {
      const mem = memory(sec.entry);
      const w = wordAt(mem);
      const pal = w(0x3706b0) !== 0;
      const width = w(0x1f0cb4);
      const { string, pointer } = stringsOf(w);
      const lang = w(0x3706ac);
      const device = w(0x370740);
      const counters = [0, 4, 8, 12].map((o) => w(0x4da340 + o) + (perturb && o === 4 ? 1 : 0));
      const y = scaled(pal, w(0x370668) === 2 ? 0xb7 : 0xc9, 0x36fd98);
      const gate = w(0x310ce8);
      let left = w(0x310cec);
      const seen = [];
      const xs = [0, 1, 2, 3].map((s2) => w(0x2bd2e0 + 16 * lang + 4 * s2));
      const model = (function* () {
        yield { ratio: bitsAt(0x36fe2c), ra: 0x252530 };
        for (let s4 = 0; s4 < 4; s4++) {
          if (counters[s4] === 0) continue;
          let s2 = s4;
          let vidmode = 0;
          if (s4 === 1 || s4 === 2) {
            vidmode = yield { event: 'vidmode' };
            if (vidmode !== 0) s2 = s4 === 1 ? 2 : 1;
          }
          const d = stepDoubled({ gate, left });
          left = d.left;
          const answer = yield { event: 'guideMode' };
          if ((answer !== 0) !== d.doubled) return { bad: `0x264538 answers ${answer}, the rule gives ${d.doubled}` };
          let id = null;
          let label;
          let x = xs[s2];
          if (d.doubled) id = [0x20c, 0x55, 0x56, 0x20b][s2];
          else if (s4 < 3) id = 0x54 + s2;
          else if (device !== 0) id = 0x1b5;
          else {
            const type = yield { event: 'slotType' };
            const option = w(0x2bc9d0);
            if (type === 0xd || type === 0) id = 0x1b5;
            else if ((type === 5 && option === 0x6b) || (type === 6 && option === 0x6d)) id = 0x54;
          }
          let text;
          if (id === null) {
            label = w(0x370b9c) >>> 0;
            const shown = calls(sec).find((x) => x.n === 'slot' && (x.r.gpr[20] | 0) === s4);
            text = shown ? cstr(shown.r.mem[0].bytes) : '';
            seen.push('guide.slot 3: the cached label (0x370B9C), its text read from the string it points to');
          } else {
            label = pointer(swapped(id, vidmode));
            text = image.string(label).toString('latin1');
          }
          if (s2 === 3) {
            const wide = yield { measure: text, ra: d.doubled ? 0x25261c : 0x2526e4 };
            x = width - wide - 0x34;
          }
          const alpha = counters[s4] > 15 ? 0x80 : counters[s4] * 8;
          yield { color: [0, alpha], ra: 0x25272c };
          yield { puts: text, pen: [x + 0x1c, y], area: [24, width - 48], ra: 0x252754 };
          yield { slot: [s4, s2, alpha, label] };
          seen.push(`guide.slot ${s4}: ${JSON.stringify(text)} with picture ${s2}${d.doubled ? ', 0x264538 not 0' : ''}`);
        }
        return undefined;
      })();
      const result = consume(model, calls(sec));
      note('guide');
      const tail = events[events.indexOf(events.find((e, i) => i > sec.at && e.n === 'guideEnd')) + 1];
      const tailOk = tail && tail.n === 'ratio' && (tail.r.fpr[12] >>> 0) === ONE && (tail.r.gpr[31] >>> 0) === 0x25398c;
      if (result.bad) fail('guide', `frame ${sec.entry.r.frame}: ${result.bad}`);
      else if (!tailOk) fail('guide', `frame ${sec.entry.r.frame}: the guide does not end with the ratio 1.0`);
      else if (result.uncovered) note(`guide not modelled: ${result.uncovered}`);
      else { note('guide.compared'); note(`guide compared: ${counters.filter((c) => c !== 0).length} slots, mode ${w(0x3706f8)}`); seen.forEach((key) => note(key)); }
    });
  }
  return { failures, counts };
}

if (process.argv[2] && process.argv[1].endsWith('verify_browser_detail_chrome.mjs')) {
  const files = process.argv.slice(2).filter((a) => !a.startsWith('--'));
  const { failures, counts } = verify(files);
  const control = verify(files, { perturb: true });
  for (const [key, n] of Object.entries(counts)) console.log(`${key}: ${n}`);
  for (const failure of failures.slice(0, 40)) console.log(`DIFFERENT ${failure}`);
  const controlBad = Object.entries(control.counts).filter(([key]) => key.endsWith('.different')).reduce((a, [, n]) => a + n, 0);
  console.log(`control: the counters + 1 give ${controlBad} differences (must be more than 0)`);
  const wanted = ['ramp.counters', 'ramp.calls', 'title.compared', 'right title.compared', 'guide.compared'];
  const missing = wanted.filter((key) => !counts[key]);
  const ok = failures.length === 0 && missing.length === 0 && controlBad > 0;
  console.log(`verdict: ${ok ? 'FOUND the save detail page title and guide draw' : `PARTIAL ${failures.length} different, nothing compared for: ${missing.join(', ') || '-'}${controlBad > 0 ? '' : ', the control found nothing'}`}`);
}
