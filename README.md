<p align="center">
  <img src=".github/AppIcon.png" alt="AppIcon" width="256" height="256">
  <h1 align="center">CrystalOSD</h1>
  <p align="center">
    <strong>The PlayStation 2 system menu (the Crystal Clock, the menus, the boot intro, the Browser) rebuilt in native C++26 and Vulkan.</strong>
  </p>
  <p align="center">
    <a href="https://github.com/JeanxPereira/CrystalOSD/actions/workflows/build.yml"><img src="https://github.com/JeanxPereira/CrystalOSD/actions/workflows/build.yml/badge.svg" alt="Build Status"></a>
    <img src="https://img.shields.io/badge/platform-Windows%2011-blue" alt="Platform">
    <img src="https://img.shields.io/badge/C%2B%2B-26-00599C?logo=cplusplus" alt="C++26">
    <img src="https://img.shields.io/badge/Clang-23-262D3A?logo=llvm" alt="Clang 23">
    <img src="https://img.shields.io/badge/CMake%204%20%2B%20Ninja-064F8C?logo=cmake" alt="CMake + Ninja">
    <img src="https://img.shields.io/badge/Vulkan-1.4-AC162C?logo=vulkan" alt="Vulkan 1.4">
  </p>
</p>

---

CrystalOSD runs the PS2's OSDSYS as a native Windows app: twelve glass rods around a sphere, seven orbs leaving trails, the framebuffer refracted through the blocks, System Configuration with its glass cubes, the Version page, the boot intro, the Browser, and the sound, all on your local time at 59.94 Hz. It reads the console's own resource files and draws what **HDD OSD 1.10U** draws.

The behaviour was measured from the console's code, bit for bit, on branch [`native`](https://github.com/JeanxPereira/CrystalOSD/tree/native): the faithful port, with its measurements, verifiers and tests. `main` is the same program written as a modern PC application. By default it draws `native`'s picture and plays its sound, and the golden gate holds it to that; on top of it, it offers what a PC monitor and sound card can do.

<p align="center">
  <img src="docs/screenshots/clock-16x9.jpg" width="100%" alt="The clock in 16:9 at 1920x1080, drawn at the window's own size">
</p>

## What main adds

- **True widescreen.** 16:9 draws a frame 854 pixels wide, and *fill* takes the window's shape (768 at 16:10, 1146 at 3440x1440). The 3D shows more at the sides instead of being stretched, and the date, the time, the hints and the Browser's titles move out to the edges.
- **Drawn at the window's size.** At `--resolution window` the frame is rendered at the size it is shown, so 1920x1080 is drawn at 1920x1080 and copied 1:1, with MSAA if asked.
- **Vector text, as an option.** The console's Latin glyphs redrawn from TeX Gyre Heros, the Helvetica family the console's font belongs to, as distance fields: same placement, colours and outline, sharp at any size.
- **A modern picture, as an option.** `--graphics modern` turns on four parts, each also on its own: 16 bits a colour channel with a dithered output, so gradients show no bands; textures sampled through mipmaps, so the orbs and sprites keep round, clean edges; supersampling, the frame drawn at twice the window's size and shown halved; and smooth motion, every refresh of a 75, 120 or 144 Hz display showing the scene between the last two 59.94 Hz frames.
- **Clean sound, as an option.** The SPU2's 4-point Gaussian interpolation replaced by a cubic: same mix, less high-frequency loss.
- **Lighter.** The rods and cubes are transformed on the GPU, the SPU2 mix costs a third less CPU, sample for sample, and the sound stops being computed while it is muted.

<p align="center">
  <img src="docs/screenshots/configuration-21x9.jpg" width="100%" alt="System Configuration at 3440x1440: the cubes and rods fill the width, the hints sit at the edges">
</p>

<p align="center">
  <img src="docs/screenshots/browser-16x9.png" width="49%" alt="A save's detail page in the Browser at 16:9">
  <img src="docs/screenshots/text-console-vector.png" width="49%" alt="The Version page's text at 1080 lines: the console's glyphs above, the vector glyphs below">
</p>

## Widescreen

<p align="center"><img src="docs/screenshots/widescreen-16x9.jpg" alt="System Configuration at 16:9: the dashed lines mark the console's 4:3 frame, the shaded sides are what the wider frame adds" width="100%"></p>

The dashed lines mark the console's 4:3 frame; the shaded sides are what 16:9 adds.

The console drew a 640-pixel frame. The OSD's 2D layout stays 640 wide and is centred; every draw says where it belongs (the frame, the centre, the left or the right edge), and the 3D camera is horizontal-plus, so a wider frame sees more of the scene. Whatever feeds the console's logic, such as the opening's random numbers and the text clip, is still computed on 640, so the session plays out the same at any width. At 640 every offset is zero, and `--golden-shape 16:9` checks that the centre 640 columns of a 16:9 run match the 4:3 pictures, apart from what the wider frame shows by design.

## How it is checked

The golden gate replays a scripted session headless and hashes every frame's scene, pixels and audio against a recorded run, at 4:3 and on the console's text and sound. A change that moves a hash without a known cause is a failure.

## The code

<p align="center"><img src="docs/assets/stack.svg" alt="Core, Assets, Scene, Render beside Audio, and the App, pulled apart" width="100%"></p>

The **Scene** is plain C++ with no Vulkan: state, camera, text, menus, the opening and the Browser, one frame description per logic frame, at any frame width. **Render** executes that frame. **Assets** decodes the console's raw files at each start (ROMDIR, the HDD container decrypt, Expand). **Audio** runs the EE sound queue, the IOP driver and the SPU2.

<p align="center"><img src="docs/assets/frame.svg" alt="Each logic frame: host inputs drive the scene, which feeds the renderer and queues the sound commands" width="100%"></p>

## Build and run

Requires Windows 11, LLVM/Clang 23, Visual Studio 2026 (for the Windows SDK and Ninja), CMake 4.2+ and the Vulkan SDK 1.4.

```powershell
git clone --recursive https://github.com/JeanxPereira/CrystalOSD.git
cd CrystalOSD
tools\build.ps1 configure app
tools\build.ps1 build app-release
bin\CrystalOSD.exe
```

The console's raw resource files (`TEXIMAGE`, `FNTOSD`, `SNDIMAGE`, `ICOIMAGE`, `JISUCS`, `SKBIMAGE`, `hddosd.elf`) are in `Resources/`, as the OSD loads them; `--bios <rom.bin>` or `--resources <dir>` takes your own.

| Flag | Does |
|---|---|
| `--skip-boot`, `--clock` | Start at the main menu, or at the clock alone |
| `--pal`, `--language N`, `--aspect N` | Video mode and console settings for this run |
| `--sound console\|clean` | The SPU2's Gaussian interpolation (the default, and what the golden always uses), or a cubic one with less high-frequency loss |
| `--text console\|vector` | The console's bitmap glyphs (the default, and what the golden always uses), or the Latin glyphs redrawn from TeX Gyre Heros as distance fields, crisp at any output size |
| `--graphics console\|modern\|deep,smooth,supersampled,motion` | The console's picture (the default, and what the golden uses unless asked), all four modern parts, or the parts named: 16-bit dithered colour, mipmapped textures, supersampling, smooth motion; overrides the panel's choice |
| `--picture 4:3\|640x448\|16:9\|fill` | The picture's shape: the console's 4:3 on 480 lines (the default), the square 640x448 pixels, 16:9 drawn wider (854 pixels across), or wide enough to fill the window; overrides the panel's choice |
| `--resolution native\|window\|x2\|x4` | The frame's pixel size: 448 lines, the size it is shown at in the window (1:1 when the picture fills it), or two or four times 448 lines; overrides the panel's choice |
| `--window WxH` | The window's size at start |
| `--golden record\|check <file>` | Record or check the golden frames (`--golden-route browser --card1 <card.ps2>` for the Browser, `--golden-shape 16:9` for the widescreen centre check) |
| `--soak N`, `--validate on\|sync` | An unattended session; Vulkan validation, off unless asked (`sync` adds synchronization checks) |

Settings live in `%LOCALAPPDATA%/CrystalOSD/settings.json`.

## Tests

```powershell
tools\test.ps1
```

## License

CrystalOSD is free software under the [GNU General Public License v3.0](LICENSE). It covers this code only: the console's data in `Resources/` is Sony's. `Fonts/TeXGyreHeros-Regular.otf` (the vector text) is TeX Gyre Heros, under the [GUST Font License](Fonts/GUST-FONT-LICENSE.txt); `ThirdParty/stb_truetype.h` and `stb_image.h` are public domain. CrystalOSD is an independent project and is not affiliated with Sony Interactive Entertainment. Successor of [CrystalClockVK](https://github.com/JeanxPereira/CrystalClockVK-Legacy) and of the [decompilation](https://github.com/JeanxPereira/CrystalOSD-Decomp-Legacy).

---

<p align="center">
  Made by <a href="https://github.com/JeanxPereira">JeanxPereira</a>
</p>
