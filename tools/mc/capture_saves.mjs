// The Browser's save grid captures (verify_browser_saves.mjs): puts a synthetic card image (tools/mc/make_saves.mjs)
// into every Watson instance's first memory card, cold-boots the HDD OSD, opens the Browser and the first card
// (Cross), records the verifier's probes while the job runs and the pad script presses keys, waits until the job is
// idle and snapshots the page. The image is copied next to the trace as <name>.ps2 (the verifier reads the icon.sys
// bytes from it) and every card is put back as it was.
//   node References/scripts/with_emulator.mjs node tools/mc/capture_saves.mjs --image <file.ps2> --name hddosd-110U-browser-saves-3 [--frames 112] [--settle 40] [--writes '[{"frame":7,"address":"0x17c0020","hex":"2e00"}]'] [--verifier verify_browser_detail.mjs] [--pad '[...]']
import { Client } from 'file:///D:/CodingProjects/Watson/Server/node_modules/@modelcontextprotocol/sdk/dist/esm/client/index.js';
import { StdioClientTransport } from 'file:///D:/CodingProjects/Watson/Server/node_modules/@modelcontextprotocol/sdk/dist/esm/client/stdio.js';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const argv = process.argv.slice(2);
const option = (name, fallback) => { const at = argv.indexOf(`--${name}`); return at >= 0 ? argv[at + 1] : fallback; };
const image = option('image');
const name = option('name');
if (!image || !name) throw new Error('--image and --name are required');
process.env.CLOCK_BUILD = 'hdd';
const { mergeProbes } = await import('../../References/lib/trace.mjs');
const VERIFIER = option('verifier', 'verify_browser_saves.mjs');
const probes = mergeProbes((await import(`../../References/scripts/${VERIFIER}`)).PROBES);

const RUNTIME = process.env.WATSON_RUNTIME ?? 'D:/CodingProjects/Watson/Runtime';
const CAPTURES = process.env.CRYSTALOSD_CAPTURES ?? `${RUNTIME}/captures`;
const SERVER = process.env.WATSON_SERVER ?? 'D:/CodingProjects/Watson/Server/dist/index.js';
const cards = fs.readdirSync(RUNTIME).filter((d) => /^instance-\d+$/.test(d)).map((d) => `${RUNTIME}/${d}/PCSX2/memcards/Mcd001.ps2`).filter((file) => fs.existsSync(file));
const keep = fs.mkdtempSync(path.join(os.tmpdir(), 'mc-saves-'));
const saved = cards.map((file, n) => ({ file, copy: path.join(keep, String(n)) }));
for (const card of saved) fs.copyFileSync(card.file, card.copy);
const imageBytes = fs.readFileSync(image);
for (const card of saved) if (fs.readFileSync(card.file).equals(imageBytes)) throw new Error(`${card.file} already holds the image: an earlier session did not put its card back`);

// Cross at frame 4 enters the card; the page slides in until about frame 56, the job runs meanwhile; the later
// presses move the cursor (they are read while the job is busy on a long list, and while it is idle on a short one).
const PAD = JSON.parse(option('pad', JSON.stringify([
  { frame: 4, press: ['cross'], frames: 6 }, { frame: 64, press: ['right'], frames: 6 }, { frame: 74, press: ['down'], frames: 4 },
  { frame: 84, press: ['right'], frames: 6 }, { frame: 94, press: ['right'], frames: 6 },
])));
const PRESSES = [[['l3'], 2, 1500], [['cross'], 6, 400], [['circle'], 6, 150], [['right'], 6, 60]];
const FRAMES = Number(option('frames', 112));
const WRITES = JSON.parse(option('writes', '[]'));
const SETTLE = Number(option('settle', 40));

const client = new Client({ name: 'capture_saves', version: '0' });
await client.connect(new StdioClientTransport({ command: process.execPath, args: [SERVER, '--config', (process.env.WATSON_CONFIG ?? fileURLToPath(new URL('../../watson.json', import.meta.url)))], env: { ...process.env } }));
const call = async (tool, args = {}) => {
  const result = await client.callTool({ name: tool, arguments: args }, undefined, { timeout: 7200000 });
  const text = result.content.map((c) => c.text).join('\n');
  if (result.isError) throw new Error(`${tool}: ${text.slice(0, 400)}`);
  return text;
};
let launched = false;
let status = 0;
try {
  for (const card of saved) fs.copyFileSync(image, card.file);
  console.log((await call('watson_launch', { build: 'hddosd-1.10U-host', args: 'SkipSearchLater', interpreter: false })).split('\n')[0]);
  launched = true;
  for (let attempt = 1; ; attempt++) { try { await call('watson_pause'); break; } catch (error) { if (attempt === 3) throw error; } }
  for (const [buttons, held, wait] of PRESSES) {
    await call('watson_pad', { buttons, frames: held });
    if (wait) await call('watson_frame_advance', { frames: wait });
  }
  await call('watson_set_cpu_mode', { mode: 'interpreter' });
  await call('watson_pause');
  const report = await call('watson_frame_capture', { frames: FRAMES, path: `${CAPTURES}/${name}.png`, probes, hold: [], pad: PAD, writes: WRITES, cpu: 'interpreter' });
  console.log(report.split('\n').filter((line) => /^(frames|probes|inputs|  frame |verdict|time)/.test(line)).join('\n'));
  await call('watson_frame_advance', { frames: SETTLE });
  console.log((await call('watson_snapshot', { path: `${CAPTURES}/${name}.png` })).split('\n')[0]);
  fs.copyFileSync(image, path.join(CAPTURES, `${name}.ps2`));
} catch (error) {
  console.error(error.message);
  status = 1;
} finally {
  if (launched) await call('watson_kill').catch(() => undefined);
  await client.close();
  for (const card of saved) {
    for (let attempt = 0; ; attempt++) {
      try {
        fs.copyFileSync(card.copy, card.file);
        if (!fs.readFileSync(card.file).equals(fs.readFileSync(card.copy))) throw Object.assign(new Error('the card differs after the copy'), { code: 'EDIFF' });
        break;
      } catch (error) {
        if (attempt === 60) { console.error(`could not restore ${card.file}: ${error.code}; the original is ${card.copy}`); process.exitCode = 1; break; }
        Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, 1000);
      }
    }
  }
  if (!process.exitCode) fs.rmSync(keep, { recursive: true, force: true });
}
process.exit(process.exitCode || status);
