import * as fs from 'node:fs';
import * as path from 'node:path';
import { pathToFileURL, fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('../../', import.meta.url));
const href = (p) => pathToFileURL(path.join(root, p)).href;
const { floatBits, asFloat, mul } = await import(href('References/lib/ee-float.mjs'));
const { dataPath } = await import(href('References/lib/data.mjs'));
const model = await import(href('References/model/browser_icon_vu1.mjs'));
const { readElf } = await import(href('References/scripts/extract_opening_vu1.mjs'));

export const PROGRAMS = { 1: 0x2a6b10, 2: 0x2a6ed0, 4: 0x2a7310, 6: 0x2a7760, 8: 0x2a7b40 };
export const BASE = 28, OFFSET = 498;
const read = readElf();

export function programWords(shapes) {
  const at = PROGRAMS[shapes];
  const code = read(at + 4, 4).readUInt32LE(0);
  const count = (code >>> 16) & 0xff;
  const body = read(at + 8, count * 8);
  return Uint32Array.from({ length: count * 2 }, (_, k) => body.readUInt32LE(k * 4));
}

export class Machine {
  constructor() {
    this.vu = new model.Vu1(0);
    this.vif = new model.Vif1(this.vu);
    this.vif.base = BASE;
    this.vif.offset = OFFSET;
    this.loaded = 0;
    this.macLog = [];
    const vu = this.vu;
    const commit = vu.commit.bind(vu);
    vu.commit = (u, written) => {
      const before = vu.macQueue.length;
      commit(u, written);
      if (vu.macQueue.length > before) vu.macQueue[vu.macQueue.length - 1].pc = u.pc;
    };
    vu.macNow = () => {
      let from = null;
      while (vu.macQueue.length > 0 && vu.macQueue[0].at <= vu.cycle) { const entry = vu.macQueue.shift(); vu.mac = entry.value; from = entry.pc; }
      this.macLog.push(from);
      return vu.mac;
    };
  }
  load(shapes) {
    const words = programWords(shapes);
    this.vu.loadProgram(0, words);
    for (let pc = 0; pc < words.length / 2; pc++) {
      const upper = model.decodeUpper(words[2 * pc + 1]);
      upper.pc = pc;
      this.vu.decoded[pc] = { upper, lower: upper.immediate ? null : model.decodeLower(words[2 * pc], pc), immediate: words[2 * pc] };
    }
  }
  memory(address, quad, words) { for (let k = 0; k < 4; k++) this.vu.writeMemory(address + quad, k, words[k]); }
  /** One draw: the chains' UNPACKs (quadwords 0..27), MSCAL 0, BASE, OFFSET, then the chunks (header + vertex quadwords each). */
  draw(shapes, vuQuads, chunks) {
    this.load(shapes);
    vuQuads.forEach((quad, i) => { if (i < 16 || i >= 20) this.memory(0, i, quad); });
    this.vif.start(0);
    this.vif.base = BASE; this.vif.offset = OFFSET; this.vif.flip = 0; this.vif.tops = BASE;
    const packets = [];
    for (const chunk of chunks) {
      const top = this.vif.tops;
      chunk.forEach((quad, i) => this.memory(top, i, quad));
      const before = this.vu.kicks.length;
      this.vif.start(this.vu.tpc);
      if (this.vu.kicks.length !== before + 1) throw new Error('a chunk must kick once');
      packets.push(this.vu.kicks[this.vu.kicks.length - 1]);
    }
    return packets;
  }
}
