// node tests/app/browser_detail_draw_expected.mjs <captures dir> <out file>
// Writes, for every frame of the detail draw captures whose text References/scripts/verify_browser_detail_draw.mjs
// matched with the console, the page's words, the OSD strings it uses, the widths the console measured and the strings
// it placed. The file holds the console's strings, so it goes beside the captures, not into the repository.
import * as fs from 'node:fs';
import * as path from 'node:path';
import { pathToFileURL, fileURLToPath } from 'node:url';

process.env.CLOCK_BUILD = 'hdd';
const root = fileURLToPath(new URL('../../', import.meta.url));
const href = (p) => pathToFileURL(path.join(root, p)).href;
const { verify } = await import(href('References/scripts/verify_browser_detail_draw.mjs'));
const { elfImage, languageTable, langPointer } = await import(href('References/model/clock_text.mjs'));

const CAPTURES = ['', '-9', '-bad', '-wide', '-pal', '-pal9', '-menus', '-shade'].map((suffix) => `hddosd-110U-browser-detail-draw${suffix}`);
const OSD_IDS = [1, 23, 24, 60, 61, 64, 65, 356, 371, 382, 391, 411, 419, 453, 454];
const placements = { centre: 0, line: 1, right: 2 };

const [captures, out] = process.argv.slice(2);
if (!captures || !out) throw new Error('usage: node tests/app/browser_detail_draw_expected.mjs <captures dir> <out file>');
const image = elfImage(fs.readFileSync(path.join(process.env.CRYSTALOSD_DATA ?? 'D:/CodingProjects/CrystalOSD-Data', 'dumps/hddosd-host/hddosd.elf')));
const hex = (text) => Buffer.from(text, 'latin1').toString('hex') || '-';
const bits = (x) => { const b = Buffer.alloc(4); b.writeFloatLE(x); return b.readUInt32LE(0); };

const lines = [];
let frames = 0;
for (const capture of CAPTURES) {
  const file = path.join(captures, `${capture}.trace.jsonl`);
  const collected = [];
  const { failures } = verify([file], (frame) => collected.push(frame));
  if (failures.length) throw new Error(`${capture}: the verifier no longer passes (${failures[0]})`);
  for (const f of collected) {
    const p = f.page;
    const language = languageTable(image, f.language);
    lines.push(`frame ${capture} ${f.frame} ${f.count} ${p.pal ? 1 : 0} ${f.shade} ${f.fading ? 1 : 0} ${f.brightness} ${p.state} ${p.selected} ${p.aspect} ${p.size} ${f.sizeZero ? 1 : 0} ${p.kind} ${p.length} ${p.lineBreak}`);
    lines.push(`name ${hex(Buffer.from(p.name, 'utf8').toString('latin1'))}`);
    lines.push(`title ${hex(p.title)}`);
    lines.push(`date ${hex(p.date)}`);
    lines.push(`options ${p.options.join(',') || '-'}`);
    lines.push(`timers ${p.timers.join(',') || '-'}`);
    for (const id of OSD_IDS) lines.push(`osd ${id} ${hex(image.string(langPointer(image, language, id)).toString('latin1'))}`);
    for (const m of f.measures) lines.push(`measure ${hex(m.text)} ${bits(m.ratio)} ${m.width}`);
    for (const s of f.strings) lines.push(`string ${hex(s.text)} ${placements[s.placement]} ${s.pen[0]} ${s.pen[1]} ${s.colour.join(',')} ${bits(s.ratio)}`);
    lines.push('end');
    frames += 1;
  }
}
fs.writeFileSync(out, `${lines.join('\n')}\n`);
console.log(`${frames} frames written to ${out}`);
