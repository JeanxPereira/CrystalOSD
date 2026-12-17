# CLAUDE.md

## What CrystalOSD is

The PlayStation 2 OSDSYS (the Crystal Clock, the menus, the opening, the Browser) as a native
Windows program in C++26 and Vulkan 1.4: an SDL3 window on local time at 59.94 Hz. It reads the
console's raw resource files from `Resources/` and draws what HDD OSD 1.10U draws.

Branch `native` is the faithful port: measured from the console bit for bit, with its facts,
verifiers and tests. `main` is the same program written as a modern PC application. `native` is
the reference for behaviour and is never changed from here.

## The rules

1. Same picture, same sound. Golden before and after every app change: every check below passes
   on Debug and Release.
2. A difference with no known cause is a failure, never a tolerance.
3. A question about what the console does is answered by running `native`, or by its `facts/`.
4. Long commands run in the background; never poll (a hook refuses `sleep`).
5. Commit only when Jean asks; explicit paths; never push without his word; never any
   attribution to Claude or AI.
6. The only Sony data in git is the raw resource files in `Resources/`. Baselines, memory cards
   and captures stay outside git.
7. English only; zero comments except arithmetic that the code alone does not explain; PascalCase
   files and types.

## Layers

| Layer | Role |
|---|---|
| `Source/Scene/` | Plain C++, no Vulkan: state, camera, rods, orbs, text, menus, cubes, the opening, the Browser. One `scene::Frame` per frame |
| `Source/Render/` | `Device` and `NativeRenderer` (executes a `scene::Frame`: hardware blend, MSAA, any resolution) |
| `Source/Assets/` | The console's raw resource files decoded (ROMDIR, HDD container decrypt, Expand), the BIOS extractor. No Vulkan |
| `Source/Audio/` | The EE sound queue, the IOP sound driver and the SPU2; live output through SDL3 |
| `Source/App/` | `CrystalOSD.exe`: window, host inputs (`settings.json`, local time), cold start, logic, debug panel, screens, boot chain, golden |
| `Source/Core/` | VMA and stb_image units |

## Build, run, check

- Clang 23, C++26, LLD, Ninja Multi-Config, CMake 4.2+, Vulkan SDK (`glslc`). `tools/build.ps1`
  enters the VS dev shell (Windows SDK) and runs the presets.
- App: `tools/build.ps1 configure app`, `tools/build.ps1 build app-debug|app-release` → `bin/CrystalOSD.exe`.
- Tests: `tools/test.ps1` (configures, builds and runs the tests preset).
- `bin/CrystalOSD.exe --soak 10 --validate sync`: 0 validation errors. `--skip-boot` starts at the menu.
- Golden, recorded with `record` and compared with `check`; baselines are per machine, under `out/golden/`:
  - `--golden check <file>` (boot, menus, Version, System Configuration, the clock)
  - `--golden check <file> --golden-output x2-msaa4`
  - `--pal --golden check <file>`
  - `--golden-route browser --card1 <card.ps2> --golden check <file>` (a card's page and a save's detail)
- `--golden-compare pixels` on a `check`: the scene hash is ignored, pixels, sound and frame number stay exact (for changes that restate the scene without moving a pixel).
- Pictures: add `--golden-pictures <file>` to a golden run and `record` also stores every frame, while `check`
  compares the pictures instead of the scene, pixel and sound hashes (the sound is checked by the main golden). `--golden-tolerance <channel>,<pixels>` (default
  `2,0`): a pixel is off when a colour channel differs by more than `channel`, a frame fails with more than
  `pixels` such pixels. The reference pictures were recorded from the faithful port and live in
  `D:/CodingProjects/CrystalOSD-Data/golden/native/`, outside git; a failing frame is written to `out/golden/different/`.

## Commits

`Type(Scope): Imperative description`, at most 72 characters; body explains why.
Types `Fix Feat Refactor Perf Build Docs`; Scopes `Core Renderer Scene App Assets Audio Shaders CI Project`.
