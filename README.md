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

CrystalOSD runs the PS2's OSDSYS as a native Windows app: twelve glass rods around a sphere, seven orbs leaving trails, the framebuffer refracted through the blocks, System Configuration with its glass cubes, the Version page, the boot intro, and the sound, all on your local time at 59.94 Hz. It reads the console's own resource files and draws what **HDD OSD 1.10U** draws.

The behaviour was measured from the console's code, bit for bit, on branch [`native`](https://github.com/JeanxPereira/CrystalOSD/tree/native): the faithful port, with its measurements, verifiers and tests. `main` is the same program written as a modern PC application, and is held to `native`'s picture and sound.

<p align="center">
  <img src="docs/screenshots/native-640x448.png" width="49%" alt="The clock at the NTSC frame's 640x448">
  <img src="docs/screenshots/native-4x-msaa4.png" width="49%" alt="The clock at x4 with MSAA 4x">
</p>

## How it is checked

The golden gate replays a scripted session headless and hashes every frame's scene, pixels and audio against a recorded run. A change that moves a hash without a known cause is a failure.

## The code

<p align="center"><img src="docs/assets/stack.svg" alt="Core, Assets, Scene, Render beside Audio, and the App, pulled apart" width="100%"></p>

The **Scene** is plain C++ with no Vulkan: state, camera, text, menus, the opening and the Browser, one frame description per logic frame. **Render** executes that frame. **Assets** decodes the console's raw files at each start (ROMDIR, the HDD container decrypt, Expand). **Audio** runs the EE sound queue, the IOP driver and the SPU2.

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
| `--text console\|vector` | The console's bitmap glyphs (the default, and what the golden always uses), or the Latin glyphs redrawn from TeX Gyre Heros as distance fields, crisp at any output size |
| `--picture 4:3\|640x448\|16:9\|fill` | The picture's shape: the console's 4:3 on 480 lines (the default), the square 640x448 pixels, 16:9 drawn wider (854 pixels across), or wide enough to fill the window; overrides the panel's choice |
| `--resolution native\|window\|x2\|x4` | The frame's pixel size: 448 lines, the size it is shown at in the window (1:1 when the picture fills it), or two or four times 448 lines; overrides the panel's choice |
| `--window WxH` | The window's size at start |
| `--golden record\|check <file>` | Record or check the golden frames (`--golden-route browser --card1 <card.ps2>` for the Browser) |
| `--soak N`, `--validate on\|sync` | An unattended session; Vulkan validation, off unless asked (`sync` adds synchronization checks) |

Settings live in `%LOCALAPPDATA%/CrystalOSD/settings.json`.

## Tests

```powershell
tools	est.ps1
```

## License

CrystalOSD is free software under the [GNU General Public License v3.0](LICENSE). It covers this code only: the console's data in `Resources/` is Sony's. `Fonts/TeXGyreHeros-Regular.otf` (the vector text) is TeX Gyre Heros, under the [GUST Font License](Fonts/GUST-FONT-LICENSE.txt); `ThirdParty/stb_truetype.h` and `stb_image.h` are public domain. CrystalOSD is an independent project and is not affiliated with Sony Interactive Entertainment. Successor of [CrystalClockVK](https://github.com/JeanxPereira/CrystalClockVK-Legacy) and of the [decompilation](https://github.com/JeanxPereira/CrystalOSD-Decomp-Legacy).

---

<p align="center">
  Made by <a href="https://github.com/JeanxPereira">JeanxPereira</a>
</p>
