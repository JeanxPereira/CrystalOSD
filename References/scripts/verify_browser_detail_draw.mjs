// The Browser's save detail page (HDD OSD 1.10U): what its draw puts on the screen besides the 3D icon, recomputed
// call by call from the page's words and compared with what the console called.
//   0x242F38 (view mode 2 of the master draw): the background gradient 0x24F890 with the page's four colours, under
//            the blend 0x24C2F0(3, 1, 0x370730 * 0x370B44 / 30); the shade box 0x24F6E8 while 0x370B50 is not 0;
//            the text 0x2414F8 between the call at 0x2431E8 and its return 0x2431F0
//   0x2414F8: the text alpha from the page counter 0x370730 and 128 - 0x4E7154; 0x241310 -> browser_entry_handler:
//            browser_get_device_info (the page name, the title 0x240C30, the date 0x471B30, the size) and
//            browser_item_entry_menu_handler (the options 0x2BA738, coloured by 0x23FE28)
//   strings: Font_PutsPackets 0x213BA8 with the program's font state 0x3979B0 (size +0x28, pen +0x30, colour +0x40,
//            text area +0x14 and +0x18); placed by 0x214100 (centred), 0x214180 (centred, the title) and 0x213FF8
//            (right-aligned), each measuring the string with 0x213EE8 (its result at 0x213F4C)
// CLOCK_BUILD=hdd node verify_browser_detail_draw.mjs <trace.jsonl>...
import fs from 'node:fs';
import { readTraceFor, probesOf, pick, range, pc, dataPath, f, mul } from '../lib/index.mjs';
import { elfImage, languageOf, languageTable, langPointer } from '../model/clock_text.mjs';

const REC = 0x828000;
const REC_SIZE = 0x6a0;
const MAX_REC = 20;
const OWN = 0x3979b0;

const SPEC = pick({
  hdd: [
    ['draw', { pc: pc(0x242f38), ranges: [range(0x370440, 0x58), range(0x370728, 0x48), range(0x370b28, 0x30), range(0x3706b0, 4), range(0x370668, 4), range(0x4e7154, 4), range(0x370430, 0x18),
      range(0x2ba738, 0x60), range(0x471af0, 0x40), range(0x471b30, 0x60), range(0x2ba5d0, 0x80), range(0x1f0ca4, 0x18), range(0x2bd420, 0x700), range(0x2bd140, 0x20), range(0x36fcd4, 0xc),
      range(0x371818, 8), ...Array.from({ length: MAX_REC }, (_, i) => range(REC + REC_SIZE * i + 0xb8, 4)), range(0x310ce8, 4)] }],
    ['text', { pc: pc(0x2431e8), ranges: [] }],
    ['textEnd', { pc: pc(0x2431f0), ranges: [] }],
    ['blend', { pc: pc(0x24c2f0), ranges: [] }],
    ['gradient', { pc: pc(0x24f890), ranges: [] }],
    ['box', { pc: pc(0x24f6e8), ranges: [] }],
    ['color', { pc: pc(0x212870), ranges: [] }],
    ['ratio', { pc: pc(0x2127b8), ranges: [] }],
    ['measure', { pc: pc(0x213ee8), ranges: ['a0:0x100', range(OWN, 0x160)] }],
    ['measured', { pc: pc(0x213f4c), ranges: [] }],
    ['centre', { pc: pc(0x214100), ranges: [] }],
    ['line', { pc: pc(0x214180), ranges: [] }],
    ['right', { pc: pc(0x213ff8), ranges: [] }],
    ['puts', { pc: pc(0x213ba8), ranges: ['a0:0x100', range(OWN, 0x160)] }],
  ],
  rom: [],
});
export const PROBES = SPEC.map(([, probe]) => probe);
const NAMES = SPEC.map(([name]) => name);

const ELLIPSIS = '…';
const RA = { blend: 0x242fe4, gradient: 0x24302c, box: 0x2430e4 };
const OPTION_IDS = new Map([[0, 23], [1, 24], [2, 411], [3, 391], [4, 419], [6, 371], [7, 382], [8, 356]]);
const sprintf = (format, args) => { let k = 0; return format.replace(/%(0?)(\d*)d/g, (_, zero, width) => String(args[k++]).padStart(Number(width || 0), zero ? '0' : ' ')); };
const cstr = (bytes, at = 0) => { const end = bytes.indexOf(0, at); return bytes.subarray(at, end < 0 ? bytes.length : end).toString('latin1'); };
const utf8 = (text) => Buffer.from(text, 'utf8').toString('latin1');
const half = (n) => Math.trunc(n / 2);
const floatOf = (word) => new Float32Array(new Uint32Array([word >>> 0]).buffer)[0];
const bitsOf = (x) => { const b = Buffer.alloc(4); b.writeFloatLE(x); return b.readUInt32LE(0); };

// browser_human_readable_size_str 0x2403E8: the size in KB as the page shows it.
export function sizeText(string, n) {
  if (n === -1) return string(60);
  if (n < 0) return string(61);
  if (n < 10000) return n < 1000 ? sprintf(string(64), [n]) : sprintf(string(65), [Math.trunc(n / 1000), n % 1000]);
  const m = (n + 1023) >> 10;
  return m < 1000 ? sprintf(string(453), [m]) : sprintf(string(454), [Math.trunc(m / 1000), m % 1000]);
}

// 0x2414F8 (not leaving): the alpha of the page's text from the page counter and the brightness word 0x4E7154.
export function textAlpha({ count, pal, brightness, gate }) {
  const v5 = count < (pal ? 13 : 16) ? 0 : Math.trunc((255 * (count - (pal ? 12 : 15))) / (pal ? 25 : 30));
  const factor = gate ? mul(f(128 - brightness), 0.0078125) : 1;
  const v11 = Math.trunc(mul(f(v5), factor));
  return v11 >= 129 ? 128 : v11;
}

// 0x242F38: the shade box's counter 0x370B50 after this frame's step.
export function shadeAfter({ shade, mode, state, sub }) {
  if (mode !== 0) return shade;
  return state === 1 && sub === 4 ? Math.min(shade + 1, 15) : Math.max(shade - 1, 0);
}

/**
 * The calls the page's text makes, in order, as a generator: it yields { color }, { ratio }, { measure } (and is sent
 * the width the console measured), { place, x, y } and { puts, pen }. Mode 0, a record of kind 16 or 17.
 */
export function* pageText(p) {
  const { alpha, string } = p;
  const measure = function* (text) { return yield { measure: text }; };
  const place = function* (fn, x, given, text) {
    const y = p.pal ? Math.trunc(mul(f(given), p.palScales[fn])) : given;
    yield { place: fn, x, y };
    const width = yield* measure(text);
    const pen = fn === 'right' ? p.areaX + p.areaW - width : p.areaX + half(p.areaW) - half(width) + x;
    yield { puts: text, pen: [pen, y] };
  };
  yield { color: [...p.colours[0], alpha] };
  yield { ratio: p.headerRatio };
  const fits = yield* measure(utf8(ELLIPSIS));
  let header = ELLIPSIS;
  const room = 360 - fits;
  if (room >= 0) {
    header = '';
    let skip = 0;
    let left = 32;
    let kept = 0;
    for (const c of p.name) {
      header += c;
      if (left === 0) { header = header.slice(0, kept) + ELLIPSIS; break; }
      if (skip !== 0) { skip -= 1; kept = header.length; }
      else {
        const w = yield* measure(utf8(header));
        if (room < w) { if (360 < w) { header = header.slice(0, kept) + ELLIPSIS; break; } }
        else { skip = (room - w) >> 5; kept = header.length; }
      }
      left -= 1;
    }
  }
  yield* place('centre', 0, 42, utf8(header));

  const two = p.lineBreak !== 0 && p.lineBreak < p.length;
  const title = p.title.slice(0, 48);
  const first = two ? title.slice(0, p.lineBreak) : title;
  const second = two ? p.title.slice(p.lineBreak, p.lineBreak + 48) : '';
  yield { color: [...p.colours[1], alpha] };
  let chosen = 7;
  for (let i = two ? 1 : 0; i < 8; i++) {
    yield { ratio: p.titleRatios[i] };
    if ((yield* measure(first)) >= p.areaW) continue;
    if ((yield* measure(second)) < p.areaW) { chosen = i; break; }
  }
  yield { titleSize: chosen };
  const titleFn = p.kind === 17 || p.kind === 18 ? 'line' : 'centre';
  yield* place(titleFn, 0, two ? 55 : 56, first);
  yield* place(titleFn, 0, 71, second);

  const y = two ? 87 : 78;
  yield { color: [...p.colours[0], alpha] };
  yield { ratio: p.dateRatio };
  if ((yield* measure(p.date)) < 368) yield* place('centre', 0, y, p.date);
  else yield* place('right', 0, y, p.date);
  yield { ratio: p.sizeRatio };
  yield* place('centre', 0, y + 10, sizeText(string, p.size));
  yield { ratio: 1 };

  if ((p.state === -1 || p.state === 2) && alpha !== 0) {
    const lift = p.aspect === 2 ? -3 : 0;
    let top = 121;
    let step = 22;
    if (p.options.length >= 4) { top -= two ? 10 : 15; step -= 8; }
    else if (p.options.length === 3) { top -= 10; step -= 3; }
    const full = p.pal ? 25 : 30;
    for (let i = 0; i < p.options.length; i++) {
      const d = (full - p.timers[i]) * 2;
      yield { color: p.selected === i ? [d + 30, d + 110, d + 156, alpha] : [44, 44, 44, alpha] };
      yield* place('centre', -4, top + step * i + lift, string(OPTION_IDS.get(p.options[i]) ?? 1));
    }
  }
}

export function verify(files, collect) {
  const failures = [];
  const counts = {};
  const note = (key, n = 1) => { counts[key] = (counts[key] ?? 0) + n; };
  const check = (section, ok, what) => { note(section); if (!ok) failures.push(`${section}: ${what}`); };
  const image = elfImage(fs.readFileSync(dataPath('dumps/hddosd-host/hddosd.elf')));
  const read = (address) => image.word(address);
  const colours = [0, 1].map((n) => [0, 4, 8].map((k) => read(0x348b20 + 12 * n + k)));
  const titleRatios = Array.from({ length: 8 }, (_, i) => floatOf(read(0x2bd140 + 4 * i)));
  const [headerRatio, dateRatio, sizeRatio] = [0x36fcd4, 0x36fcd8, 0x36fcdc].map((a) => floatOf(read(a)));
  const PAL_SCALES = { centre: floatOf(read(0x36fdac)), right: floatOf(read(0x36fda4)), line: floatOf(read(0x36fdb8)) };
  for (const file of files) {
    const trace = readTraceFor(file, PROBES);
    if (!trace.complete) throw new Error(`${file}: ${trace.reason}`);
    const groups = probesOf(trace, PROBES);
    const name = new Map();
    groups.forEach((g, i) => g.forEach((r) => name.set(r, NAMES[i])));
    const events = trace.probes.filter((r) => name.has(r) && !r.preroll);
    const draws = events.filter((r) => name.get(r) === 'draw');
    draws.forEach((r, i) => {
      const next = draws[i + 1];
      if (!next || next.frame > r.frame + 2) return;
      const words = r.mem[1].bytes, after = next.mem[1].bytes;
      const full = r.mem[3].bytes.readInt32LE(0) !== 0 ? 25 : 30;
      const want = Math.min(Math.max(words.readInt32LE(8) + words.readInt32LE(0x10), 0), full);
      check('counter', after.readInt32LE(8) === want, `frame ${next.frame}: 0x370730 ${after.readInt32LE(8)}, wanted ${want} from ${words.readInt32LE(8)} and the step ${words.readInt32LE(0x10)}`);
    });
    for (let at = 0; at < events.length; at++) {
      const draw = events[at];
      if (name.get(draw) !== 'draw') continue;
      const end = events.findIndex((r, k) => k > at && (name.get(r) === 'draw' || name.get(r) === 'textEnd'));
      if (end < 0 || name.get(events[end]) !== 'textEnd') { check('frame', false, `frame ${draw.frame}: a draw without the end of its text`); continue; }
      const frame = events.slice(at + 1, end);
      at = end;
      const m = draw.mem.map((x) => x.bytes);
      const regions = [[0x370440, m[0]], [0x370728, m[1]], [0x370b28, m[2]], [0x3706b0, m[3]], [0x370668, m[4]], [0x4e7154, m[5]], [0x370430, m[6]], [0x2ba738, m[7]], [0x471af0, m[8]],
        [0x471b30, m[9]], [0x2ba5d0, m[10]], [0x1f0ca4, m[11]], [0x2bd420, m[12]], [0x371818, m[15]]];
      const mem = (address, length) => {
        const found = regions.find(([base, buf]) => address >= base && address + length <= base + buf.length);
        if (!found) throw new Error(`0x${address.toString(16)} is not probed`);
        return found[1].subarray(address - found[0], address - found[0] + length);
      };
      const w = (address) => mem(address, 4).readInt32LE(0);
      const kind = w(0x370454), mode = w(0x370460), state = w(0x370440), page = w(0x370728);
      const label = `frame ${draw.frame}`;
      const uncovered = [];
      if (mode !== 0) uncovered.push(`mode ${mode}`);
      if (page < 0 || page > 3) uncovered.push(`page ${page}`);
      if (w(0x370740) === 10) uncovered.push('the tile layers of device 10');
      if (uncovered.length) { check('covered', false, `${label}: ${uncovered.join(', ')}`); continue; }
      note('frames');
      if (state !== -1) uncovered.push(`the option state ${state} (0x240F68's menus)`);
      if (kind !== 16 && kind !== 17) uncovered.push(`kind ${kind}`);
      if (mem(0x370444, 1)[0] === 1) uncovered.push('the leaving text (byte 0x370444)');
      if (w(0x370490) !== -1) uncovered.push(`the hint string ${w(0x370490)}`);
      if (mem(0x37048c, 1)[0] !== 0) uncovered.push('byte 0x37048C');
      const pal = w(0x3706b0) !== 0;
      const count = w(0x370730);
      const full = pal ? 25 : 30;
      const width = w(0x1f0cb4), height = w(0x1f0cb8);

      const blend = frame.find((r) => name.get(r) === 'blend' && (r.gpr[31] >>> 0) === RA.blend);
      const blendWant = [3, 1, Math.trunc((count * w(0x370b44)) / full)];
      check('blend', blend && blendWant.every((v, k) => (blend.gpr[4 + k] | 0) === v), `${label}: blend ${blend ? [4, 5, 6].map((k) => blend.gpr[k] | 0) : '-'}, wanted ${blendWant}`);
      const gradient = frame.find((r) => name.get(r) === 'gradient' && (r.gpr[31] >>> 0) === RA.gradient);
      const gradientWant = [0, 0, width, height, 0x471af0, 0x471b00, 0x471b10, 0x471b20];
      check('gradient', gradient && gradientWant.every((v, k) => (gradient.gpr[4 + k] >>> 0) === v), `${label}: gradient ${gradient ? [4, 5, 6, 7, 8, 9, 10, 11].map((k) => gradient.gpr[k] >>> 0) : '-'}`);
      const shade = shadeAfter({ shade: w(0x370b50), mode, state, sub: w(0x370470) });
      const box = frame.find((r) => name.get(r) === 'box' && (r.gpr[31] >>> 0) === RA.box);
      check('shade', shade === 0 ? !box : box && [0, 0, width, height, 4 * shade, 4 * shade, 4 * shade, 0x80].every((v, k) => (box.gpr[4 + k] | 0) === v), `${label}: shade ${shade}, box ${box ? 'drawn' : 'none'}`);
      if (shade !== 0) note(state === 1 && w(0x370470) === 4 ? 'shade box rising' : 'shade box');
      if (uncovered.length) { note(`text not compared: ${uncovered.join(', ')}`); continue; }
      note('text frames');

      const textAt = frame.findIndex((r) => name.get(r) === 'text');
      const calls = frame.slice(textAt + 1).filter((r) => ['color', 'ratio', 'measure', 'measured', 'centre', 'line', 'right', 'puts'].includes(name.get(r)));
      const alpha = Math.max(textAlpha({ count, pal, brightness: w(0x4e7154), gate: m[16 + MAX_REC].readInt32LE(0) !== 5 }) - 6 * shade, 0);
      const language = languageTable(image, languageOf(mem(0x371818, 4).readUInt32LE(0)));
      const string = (id) => image.string(langPointer(image, language, id)).toString('latin1');
      const rec = w(0x370450) >>> 0;
      const slot = (rec - REC) / REC_SIZE;
      if (!Number.isInteger(slot) || slot < 0 || slot >= MAX_REC) { check('covered', false, `${label}: record 0x${rec.toString(16)}`); continue; }
      const options = Array.from({ length: w(0x370468) }, (_, i) => w(0x2ba738 + 4 * i));
      const p = {
        alpha, string, colours, titleRatios, headerRatio, dateRatio, sizeRatio, kind, state, pal, areaX: 248, areaW: 368,
        name: Buffer.from(cstr(mem(0x2bd420 + 0x1c0 * page, 0x1c0), 0x12c), 'latin1').toString('utf8'), title: cstr(mem(0x2ba5d0, 0x80)),
        lineBreak: w(0x370b4c), length: w(0x370b48), date: cstr(mem(0x471b30, 0x60)), size: m[16 + slot].readInt32LE(0),
        palScales: PAL_SCALES, options, selected: w(0x370464), timers: options.map((_, i) => Number(mem(0x2ba768 + 8 * i, 8).readBigInt64LE(0))), aspect: w(0x370668),
      };
      const model = pageText(p);
      let step = model.next();
      let k = 0;
      let ok = true;
      const seen = { measures: [], strings: [] };
      let colour = null, size = null, placed = null;
      const miss = (what) => { if (ok) check('text', false, `${label}: ${what}`); ok = false; };
      while (!step.done && ok) {
        const e = step.value;
        if (e.titleSize !== undefined) { note(`title size ${e.titleSize}`); step = model.next(); continue; }
        const r = calls[k++];
        const n = r && name.get(r);
        if (!r) { miss(`the console made no call where the model has ${JSON.stringify(e)}`); break; }
        if (e.color) {
          const got = [4, 5, 6, 7].map((g) => r.gpr[g] | 0);
          if (n !== 'color' || got.join() !== e.color.join()) miss(`${n} ${n === 'color' ? got : ''}, wanted the colour ${e.color}`);
          else note('text.colour');
          colour = e.color;
          step = model.next();
        } else if (e.ratio !== undefined) {
          if (n !== 'ratio' || (r.fpr[12] >>> 0) !== bitsOf(e.ratio)) miss(`${n} ${n === 'ratio' ? floatOf(r.fpr[12]) : ''}, wanted the size ${e.ratio}`);
          else note('text.size');
          size = e.ratio;
          step = model.next();
        } else if (e.measure !== undefined) {
          const got = n === 'measure' ? cstr(r.mem[0].bytes) : null;
          const result = calls[k++];
          if (got !== e.measure || !result || name.get(result) !== 'measured') { miss(`${n} ${JSON.stringify(got)}, wanted a measure of ${JSON.stringify(e.measure)}`); break; }
          note('text.measure');
          seen.measures.push({ text: e.measure, ratio: size, width: result.gpr[2] | 0 });
          step = model.next(result.gpr[2] | 0);
        } else if (e.place) {
          const args = e.place === 'right' ? [r.gpr[4] | 0] : [r.gpr[4] | 0, r.gpr[5] | 0];
          const want = e.place === 'right' ? [e.y] : [e.x, e.y];
          if (n !== e.place || args.join() !== want.join()) miss(`${n} (${args}), wanted ${e.place} (${want})`);
          else { note('text.place'); if (e.place === 'right') note('date right-aligned'); }
          placed = e.place;
          step = model.next();
        } else if (e.puts !== undefined) {
          const own = r.mem[1].bytes;
          const got = n === 'puts' ? cstr(r.mem[0].bytes) : null;
          const pen = [own.readFloatLE(0x30), own.readFloatLE(0x34)];
          if (got !== e.puts) miss(`${n} ${JSON.stringify(got)}, wanted ${JSON.stringify(e.puts)}`);
          else if (pen.join() !== e.pen.join() || own.readInt32LE(0x14) !== 248 || own.readInt32LE(0x18) !== 368) miss(`"${got}" at (${pen}) area ${own.readInt32LE(0x14)} ${own.readInt32LE(0x18)}, wanted (${e.pen})`);
          else { note('text.string'); seen.strings.push({ text: got, placement: placed, pen: e.pen, colour, ratio: size }); if (got.endsWith(utf8(ELLIPSIS)) && got !== utf8(ELLIPSIS)) note('name cut with an ellipsis'); }
          step = model.next();
        }
      }
      if (ok && k < calls.length) miss(`${calls.length - k} calls after the model's last, the first ${name.get(calls[k])}`);
      if (ok) note('text');
      if (ok && collect) collect({ file, frame: draw.frame, page: { ...p, string: undefined, palScales: undefined, titleRatios: undefined, colours: undefined }, count, shade, fading: m[16 + MAX_REC].readInt32LE(0) !== 5, brightness: w(0x4e7154), sizeZero: mem(0x37048c, 1)[0] !== 0, language: languageOf(mem(0x371818, 4).readUInt32LE(0)), ...seen });
      note(`alpha ${alpha === 0 ? 'zero' : alpha < 127 ? 'rising' : alpha}`);
      note(`title lines ${p.lineBreak !== 0 && p.lineBreak < p.length ? 2 : 1}, kind ${kind}`);
      note(`size ${JSON.stringify(sizeText(string, p.size))}`);
      if (p.timers.some((t) => t < (pal ? 25 : 30))) note('options.flashing');
      if (w(0x4e7154) !== 0) note('brightness not 0');
      note(`alpha gate 0x310CE8 ${m[16 + MAX_REC].readInt32LE(0)}`);
    }
  }
  return { failures, counts };
}

if (process.argv[2] && process.argv[1].endsWith('verify_browser_detail_draw.mjs')) {
  const { failures, counts } = verify(process.argv.slice(2).filter((a) => !a.startsWith('--')));
  for (const [key, n] of Object.entries(counts)) console.log(`${key}: ${n}`);
  for (const failure of failures.slice(0, 40)) console.log(`DIFFERENT ${failure}`);
  const wanted = ['frames', 'counter', 'blend', 'gradient', 'shade', 'text'];
  const missing = wanted.filter((key) => !counts[key]);
  console.log(`verdict: ${failures.length === 0 && missing.length === 0 ? 'FOUND the save detail page draw' : `PARTIAL ${failures.length} different, nothing compared for: ${missing.join(', ') || '-'}`}`);
}
