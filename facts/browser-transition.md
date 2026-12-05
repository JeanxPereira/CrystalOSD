# The Browser's page transition

Builds: **HDD OSD 1.10U** (canon) and **ROM 2.30**; NTSC and PAL. Every address names its build: the HDD OSD address first, the ROM 2.30 address in brackets where it differs.

*Verified* means `References/scripts/verify_browser_transition.mjs` recomputes the value from the EE memory its capture probed, and the console's value equals it bit for bit (floats) or word for word (integers). *Read* means taken from the disassembly, address given (`References/scripts/asm.mjs`, or `ida_osd.py` for ROM 2.30). *Measured* means counted in a capture.

The transition runs when the Browser moves between the root page and a memory card page. Two page records (HDD OSD `0x002BD420`, stride `0x1C0`; ROM `0x002ADA20`, stride `0x160`) hold each page's position, rotation, matrix and eased vectors. A per-frame tick counts the page-in, swaps the page as it comes in, and starts the leave of the item that goes out. Every item's pose is computed each frame.

## 1. Captures

Every capture is in `Runtime/captures` (`CRYSTALOSD_CAPTURES`) with its `.trace.jsonl`. A capture whose name contains `-stim-` has state written by memory writes; the others are natural.

| Build | Video | Captures (manifest names) | Kind |
|---|---|---|---|
| HDD OSD 1.10U | NTSC | `hddosd-110U-browser-transition-open`, `-cursor`, `-stim-empty`, `-stim-detail`, `-stim-kind-a`, `-stim-kind-b`, `-stim-kind-c` | `open` and `cursor` natural, the rest stimulated |
| HDD OSD 1.10U | PAL | `hddosd-110U-pal-browser-transition-cursor`, `-stim-empty`, `-stim-kind` | `cursor` natural, the rest stimulated |
| ROM 2.30 (0230A) | NTSC | `rom-0230A-browser-transition-stim-empty`, `-stim-kind-a`, `-stim-kind-b`, `-stim-return` | stimulated |
| ROM 2.30 (0230E) | PAL | `rom-0230E-pal-browser-transition-stim-empty`, `-stim-kind`, `-stim-return` | stimulated |

`node References/scripts/run_all.mjs --filter browser_transition --jobs 2` runs the verifier on the manifest entries in `References/scripts/run_all.manifest.json`; each entry names its build with `CLOCK_BUILD` and `CLOCK_VIDEO`. Every entry on disk passes (see Open for the two that are not).

## 2. What the verifier compares (HDD OSD 1.10U, NTSC, `hddosd-110U-browser-transition-open`)

Every row is *verified*; each section is also compared against a perturbed control, which differs in every row.

| Section | Compared | Equal |
|---|---|---|
| tick counters (page-in, count, counter) | 124 | 124 |
| tick angle | 124 | 124 |
| tick camera | 124 | 124 |
| tick calls | 124 | 124 |
| no swap (page and step unchanged) | 122 | 122 |
| tick status counter, counter 0x370768 | 124 each | 124 each |
| tick record count | 67 | 67 |
| swap | 2 | 2 |
| enter argument | 2 | 2 |
| restore arguments, restore setter | 1 each | 1 each |
| page matrix, the page and the other page | 124 each | 124 each |
| cross leave start, cross leave setter | 1 each | 1 each |
| 0x400 writers setB, setD | 1 each | 1 each |
| leave target (page, other page, words) | 1 each | 1 each |
| slide start (page, other page, words) | 1 each | 1 each |
| entry vector | 2 | 2 |
| item pose | 618 | 618 |

## 3. The per-frame tick

| Function | HDD OSD 1.10U | ROM 2.30 | How known |
|---|---|---|---|
| tick | `0x00253488` | `0x0024D120` | verified |
| tick end (the calls it makes are between the two) | `0x00253760` | `0x0024D404` | verified |
| swap | `0x002533F0` | `0x0024D0A0` | verified |
| enter | `0x002555F8` | `0x0024F8D8` | verified |
| restore | `0x00253018` | `0x0024CA70` | verified |
| cross leave start | `0x00252B68` | `0x0024C5D8` | verified |
| circle leave start | `0x00252C48` | `0x0024C6A8` | verified as a call from the tick |
| busy path / device path | `0x00249AB8` / `0x00246F68` | `0x0024F410` / `0x002405F0` | verified as calls from the tick |
| leave: slide target of the leaving page | `0x00252938` | `0x0024C3C8` | verified |
| leave: end | `0x00252998` | `0x0024C428` | verified |
| slide start of the entering page | `0x00252A80` | `0x0024C450` | verified |

Per tick, with `c` the page-in counter, `full` the page-in's end, `n` the record count and `k` the counter:

| Rule | HDD OSD 1.10U | ROM 2.30 | How known |
|---|---|---|---|
| `full` | 26 NTSC, 21 PAL; PAL word `0x3706B0` | 26 NTSC, 21 PAL; PAL word `0x2C8C08` | verified |
| page-in | `c' = clamp(c + step, 0, full)`; `step` at `0x370734` | same; `step` at `0x2C8CD4` | verified |
| count | `n' = clamp(n + countStep, 0, 30)`, 25 PAL; `0x370730`, `0x370738` | same; `0x2C8CD0`, `0x2C8CD8` | verified |
| counter | `k' = k + 1`; `0x37084C` | `k' = k + 1`; `0x2C8DB4` | verified |
| angle | `angle + delta` (`0x36FE6C`), wrapped to `[-pi, pi]` | `angle + delta` (`0x2C8474`), no wrap | verified |
| camera | the four words at `0x002BB2C0` are `(0, 0, 0, 1)` at each tick | not probed | verified (HDD OSD) |
| status | `0x370764` +1 up to 60 (50 PAL) while the byte `0x370761` is set after the tick, else -1 to 0; 0 on a tick that swaps | `0x2C8D00` with byte `0x2C8CFD`; same rule | verified |
| record count | `0x370600` equals the page record's count while busy is 0 | `0x2C8B38` | verified |
| deferred leave | when `c' = full`, a device is set and byte `0x370775` is 1: the circle leave start | byte `0x2C8D0D` | verified |

At `c' = 0`:

| Byte (`0x37073C` HDD, `0x2C8CDC` ROM) | Busy word | Calls, in order |
|---|---|---|
| 1 (cross leave pending) | 0 or 2 | swap, enter |
| 0 | 0 (HDD OSD also 2) and the byte `0x370B98` (`0x2C8D20`) nonzero | busy path |
| 0 | 0 (HDD OSD also 2), byte `0x370B98` zero, device path condition | device path |
| 0 | 0 (HDD OSD also 2), byte zero, no device path | swap, enter, restore |

The device path condition and the busy path's state gate differ by build (section 8).

## 4. Swap, entry and restore

| Step | Effect | How known |
|---|---|---|
| swap | `page := (page == 0 ? 1 : 0)`; `step := 1`; `device := kindN`, `device2 := kindN2` (HDD `0x370740 := 0x370748`, `0x370744 := 0x37074C`; ROM `0x2C8CE4 := 0x2C8CEC`, `0x2C8CE8 := 0x2C8CF0`) | verified |
| enter | `a0 = P0 + stride * page`; the entering record's position vector at `P+0x70` is `(0, K, P.d8, 1)` with `K` the constant at `0x36FE8C` (ROM `0x2C848C`) | verified |
| restore | `a0` = the item at `bases[page] + 0x6A0 * cursor`; `a1 = kindO`; then setter C or D (section 6) | verified |
| cross leave start | byte := 1; step := -1; page-in := c - 1; `kindN` := item `+0x690`, `kindN2` := item `+0x694`; `kindO` := `P+0x124`, `kindO2` := `P+0x128`; the item's setter A or B | verified |
| leave target | `P+0x80 := P+0x10`; `P+0x70 := (-item.x * K(0x36FE34), -item.y, 0, 1)`; mode := 1; `ne` := 16; `nd` := 18; words `P+0x100..0x108` := 0; `P+0xE0 := P+0x10`; `P+0xD0 := P+0x00` | verified |
| slide start | `P+0xE0 := (K(0x36FE3C), 0, 0, 1)`; `P+0xD0 := -cellX`, `P+0xD4 := -cellY` for the cell `(cursor - first)` in the grid of `cols`; `P+0xD8 := 0`; mode 1, 16, 18 | verified |

## 5. The page matrix and its ease

`0x00254578` (end `0x00254670`; ROM `0x0024DEE8`, end `0x0024DFE0`) is called every frame for the page `a0`. Verified in every capture (`page matrix`, `page matrix: the other page`).

- The ease (`0x0024DB60`, with `0x0024DA40`, *read*): for each lane, `cur' = target - (target - cur) * (n - 1) / n`, `n = max(n, 1)`, every operation in EE single precision (cut toward zero).
- Mode `P+0x10C`: mode 0 eases `P+0xE0` toward `P+0x80` over 16 frames and `P+0xD0` toward `P+0x70` over 24. Mode 1 reads the frame counts from `P+0x118` (`ne`) and `P+0x11C` (`nd`). Other modes do not ease.
- Words `w0..w4` at HDD `0x3707DC..0x3707EC` (ROM `0x2C8D78..0x2C8D88`):
  - `rot = (e0 - w0, e1, e2 + w1)`, stored at `P+0x10`
  - `pos = (d0, d1 + w4, d2 - w2)`, stored at `P+0x00`
  - `P+0x30 = TransMatrix(RotMatrix(I, (rot, P+0x1C)), (pos, P+0x0C))`

Mode counts: `hddosd-110U-browser-transition-open` mode 0 in 64 frames, mode 1 in 60; `rom-0230A-browser-transition-stim-kind-b` mode 0 in 60, mode 1 in 71.

## 6. The item pose and the 0x400 setters

The 0x400 setters set item flag `0x400` (`item+0x90`) and the angle targets; `item+0x69C` is cleared.

| Setter | HDD OSD 1.10U | ROM 2.30 | Writes (`item+0x70`, `item+0x80`) |
|---|---|---|---|
| A | `0x00252DD8` (end `0x00252E38`) | `0x0024C838` (end `0x0024C898`) | `+0x70` := base; `+0x80` := v - base, v = base with y + K(0x36FE40) |
| B | `0x00252E50` (end `0x00252ED4`) | `0x0024C8B0` (end `0x0024C934`) | `+0x70` := base; `+0x80` := local - base, local `(K44, K48, 0, 1)` if `item+0x10 < 0`, else `(K4C, K50, 0, 1)` |
| C | `0x00252F10` (end `0x00252F70`) | `0x0024C968` (end `0x0024C9C8`) | `+0x78` := 0; `+0x70` := `(K54, K58, 0, 1)`; `+0x80` := `(K54, 0, 0, 1)` - `+0x70` |
| D | `0x00252F80` (end `0x00253004`) | `0x0024C9D8` (end `0x0024CA5C`) | `+0x70` := `(K60, K5C, 0, 1)` if `item+0x10 < 0`, else `(K64, K68, 0, 1)`; `+0x80` := `(K5C, 0, 0, 1)` - `+0x70` |

Every setter sets flag `0x400` and clears `item+0x69C`. `K` is the constant at the HDD OSD address (`0x0036FE..`); ROM 2.30 keeps each at `0x002C84..`, mapped by the verifier's `KM`. Setters B and D fire in the captures, and C fires in the kind captures; setter A is not reached (Open).

The item pose (`0x00257860`, end `0x00257F9C`; ROM `0x00252558`, end `0x00252C70`) is verified in every capture (`item pose`). Its inputs are the item record (`a0`, `0x6A0` bytes), the page record (`a1`) and the words it reads. Its outputs: angles `item+0x00/0x04/0x08`, position `item+0x10/0x14`, flag word `item+0x18`, scale `item+0x60`, cell `item+0x98/0x9C`, depth `item+0xA8`.

- Angles: flag `0x400` interpolates through `0x002577A8` (*read*): `n = item+0x69C + 1`; `t = n / 26` (`n / 21` PAL); `angle = a + d * t` with `a` at `item+0x70` and `d` at `item+0x80`; at `n` equal to the full count the flag is cleared. Without the flag the angles are `(fea4, 0, 0)`. Flag `0x800` rewrites `item+0x04` from the wrapped `f880`.
- Cell: `x = (-P.f0 + 3 + 12) + 24 * (n mod cols)`, `y = (-P.f4 + 2 + 12) + 24 * floor(n / cols)`.
- Scale `f20` starts at 1 and is multiplied by:

| Factor | Condition | NTSC | PAL |
|---|---|---|---|
| flag 4 | item flag `0x004` | `a1 * 0.125` | `a1 / 7` |
| cursor, cross leave | leave byte 1, step < 0, page shown (`P+0x120` equals the page), item is the cursor, control word not skipped | `(0x27 - c) / 13` wide, `(0x20 - c) / 6` narrow | `(0x1F - c) / 10` wide, `(0x1A - c) / 5` narrow |
| cursor, page in | byte 0, step >= 0, page shown, item is the cursor | the same two forms, with `kindO` | the same two forms |
| circle leave | byte 0, step < 0 | `(c - 13) / 13`, zero below 0 | `(c - 10) / 10`, zero below 0 |
| appear ramp | `item+0xAC != 16` (NTSC), `!= 14` (PAL) | `ac * 0.0625` | `ac / 14` |
| detail item | item is the selected item and the detail rule (section 7) | `(0x28 - sel45c) / 40` | `(0x21 - sel45c) / 33` |

"Wide" and "narrow" are the kinds in section 8. Every factor is *verified* through `item pose`.

## 7. Frame counts per leg

The verifier counts the ticks of each leg (page-in moving toward 0 or toward full). A leg starts at the page-in value shown and ends at the other.

| Leg | HDD OSD 1.10U NTSC, open | HDD OSD 1.10U PAL, cursor | ROM 2.30 NTSC, stim-return | ROM 2.30 PAL, stim-return |
|---|---|---|---|---|
| Cross leave | 25 ticks, page-in 25 to 0 | 20 ticks, 20 to 0 | 25 ticks, 25 to 0 | 20 ticks, 20 to 0 |
| Card enter | 26 ticks, 0 to 26 | 21 ticks, 0 to 21 | 26 ticks, 0 to 26 | 21 ticks, 0 to 21 |
| Circle leave | 25 ticks, 25 to 0 | 20 ticks, 20 to 0 | 25 ticks, 25 to 0 | 20 ticks, 20 to 0 |
| Root enter | 26 ticks, 0 to 26 | 21 ticks, 0 to 21 | 26 ticks, 0 to 26 | 21 ticks, 0 to 21 |

The full page-in is 26 frames (NTSC) and 21 (PAL). The card and root enters are that many ticks. The two leaves are one short in ticks; their start frame (the cross leave start, verified in `cross leave start`) makes the difference. The circle leave's start frame is Open.

## 8. Differences between the builds

The verifier's shared code takes these rules per build; every other rule in sections 3 to 6 is common to both builds.

| Rule | HDD OSD 1.10U | ROM 2.30 |
|---|---|---|
| Page record | cols `+0x1A4`, cursor `+0x1AC`, first `+0x198`, count `+0x1A0`, stride `0x1C0`, `P0 = 0x002BD420` | cols `+0x144`, cursor `+0x14C`, count `+0x140`, stride `0x160`, `P0 = 0x002ADA20` |
| Global block | `0x00370728` (`0x60` bytes) | `0x002C8CC8` (`0x60` bytes) |
| Angle wrap in the tick | yes | no |
| Busy 2 in the tick, byte 0 | takes the busy path, device path or swap | not taken (busy 0 only) |
| Busy path | needs the state word below 2 | no state gate |
| Device path | device 10 and query not 2 or 0xFF | device 1; query 1 if word `0x29C400` is 0x64, else query not 2 or 0xFF |
| Setter for the leave (A or B) and the return (C or D) | A and C for kinds below 2 or from 10 to 11 (below 12) | A and C for kinds below 2 or 10 and up |
| Wide cursor kinds | 1, 2 to 9, and 12 and up | 2 to 9 |
| Control word skipped by the cursor | 2 | any nonzero |
| Last item index (`v6f8`) | 3 | 2 |
| Index 0x14 with `m860` 2 | read as 0x13 (window) | not read |
| Detail item rule | `sel440` 1 or 6; `sel48c` nonzero makes the factor 0 | `sel440` 1 |

## 9. Open

- Mutation (`References/scripts/mutate.mjs verify_browser_transition.mjs`) is not complete: the last full count, on the first capture, killed 49 of 120 mutants.
- The two scroll manifest entries (`stim-scroll`, HDD OSD NTSC and PAL) have no capture on disk; the scroll path is not compared.
- Setter A (`0x00252DD8`, ROM `0x0024C838`) is in the verifier but no capture reaches it.
- Circle leave start frame: the verifier counts 25 ticks (NTSC) and 20 (PAL); whether the `circleStart` frame makes the 26th and 21st is not compared.
- ROM 2.30's camera block (`0x0029BCF0`, `browser-icon-draw.md`) is not probed by this verifier, so its `(0, 0, 0, 1)` is not checked on ROM 2.30.
