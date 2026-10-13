// node tests/app/browser_saves_expected.mjs <captures dir> <out file>
// Writes what the Browser's save grid lists for each synthetic card image, computed with the models of
// References/scripts/verify_browser_saves.mjs (checked against the console on every capture).
import * as fs from 'node:fs';
import * as os from 'node:os';
import * as path from 'node:path';
import { pathToFileURL, fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('../../', import.meta.url));
const verifier = path.join(root, 'References/scripts/verify_browser_saves.mjs');
const href = (p) => pathToFileURL(path.join(root, p)).href;
let source = fs.readFileSync(verifier, 'utf8')
  .replace("'../lib/index.mjs'", `'${href('References/lib/index.mjs')}'`)
  .replace("'../model/browser_devices.mjs'", `'${href('References/model/browser_devices.mjs')}'`)
  .replace("'../../tools/mc/read_card.mjs'", `'${href('tools/mc/read_card.mjs')}'`);
source += '\nexport { loadCard, rawOf, entryOf, dateOf, nameOf, sortModel, parseSys, iconValid, titlePairs, autoBreak, breakTitle, recordSetup, cstr };\n';
const temp = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'saves-')), 'model.mjs');
fs.writeFileSync(temp, source);
const m = await import(pathToFileURL(temp).href);

const [captures, out] = process.argv.slice(2);
const table = (() => {
  const elf = fs.readFileSync(path.join(process.env.CRYSTALOSD_DATA ?? 'D:/CodingProjects/CrystalOSD-Data', 'dumps/hddosd-host/hddosd.elf'));
  const phoff = elf.readUInt32LE(0x1c);
  for (let i = 0; i < elf.readUInt16LE(0x2c); i++) {
    const p = phoff + i * elf.readUInt16LE(0x2a);
    const offset = elf.readUInt32LE(p + 4);
    const va = elf.readUInt32LE(p + 8);
    if (0x2bb800 >= va && 0x2bb800 < va + elf.readUInt32LE(p + 16)) return Array.from({ length: 95 }, (_, k) => elf.readUInt16LE(offset + 0x2bb800 - va + 2 * k));
  }
  throw new Error('0x2BB800 is not in the HDD OSD image');
})();
const sourceTable = [...fs.readFileSync(path.join(root, 'Source/Scene/Browser/Saves.cpp'), 'utf8').match(/kFullWidth = \{([^}]*)\}/)[1].matchAll(/0x([0-9a-f]{4})/g)].map((x) => parseInt(x[1], 16));
if (JSON.stringify(sourceTable) !== JSON.stringify(table)) throw new Error('kFullWidth in Saves.cpp differs from the table at 0x2BB800');
const keys = ['1', '3', '9', 'bad', '1000', '25', 'titles', 'icons', 'iconlimits'];
const lines = [];
for (const key of keys) {
  const card = m.loadCard(path.join(captures, `hddosd-110U-browser-saves-${key}.ps2`));
  const raw = card.listed.map(m.rawOf).map(m.entryOf);
  const dates = raw.map(m.dateOf);
  const { list } = m.sortModel(dates, raw.length);
  const kept = list.map((i) => ({ i, name: m.nameOf(raw[i]), card: card.listed[i] }));
  const window = Math.min(kept.length, 20);
  lines.push(`card ${key} ${kept.length} ${window}`);
  kept.slice(0, window).forEach(({ name, card: e }, j) => {
    const mode = e.mode & 0xffff;
    let result;
    let file = null;
    let parsed = { result: 0 };
    let tag = null;
    if ((mode & 0x1000) !== 0) {
      result = -4;
    } else if ((mode & 0x20) === 0 || /^B[IEA]DATA-SYSTEM$/.test(name) || /^BI/.test(name)) {
      tag = 'unmodelled';
    } else {
      file = card.fileOf(name, 'icon.sys');
      if (file === null) tag = 'unmodelled';
      else {
        parsed = m.parseSys(file, file.length);
        result = parsed.result;
        if (parsed.result === 1) {
          const ico = card.fileOf(name, m.cstr(file.subarray(260, 292)));
          const valid = ico === null ? null : m.iconValid(ico);
          if (valid === null) tag = 'unmodelled';
          else result = valid ? 0 : -4;
        }
      }
    }
    const half4 = parsed.result === 1 ? file.readInt16LE(4) : 0;
    const half470 = parsed.result === 1 ? file.readInt16LE(14) : 0;
    let record = null;
    if (tag === null && result < 0) {
      const title = 'Corrupted Data';
      record = { kind: 16, title, lb: 0 };
    } else if (tag === null) {
      const pairs = m.titlePairs(file.subarray(192, 256), name);
      const lbRaw = pairs === null ? 0 : pairs.zeroed ? 0 : file.readUInt16LE(6);
      if (pairs === null || lbRaw >= 0x8000) tag = 'unmodelled';
      else {
        const t = pairs.bytes.slice();
        const lb = lbRaw !== 0 && (lbRaw & 1) === 0 && lbRaw < 33 ? lbRaw : m.autoBreak(t);
        let title = '';
        let lbOut = 0;
        if (lb !== 0) {
          const broken = m.breakTitle(t, lb, table);
          if (broken === null) tag = 'unmodelled';
          else { title = broken.text; lbOut = broken.lb; }
        }
        record = { kind: 17, title, lb: lbOut };
      }
    }
    if (tag !== null) {
      lines.push(`record ${j} ${name} unmodelled`);
      return;
    }
    const setup = m.recordSetup({ kind: record.kind, title: Buffer.from(record.title, 'latin1'), lb: record.lb, page: 0, info: { half4, half470 }, entryMode: mode });
    lines.push(`record ${j} ${name} ${record.kind} ${setup.flags} ${setup.group} ${setup.length} ${setup.lines} ${record.lb} ${JSON.stringify(record.title)}`);
  });
}
fs.writeFileSync(out, lines.join('\n') + '\n');
console.log(`${lines.length} lines`);
