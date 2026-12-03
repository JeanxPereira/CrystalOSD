// The Browser's save detail page (HDD OSD 1.10U): what the page does with the pad each frame while it is open (view mode 0x3706F8 == 2),
// recomputed from the words probed at the handler's entry and compared with the words at its return and with the calls it made.
//   0x242228 (called at 0x2538B0 by the master draw 0x253860 for view mode 2, returns to 0x2538B8):
//     page counter 0x370730 under 30 (PAL, 0x3706B0 != 0: 25): no input. Word 0x37096C != 0: 0x2608D8 first (read, not modelled further).
//       Counter not 0: nothing. Counter 0 (the page has closed down): 0x3706F8 := 1; byte 0x370760 != 0: 0x252C48 and the byte := 0, else
//       0x370450 := 0 and 0x370440 := -1; step 0x370738 := 0; with 0x370740 == 10, 0x370738 < 0 and 0x370460 == 2 first 0x2552E8.
//     counter full: byte 0x370760 != 0: (0x370740 == 0: the byte := 0) and 0x2401C8; else mode 0x370460 != 0 and kind 0x370454 in {0, 5, 6}: 0x261090;
//       kind 1 or 12: 0x2477B0; else 0x241FF8.
//   0x241FF8 with the option state 0x370440 == -1: hint 0x370490 != -1: an edge-word bit 0x40 clears the hint, nothing else. Byte 0x370444 == 1: nothing.
//       Mode 0x370460 0 or 2: 0x251C78(0), 0x251C78(1), then the repeat word 0x3707AC: Up 0x1000 (first) or Down 0x4000 move the selection 0x370464
//       with wrap over the option count 0x370468, zero the doubleword timers 0x2BA768 + 8 * i of the old and the new row and queue (0x6300, 1, 6).
//       Then the edge word 0x3707A4: byte 0x370772 and bit 0x20 (Cross): (0x6300, 1, 4), 0x251CD0(0), 0x251CD0(1), 0x241F60; else byte 0x370771 and
//       bit 0x40 (Circle): (0x6300, 1, 10), then mode 1 and kind != 13: 0x2401D8(0), else 0x2401C8.
//   0x241F60: the option id 0x2BA738[selection]: 0 state 0, 1 state 1, 2 state 2, 3 / 7 state 3 / 7 and 0x253D28 (0x370788 := 1), 4 only the
//       sub-state, 6 state 6, 8 state 8; 0x370470 := 0 for all but 5 and above 8. 0x2401C8: 0x370738 := -1, then 0x251CF8 (the gates and
//       the pad marks cleared). State != -1: 0x241FF8 jumps through jtbl 0x365E70 (state 0 0x245B30, 1 0x2455F0, 3 0x2445F8, 6 0x245B38, 7 0x245138, 8 0x2445F0).
// Not modelled, only the call that starts them is compared: 0x2608D8's branch, 0x261090, 0x2477B0, 0x2401D8, 0x2552E8, 0x252C48 and the option states' bodies.
// The option timers also rise in the draw (0x23FE28), after this handler: the comparison is entry against return of one call.
// CLOCK_BUILD=hdd node verify_browser_detail_input.mjs <trace.jsonl>...
import { readTraceFor, probesOf, pick, range, pc } from '../lib/index.mjs';

const MEM = [range(0x370440, 0x58), range(0x370728, 0x70), range(0x2ba738, 0x60), range(0x3706f8, 4), range(0x37096c, 4), range(0x370ba8, 4), range(0x4da350, 0x30),
  range(0x3707a0, 0x10), range(0x3706b0, 4)];
const BASES = [0x370440, 0x370728, 0x2ba738, 0x3706f8, 0x37096c, 0x370ba8, 0x4da350, 0x3707a0, 0x3706b0];
const SIZES = [0x58, 0x70, 0x60, 4, 4, 4, 0x30, 0x10, 4];
const RETURN = 0x2538b8;

// Probed calls. Not probed (no capture reaches them; a frame that made one would mismatch the model): 0x2608D8 (word 0x37096C != 0), 0x25A4F0, 0x249D10,
// 0x252C48, 0x2552E8, 0x2477B0.
const CALLS = [[0x261090, 'k0'], [0x241ff8, 'input'], [0x2401c8, 'close'], [0x2401d8, 'enter'], [0x251c78, 'mark'], [0x251cd0, 'unmark'], [0x241f60, 'option'], [0x253d28, 'flag'],
  [0x251cf8, 'clear'], [0x24e090, 'sound'], [0x245b30, 's0'], [0x2455f0, 's1'], [0x2445f8, 's3'], [0x245138, 's7'], [0x245b38, 's6'], [0x2445f0, 's8']];
const GRID = [range(0x3707a0, 0x10), range(0x370770, 4), 's2+0x90:0x8', 's2+0xb0:0x4', 's2+0x690:0x4'];
const GRID_CALLS = [['open', 0x254778], ['other', 0x2547c0], ['other2', 0x252b68]];
const SPEC = pick({
  hdd: [['grid', { pc: pc(0x254f84), ranges: GRID }], ...GRID_CALLS.map(([name, address]) => [name, { pc: pc(address), ranges: [] }]),['entry', { pc: pc(0x242228), ranges: MEM }], ['return', { pc: pc(RETURN), ranges: MEM }], ...CALLS.map(([address, name]) => [name, { pc: pc(address), ranges: [] }])],
  rom: [],
});
export const PROBES = SPEC.map(([, probe]) => probe);
const NAMES = SPEC.map(([name]) => name);
const ADDRESS = Object.fromEntries(CALLS.map(([address, name]) => [name, address]));
const SOUND_RA = new Set([0x242120, 0x24217c, 0x2421a0, 0x2421e4, 0x2550dc]);
const STATE_TARGET = { 0: 0x245b30, 1: 0x2455f0, 3: 0x2445f8, 6: 0x245b38, 7: 0x245138, 8: 0x2445f0 };
const TIMERS = 0x2ba768;
const OPTIONS = 0x2ba738;

// The handler's behaviour from the words at its entry. `mem` is a model memory (buffers copied from the probe) the model stores into.
export function handler(mem) {
  const calls = [];
  const effects = new Set();
  let open = false;
  const w = (address) => mem.read(address, 4);
  const byte = (address) => mem.read(address, 1);
  const store = (address, value, size = 4) => mem.write(address, value, size);
  const call = (name, ra, a0, extra) => { calls.push({ name, ra, a0, ...extra }); };
  const sound = (ra, id) => call('sound', ra, 0x6300, { a1: 1, a2: id });
  const clear = (ra) => {
    store(0x370738, -1);
    call('close', ra);
    call('clear', ra);
    for (let i = 0; i < 4; i++) { store(0x4da350 + 4 * i, -1); store(0x4da370 + 4 * i, -1); store(0x370ba8 + i, 0, 1); store(0x370770 + i, 0, 1); }
  };

  const limit = w(0x3706b0) !== 0 ? 25 : 30;
  const count = w(0x370730);
  if (count < limit) {
    effects.add('page counting');
    if (w(0x37096c) !== 0) { call('ready', 0x242274); return { calls, effects, open: true }; }
    if (count !== 0) return { calls, effects, open };
    effects.add('page closed');
    if (w(0x370740) === 10 && w(0x370738) < 0 && w(0x370460) === 2) { call('spdif', 0x242324); open = true; }
    store(0x3706f8, 1);
    if (byte(0x370760) !== 0) { call('job', 0x24233c); store(0x370760, 0, 1); open = true; }
    else { store(0x370450, 0); store(0x370440, -1); }
    store(0x370738, 0);
    return { calls, effects, open };
  }
  if (byte(0x370760) !== 0) {
    effects.add('closed by the job byte');
    if (w(0x370740) === 0) store(0x370760, 0, 1);
    clear(RETURN);
    return { calls, effects, open };
  }
  const mode = w(0x370460);
  const kind = w(0x370454);
  if (mode !== 0 && (kind === 0 || kind === 5 || kind === 6)) { call('k0', 0x2423a8); return { calls, effects, open: true }; }
  if (kind === 1 || kind === 12) { call('k1', 0x2423cc); return { calls, effects, open: true }; }
  call('input', 0x2423dc);

  const state = w(0x370440);
  if (state !== -1) {
    effects.add(`state ${state}`);
    if (STATE_TARGET[state] !== undefined) { calls.push({ name: `s${state}`, target: true }); }
    return { calls, effects, open: true };
  }
  if (w(0x370490) !== -1) {
    effects.add('hint');
    if ((w(0x3707a4) & 0x40) !== 0) { store(0x370490, -1); effects.add('hint cleared'); }
    return { calls, effects, open };
  }
  if (byte(0x370444) === 1) { effects.add('leaving'); return { calls, effects, open }; }
  if (mode === 0 || mode === 2) {
    call('mark', 0x2420c0, 0); store(0x370ba8, 1, 1); store(0x4da370, 1);
    call('mark', 0x2420c8, 1); store(0x370ba9, 1, 1); store(0x4da374, 1);
    const sel = w(0x370464);
    const rows = w(0x370468);
    const repeat = w(0x3707ac);
    if ((repeat & 0x1000) !== 0) {
      store(TIMERS + 8 * sel, 0, 8);
      let next = sel - 1;
      store(0x370464, next);
      if (next < 0) { next = rows - 1; store(0x370464, next); effects.add('up wraps'); }
      store(TIMERS + 8 * next, 0, 8);
      sound(0x242120, 6);
      effects.add('up');
    } else if ((repeat & 0x4000) !== 0) {
      store(TIMERS + 8 * sel, 0, 8);
      let next = sel + 1;
      store(0x370464, next);
      if (!(next < rows)) { next = 0; store(0x370464, 0); effects.add('down wraps'); }
      store(TIMERS + 8 * next, 0, 8);
      sound(0x24217c, 6);
      effects.add('down');
    }
  }
  const edge = w(0x3707a4);
  if (byte(0x370772) !== 0 && (edge & 0x20) !== 0) {
    sound(0x2421a0, 4);
    call('unmark', 0x2421a8, 0); store(0x4da370, -1); store(0x370ba8, 0, 1);
    call('unmark', 0x2421b0, 1); store(0x4da374, -1); store(0x370ba9, 0, 1);
    call('option', 0x2421b8);
    const id = w(OPTIONS + 4 * w(0x370464));
    effects.add(`cross, option ${id}`);
    const entering = { 0: 0, 1: 1, 2: 2, 3: 3, 6: 6, 7: 7, 8: 8 };
    if (id === 4) store(0x370470, 0);
    else if (entering[id] !== undefined) {
      store(0x370470, 0);
      store(0x370440, entering[id]);
      if (id === 3 || id === 7) { call('flag', 0x2421b8); store(0x370788, 1); }
    }
  } else if (byte(0x370771) !== 0 && (edge & 0x40) !== 0) {
    sound(0x2421e4, 10);
    effects.add('circle');
    if (mode === 1 && kind !== 13) { call('enter', 0x242208, 0); open = true; }
    else clear(0x242218);
  }
  return { calls, effects, open };
}

// 0x254840 from 0x254F84 (the grid, view mode 1): the held-direction gate, the Cross branch (not modelled), then Triangle at 0x255058..0x2550F0.
// `g` holds the words of the probe: held 0x3707A0, edge 0x3707A4, bytes 0x370772 / 0x370773, and of the selected record s2: flags +0x90, kind +0xB0, +0x690.
export function gridInput(g) {
  if ((g.held & 0xf040) !== 0) return { effect: 'grid held direction', calls: [] };
  if (g.cross !== 0 && (g.edge & 0x20) !== 0) return { effect: 'grid cross', open: true, calls: [] };
  if (g.triangleGate === 0) return { effect: (g.edge & 0x10) !== 0 ? 'grid triangle gated' : 'grid idle', calls: [] };
  if ((g.edge & 0x10) === 0) return { effect: 'grid idle', calls: [] };
  let mode;
  if (g.kind === 0) mode = 1;
  else if (g.v690 === 1) mode = 1;
  else if ((g.flags & 0x10020) !== 0) mode = 0;
  else if (g.kind === 14) mode = 0;
  if (mode === undefined) return { effect: 'grid triangle, other branch', open: true, calls: [{ name: 'other', ra: 0x2550ec }] };
  return { effect: `grid triangle opens, mode ${mode}`, calls: [{ name: 'open', ra: 0x2550cc, a0: g.rec, a1: mode }, { name: 'sound', ra: 0x2550dc, a0: 0x6300, a1: 1, a2: 4 }] };
}

export function verify(files) {
  const failures = [];
  const counts = {};
  const note = (key, n = 1) => { counts[key] = (counts[key] ?? 0) + n; };
  const check = (section, ok, what) => { note(section); if (!ok) failures.push(`${section}: ${what}`); };
  for (const file of files) {
    const trace = readTraceFor(file, PROBES);
    if (!trace.complete) throw new Error(`${file}: ${trace.reason}`);
    const groups = probesOf(trace, PROBES);
    const name = new Map();
    groups.forEach((g, i) => g.forEach((r) => name.set(r, NAMES[i])));
    const events = trace.probes.filter((r) => name.has(r) && !r.preroll);
    for (let at = 0; at < events.length; at++) {
      const entry = events[at];
      if (name.get(entry) === 'grid') {
        const end = events.findIndex((r, k) => k > at && ['grid', 'entry', 'return'].includes(name.get(r)));
        const window = events.slice(at + 1, end < 0 ? events.length : end);
        const b = entry.mem.map((x) => x.bytes);
        const g = { held: b[0].readInt32LE(0), edge: b[0].readInt32LE(4), cross: b[1][2], triangleGate: b[1][3], flags: b[2].readInt32LE(0), kind: b[3].readInt32LE(0), v690: b[4].readInt32LE(0), rec: entry.gpr[18] >>> 0 };
        const model = gridInput(g);
        note(model.effect);
        note('grid frames');
        const own = new Set(['open', 'other', 'other2', 'sound']);
        const seen = window.filter((r) => own.has(name.get(r)) && (name.get(r) !== 'sound' || SOUND_RA.has(r.gpr[31] >>> 0)))
          .map((r) => ({ name: name.get(r), ra: r.gpr[31] >>> 0, a0: r.gpr[4] >>> 0, a1: r.gpr[5] >>> 0, a2: r.gpr[6] >>> 0 }))
          .filter((c) => c.name !== 'sound' || c.ra === 0x2550dc || model.open);
        const rows = model.calls;
        const grid = seen.filter((c) => !(c.name === 'other2' && model.open && rows.length));
        const okCalls = model.open ? (rows.length === 0 ? true : grid.length >= 1 && ['other'].includes(grid[0].name) && grid[0].ra === 0x2550ec) : (grid.length === rows.length && rows.every((c, k) => grid[k].name === c.name && grid[k].ra === c.ra && (c.a0 === undefined || grid[k].a0 === c.a0) && (c.a1 === undefined || grid[k].a1 === c.a1) && (c.a2 === undefined || grid[k].a2 === c.a2)));
        check('grid calls', okCalls, `frame ${entry.frame}: ${model.effect}; the console called [${seen.map((c) => `${c.name} ra 0x${c.ra.toString(16)} (${c.a0.toString(16)}, ${c.a1}, ${c.a2})`)}], the model [${rows.map((c) => c.name)}] (record 0x${g.rec.toString(16)}, kind ${g.kind}, flags 0x${g.flags.toString(16)}, +0x690 ${g.v690})`);
        continue;
      }
      if (name.get(entry) !== 'entry') continue;
      const end = events.findIndex((r, k) => k > at && (name.get(r) === 'entry' || name.get(r) === 'return'));
      if (end < 0 || name.get(events[end]) !== 'return') { note('frame cut'); continue; }
      const frame = events.slice(at + 1, end);
      const after = events[end];
      at = end;
      const label = `frame ${entry.frame}`;
      const buffers = entry.mem.map((x) => Buffer.from(x.bytes));
      const mem = {
        find(address, size) {
          const k = BASES.findIndex((base, i) => address >= base && address + size <= base + SIZES[i]);
          if (k < 0) throw new Error(`0x${address.toString(16)} is not probed`);
          return [buffers[k], address - BASES[k]];
        },
        read(address, size) { const [b, o] = this.find(address, size); return size === 1 ? b[o] : size === 4 ? b.readInt32LE(o) : Number(b.readBigInt64LE(o)); },
        write(address, value, size) {
          const [b, o] = this.find(address, size);
          if (size === 1) b[o] = value; else if (size === 4) b.writeInt32LE(value, o); else b.writeBigInt64LE(BigInt(value), o);
        },
      };
      const model = handler(mem);
      for (const e of model.effects) note(e);
      note('frames');
      const seen = frame.filter((r) => name.get(r) !== 'sound' || SOUND_RA.has(r.gpr[31] >>> 0)).map((r) => ({ name: name.get(r), ra: r.gpr[31] >>> 0, a0: r.gpr[4] >>> 0, a1: r.gpr[5] >>> 0, a2: r.gpr[6] >>> 0 }));
      const want = model.calls;
      const describe = (c) => `${c.name}${c.ra !== undefined ? ` ra 0x${c.ra.toString(16)}` : ''}${c.name === 'sound' ? ` (0x${c.a0.toString(16)}, ${c.a1}, ${c.a2})` : ''}`;
      const same = (a, b) => a.name === b.name && (b.target ? true : a.ra === b.ra) && (b.a0 === undefined || a.a0 === b.a0) && (b.a1 === undefined || a.a1 === b.a1) && (b.a2 === undefined || a.a2 === b.a2);
      const comparable = model.open ? Math.min(want.length, seen.length) : Math.max(want.length, seen.length);
      let ok = true;
      for (let k = 0; k < comparable && ok; k++) ok = want[k] && seen[k] && same(seen[k], want[k]);
      if (model.open && ok) ok = seen.length >= want.length;
      check('calls', ok, `${label}: the console called [${seen.map(describe)}], the model [${want.map(describe)}]`);
      if (!model.open) {
        let same2 = true;
        const diffs = [];
        after.mem.forEach((x, k) => {
          if (!x.bytes.equals(buffers[k])) { same2 = false; diffs.push(`0x${BASES[k].toString(16)}`); }
        });
        check('words', same2, `${label}: words at the return differ from the model in ${diffs} (${[...model.effects]})`);
      } else note('words not compared (callee not modelled)');
    }
  }
  return { failures, counts };
}

if (process.argv[2] && process.argv[1].endsWith('verify_browser_detail_input.mjs')) {
  const { failures, counts } = verify(process.argv.slice(2).filter((a) => !a.startsWith('--')));
  for (const [key, n] of Object.entries(counts)) console.log(`${key}: ${n}`);
  for (const failure of failures.slice(0, 40)) console.log(`DIFFERENT ${failure}`);
  const missing = [];
  if (!counts.calls && !counts['grid calls']) missing.push('calls');
  if (!['up', 'down', 'circle', 'page closed', 'grid triangle gated'].some((key) => counts[key]) && !Object.keys(counts).some((key) => key.startsWith('cross') || key.startsWith('grid triangle'))) missing.push('any pad input');
  console.log(`verdict: ${failures.length === 0 && missing.length === 0 ? 'FOUND the save detail page input' : `PARTIAL ${failures.length} different, nothing compared for: ${missing.join(', ') || '-'}`}`);
}
