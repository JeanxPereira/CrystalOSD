// The Browser's pad repeat: the 16 per-button counters that turn a held button into the repeat word, recomputed frame by frame from
// what the function reads and compared with what it wrote, on HDD OSD 1.10U and ROM 2.30, NTSC and PAL.
//   repeat function   HDD 0x253A18..0x253B50 (ROM 0x24D6A8..0x24D7E0), called only by the pad step (HDD 0x253B58, call 0x253C14,
//                     returns at 0x253C1C; ROM 0x24D7E8, call 0x24D890, returns at 0x24D898). gp: HDD 0x377970, ROM 0x2CFEF0.
//   reads             held word (HDD 0x3707A0, ROM 0x2C8D30), edge word (0x3707A4, 0x2C8D34), T (0x370BB4, 0x2C8FC8), PAL flag (0x3706B0,
//                     0x2C8C08), the 16 counters (0x2BD370 + 4 i, 0x2AD970 + 4 i); the pad step stored edge = held & ~previous (previous
//                     0x370BB0, ROM 0x2C8FC4) just before the call and stores previous = held after it (HDD 0x253D14 or 0x253CFC, ROM 0x24D89C)
//   writes            A8 (0x3707A8, 0x2C8D38), repeat word AC (0x3707AC, 0x2C8D3C), the counters
//   rule, bit i of 0..15 in order: edge bit: c = 0; held bit clear: c = 0 and AC / A8 bit clear; held: c = c + 1; c < T: nothing more;
//     else A8 bit set, d = c - T, AC bit := (PAL: d mod 7 == 0, signed remainder; NTSC: d & 7 == 0), and c = T once c >= T + 7 (PAL) / T + 8 (NTSC).
//     At the end AC |= edge and A8 |= edge. So a button repeats at c = T, then every 7 (PAL) or 8 (NTSC) frames.
//   T is probed every frame (HDD 0x2539A8 / ROM 0x24D638 init it to 24 NTSC / 20 PAL; the sound thread rewrites it, 38 / 31 on its other branch).
// Three comparisons per frame: the edge word against held & ~previous (probed); the return words and counters against the recomputation from the
// entry words; the same recomputation carried across frames from the held word alone (counters from the first probed frame, previous = the
// last frame's held word; after a frame the pad step did not call the function in, counters and previous are taken from the probe again).
// CLOCK_BUILD=hdd|rom [CLOCK_VIDEO=pal] node verify_browser_pad_repeat.mjs <trace.jsonl>...
import { readTraceFor, probesOf } from '../lib/index.mjs';
import { pick, range, pc, PAL, BUILD_NAME } from './builds.mjs';

const A = pick({
  rom: { gp: 0x2cfef0, entry: 0x24d6a8, back: 0x24d898, words: 0x2c8d30, previous: 0x2c8fc4, pal: 0x2c8c08, counters: 0x2ad970 },
  hdd: { gp: 0x377970, entry: 0x253a18, back: 0x253c1c, words: 0x3707a0, previous: 0x370bb0, pal: 0x3706b0, counters: 0x2bd370 },
});
export const PROBES = [
  { pc: pc(A.entry), ranges: [range(A.words, 0x10), range(A.previous, 8), range(A.pal, 4), range(A.counters, 0x40)] },
  { pc: pc(A.back), ranges: [range(A.words, 0x10), range(A.counters, 0x40)] },
];

// One call of the repeat function: the counters, the repeat word and the A8 word it leaves.
export function repeat({ held, edge, T, pal, counters, period }) {
  const c = counters.slice();
  let rep = 0;
  let a8 = 0;
  const step = period ?? (pal ? 7 : 8);
  for (let i = 0; i < 16; i++) {
    const bit = 1 << i;
    if ((edge >> i) & 1) c[i] = 0;
    if (((held >> i) & 1) === 0) {
      c[i] = 0;
      rep &= ~bit;
      a8 &= ~bit;
      continue;
    }
    c[i] += 1;
    if (c[i] < T) continue;
    a8 |= bit;
    const d = c[i] - T;
    const fires = pal ? d % step === 0 : (d & (step - 1)) === 0;
    rep = fires ? rep | bit : rep & ~bit;
    if (c[i] >= T + step) c[i] = T;
  }
  return { counters: c, rep: rep | edge, a8: a8 | edge };
}

const hex = (n) => n.toString(16);
const words = (buffer, count) => Array.from({ length: count }, (unused, i) => buffer.readInt32LE(4 * i));
const sameArray = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);

function frames(file) {
  const trace = readTraceFor(file, PROBES);
  if (trace.complete === false) throw new Error(`${file}: ${trace.reason}`);
  const [entries, backs] = probesOf(trace, PROBES);
  const at = (record) => record.captureFrame ?? record.frame;
  const returns = new Map(backs.filter((r) => !r.preroll).map((r) => [at(r), r]));
  const rows = [];
  for (const entry of entries) {
    if (entry.preroll || !returns.has(at(entry))) continue;
    const back = returns.get(at(entry));
    const [w, pt, palWord, cs] = entry.mem.map((m) => m.bytes);
    const [bw, bc] = back.mem.map((m) => m.bytes);
    rows.push({
      frame: at(entry), gp: entry.gpr[28] >>> 0, ra: entry.gpr[31] >>> 0,
      held: w.readInt32LE(0), edge: w.readInt32LE(4), previous: pt.readInt32LE(0), T: pt.readInt32LE(4), pal: palWord.readInt32LE(0), counters: words(cs, 16),
      out: { a8: bw.readInt32LE(8), rep: bw.readInt32LE(12), counters: words(bc, 16), held: bw.readInt32LE(0), edge: bw.readInt32LE(4) },
    });
  }
  return rows;
}

// Compare the rows of one capture. `wrong` perturbs the model (the positive control).
function compare(rows, wrong = {}) {
  const s = { frames: 0, entry: 0, carried: 0, edge: 0, edgeCarried: 0, counterIn: 0, fired: 0, firedCarried: 0, reached: 0, wraps: 0, gaps: 0, bad: [], palWrong: 0, gpWrong: 0, raWrong: 0, ts: new Set(), longest: 0 };
  let carried = null;
  let previous = 0;
  let last = null;
  let run = 0;
  for (const row of rows) {
    const T = row.T + (wrong.T ?? 0);
    const pal = wrong.pal ? !row.pal : row.pal !== 0;
    const entryModel = repeat({ held: row.held, edge: row.edge, T, pal, counters: row.counters, period: wrong.period });
    const sameOut = (m) => m.rep === row.out.rep && m.a8 === row.out.a8 && sameArray(m.counters, row.out.counters);
    s.frames += 1;
    s.ts.add(row.T);
    if ((row.pal !== 0) !== PAL) s.palWrong += 1;
    if (row.gp !== A.gp) s.gpWrong += 1;
    if (row.ra !== A.back) s.raWrong += 1;
    if (row.edge === (row.held & ~row.previous)) s.edge += 1;
    if (sameOut(entryModel)) s.entry += 1;
    else if (s.bad.length < 6) s.bad.push(`frame ${row.frame}: held ${hex(row.held)} edge ${hex(row.edge)} T ${row.T}: model rep ${hex(entryModel.rep)} a8 ${hex(entryModel.a8)}, console rep ${hex(row.out.rep)} a8 ${hex(row.out.a8)}`);
    if (row.out.held === row.held && row.out.edge === row.edge) s.counterIn += 1;
    if ((row.out.rep & ~row.edge) !== 0) s.fired += 1;
    if ((row.out.a8 & ~row.edge) !== 0) s.reached += 1;
    if (row.out.counters.some((v, i) => v > 0 && v < row.counters[i] && ((row.edge >> i) & 1) === 0)) s.wraps += 1;
    // Across frames: the model's own counters and previous word, from the held word alone.
    const consecutive = last !== null && row.frame === last + 1;
    if (!consecutive) {
      carried = row.counters;
      previous = row.previous;
      run = 0;
      if (last !== null) s.gaps += 1;
    }
    const edge = row.held & ~previous;
    const model = repeat({ held: row.held, edge, T, pal, counters: carried, period: wrong.period });
    if (edge === row.edge) s.edgeCarried += 1;
    if (sameArray(carried, row.counters) && sameOut(model)) s.carried += 1;
    if (sameOut(model) && (model.rep & ~edge) !== 0) s.firedCarried += 1;
    run = sameArray(carried, row.counters) && sameOut(model) ? run + 1 : 0;
    s.longest = Math.max(s.longest, run);
    carried = model.counters;
    previous = row.held;
    last = row.frame;
  }
  return s;
}

if (process.argv[1] && process.argv[1].endsWith('verify_browser_pad_repeat.mjs')) {
  let ok = true;
  let frames_ = 0;
  let fired = 0;
  const controlTotals = { T: 0, period: 0, pal: 0 };
  console.log(`build: ${BUILD_NAME}, ${PAL ? 'PAL' : 'NTSC'}`);
  for (const file of process.argv.slice(2)) {
    const rows = frames(file);
    const s = compare(rows);
    const control = { T: compare(rows, { T: 1 }), period: compare(rows, { period: PAL ? 8 : 4 }), pal: compare(rows, { pal: true }) };
    const differences = (c) => c.frames - c.entry;
    controlTotals.T += differences(control.T);
    controlTotals.period += differences(control.period);
    controlTotals.pal += differences(control.pal);
    for (const line of s.bad) console.log(line);
    console.log(`${file.split(/[\\/]/).pop()}: ${s.frames} calls; edge = held & ~previous ${s.edge}; entry recomputation equal ${s.entry}; carried from the held word equal ${s.carried} (edge ${s.edgeCarried}, resynced ${s.gaps} times, longest run ${s.longest}); words held ${s.counterIn}`);
    console.log(`  repeats fired ${s.fired} frames, past T ${s.reached}, counter wrapped to T ${s.wraps}; T values [${[...s.ts].join(', ')}]; PAL flag wrong ${s.palWrong}, gp wrong ${s.gpWrong}, return address wrong ${s.raWrong}; control T+1 differs ${differences(control.T)}, period differs ${differences(control.period)}, PAL flipped differs ${differences(control.pal)}`);
    frames_ += s.frames;
    fired += s.fired;
    const good = s.frames > 0 && s.entry === s.frames && s.carried === s.frames && s.edge === s.frames && s.edgeCarried === s.frames && s.counterIn === s.frames
      && s.palWrong === 0 && s.gpWrong === 0 && s.raWrong === 0 && s.fired > 0 && s.fired === s.firedCarried && differences(control.T) > 0 && differences(control.period) > 0 && differences(control.pal) > 0;
    if (!good) ok = false;
  }
  console.log(`verdict: ${ok && frames_ > 0 && fired > 0 ? `FOUND the pad repeat (${frames_} calls, ${fired} with a repeat)` : 'PARTIAL'}`);
  process.exit(ok && frames_ > 0 && fired > 0 ? 0 : 3);
}
