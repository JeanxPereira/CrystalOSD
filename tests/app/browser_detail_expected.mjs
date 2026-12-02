// node tests/app/browser_detail_expected.mjs <captures dir> <out file>
// Writes what the Browser's save detail page opens with for each Triangle of the detail captures, computed with the
// model of References/scripts/verify_browser_detail.mjs (checked against the console on every capture).
import * as fs from 'node:fs';
import * as path from 'node:path';
import { pathToFileURL, fileURLToPath } from 'node:url';

process.env.CLOCK_BUILD = 'hdd';
const root = fileURLToPath(new URL('../../', import.meta.url));
const href = (p) => pathToFileURL(path.join(root, p)).href;
const { PROBES, openDetail } = await import(href('References/scripts/verify_browser_detail.mjs'));
const { readTraceFor, probesOf } = await import(href('References/lib/index.mjs'));

const REC = 0x828000;
const REC_SIZE = 0x6a0;
const ENT = 0x472900;
const ENT_SIZE = 284;
const MAX_ENT = 28;
const BODY_RETURN = 0x254798;
const cstr = (bytes, at = 0) => { const end = bytes.indexOf(0, at); return bytes.subarray(at, end < 0 ? bytes.length : end).toString('latin1'); };

const elf = fs.readFileSync(path.join(process.env.CRYSTALOSD_DATA ?? 'D:/CodingProjects/CrystalOSD-Data', 'dumps/hddosd-host/hddosd.elf'));
const elfAt = (address, length) => {
  const phoff = elf.readUInt32LE(0x1c);
  for (let i = 0; i < elf.readUInt16LE(0x2c); i++) {
    const p = phoff + i * elf.readUInt16LE(0x2a);
    const offset = elf.readUInt32LE(p + 4);
    const va = elf.readUInt32LE(p + 8);
    if (address >= va && address + length <= va + elf.readUInt32LE(p + 16)) return elf.subarray(offset + address - va, offset + address - va + length);
  }
  throw new Error(`0x${address.toString(16)} is not in the HDD OSD image`);
};
const sourceStrings = Object.fromEntries([...fs.readFileSync(path.join(root, 'Source/Scene/Browser/Detail.cpp'), 'utf8').matchAll(/constexpr const char\* (k\w+) = "([^"]*)";/g)]
  .map(([, name, text]) => [name, text.replaceAll('\\a', '\x07')]));
const elfStrings = { kDateNone: 0x360d00, kYearFirst: 0x360d28, kDateNoneOther: 0x360d38, kYearLast: 0x360d60, kTimeNone24: 0x360d70, kTime24: 0x360d98, kTimeNone12: 0x360db0, kTime12: 0x360df0, kMorning: 0x360e10, kAfternoon: 0x360e28 };
for (const [name, address] of Object.entries(elfStrings)) {
  if (sourceStrings[name] !== cstr(elfAt(address, 0x40))) throw new Error(`${name} in Detail.cpp differs from the string at 0x${address.toString(16)}`);
}

const [captures, out] = process.argv.slice(2);
const keys = ['3', 'formats', 'bad'];
const lines = [];
const hex = (buffer) => [...buffer].map((x) => x.toString(16).padStart(2, '0')).join('');
for (const key of keys) {
  const trace = readTraceFor(path.join(captures, `hddosd-110U-browser-detail-${key}.trace.jsonl`), PROBES);
  if (!trace.complete) throw new Error(`${key}: ${trace.reason}`);
  const [entries] = probesOf(trace, PROBES).map((group) => group.filter((r) => !r.preroll));
  const opened = entries.filter((r) => (r.gpr[31] >>> 0) === BODY_RETURN);
  lines.push(`card ${key} ${opened.length}`);
  for (const e of opened) {
    const m = e.mem.map((x) => x.bytes);
    const recAt = e.gpr[5] >>> 0;
    const list = m[9];
    const input = {
      rec: m[0], recAt, device: e.gpr[4] | 0, mode: e.gpr[6] | 0, a3: e.gpr[7] | 0,
      param: m[1].readUInt32LE(0), dateWord: m[1].readUInt32LE(4), sizeGate: m[2].readInt32LE(0),
      deviceTable: Array.from({ length: 8 }, (_, i) => m[3].readInt32LE(4 * i)), separator: m[4], strings: m[5],
      word86c: m[6].readInt32LE(0), pal: m[7].readInt32LE(0), float36fd28: m[8], lights: m[10],
      entryOf: (at) => (at >= ENT && at + ENT_SIZE <= ENT + ENT_SIZE * MAX_ENT ? list.subarray(at - ENT, at - ENT + ENT_SIZE) : null),
    };
    if (input.mode !== 0 || ((recAt - REC) % REC_SIZE) !== 0) throw new Error(`${key}: an opening the C++ port does not take (mode ${input.mode})`);
    const want = openDetail(input);
    if (want.covered.length) throw new Error(`${key}: the model does not cover ${want.covered.join(', ')}`);
    const word = (address) => want.words.get(address);
    const name = cstr(m[0], 0x1c0).replace(/^\//, '');
    const colours = want.bytes.get(0x471af0);
    const enabled = Array.from({ length: 8 }, (_, i) => want.optionBytes?.[0x2ba758 + i] ?? -1);
    const options = [0x2ba738, 0x2ba73c, 0x2ba740, 0x2ba744, 0x2ba748].slice(0, word(0x370468)).map(word);
    const deviceIndex = input.device < 2 ? 264 : input.device < 12 ? input.device - 2 : input.device - 4;
    lines.push([
      'open', name, input.param, input.dateWord, input.pal !== 0 ? 1 : 0, input.device, deviceIndex < 8 ? input.deviceTable[deviceIndex] : 0,
      word(0x370454), word(0x370478), word(0x370484), word(0x370b48), word(0x370b4c), word(0x370b44), want.fixedColours ? 1 : 0,
      Array.from({ length: 16 }, (_, i) => colours.readInt32LE(4 * i)).join(','), options.join(','), enabled.join(','), want.timers.join(','),
      hex(want.bytes.get(0x471b30).subarray(0, -1)) || '-', JSON.stringify(cstr(want.bytes.get(0x2ba5d0))),
    ].join(' '));
  }
}
fs.writeFileSync(out, lines.join('\n') + '\n');
console.log(`${lines.length} lines`);
