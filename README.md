<div align="center">

# KUROKEN

**Arcade fighting, built in C++**

A 2D fighting game with animated fighters, local versus, CPU matches, training and an arcade ladder. Built with C++17 and SFML 3.

[![Windows build](https://github.com/DevelopmentWithABS/Kuroken/actions/workflows/windows-build.yml/badge.svg)](https://github.com/DevelopmentWithABS/Kuroken/actions/workflows/windows-build.yml)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![SFML 3](https://img.shields.io/badge/SFML-3-8CC445?style=flat-square)
![CMake](https://img.shields.io/badge/CMake-Build-064F8C?style=flat-square&logo=cmake&logoColor=white)

[Play on Windows](#play-on-windows) · [Features](#features) · [Controls](#controls) · [Build from source](#build-from-source)

<img src="assets/menu/menu.png" alt="KUROKEN main menu artwork" width="100%">

</div>

## Features

- **Arcade ladder** — Play three matches against opponents selected from the roster.
- **Training** — Practice against a stationary dummy with an unlimited timer. Press `F7` to reset positions and health.
- **Versus and CPU** — Play locally or choose an Easy, Normal or Hard CPU opponent.
- **Arenas** — London, Hong Kong, Tokyo and Kyoto. The three newer arenas feature two rows of cheering spectators and looping scenery animation.
- **Controls** — Navigate menus with keyboard, mouse or a compatible gamepad. Rebind player inputs with `F3`.
- **Stage animation** — Hong Kong’s harbor water and flags move, a train crosses Tokyo’s neon skyline, and snow blows through the Kyoto shrine scene. The fighting floor stays fixed.
- **Match tools** — Pause, view move lists, adjust audio and display settings, and review match results.

## Arena preview

<div align="center">
<img src="docs/media/arena-preview.gif" alt="Animated preview of Harbor Dusk, Neon Rooftop and Winter Shrine artwork" width="720">
<br><sub>Animated arena backgrounds</sub>
</div>

## Play on Windows

1. Open the [Windows build workflow](https://github.com/DevelopmentWithABS/Kuroken/actions/workflows/windows-build.yml).
2. Open a successful run and download the **KUROKEN-Windows-x64** artifact.
3. Extract the downloaded artifact, then extract `KUROKEN-Windows-x64.zip`.
4. Run `KUROKEN.exe` from the extracted folder. Keep `assets/` and `controls.cfg` beside it.

The repository's older `KUROKEN.exe` may predate these changes. Use the new build artifact after the workflow succeeds.

## Controls

| Action | Player 1 | Player 2 |
| :--- | :---: | :---: |
| Move | `A` / `D` | `←` / `→` |
| Jump | `W` | `↑` |
| Crouch | `S` / Left Ctrl | `↓` / Right Ctrl |
| Punch | `F` | `,` |
| Kick | `G` | `.` |
| Block | `H` | `/` |

| Shortcut | Action |
| :--- | :--- |
| `Esc` | Back or pause |
| `F3` | Controls and input test |
| `F4` | Modes and settings on the title screen |
| `F6` | Move list |
| `F7` | Reset training |
| `F1` / `F2` | Hitboxes / input debug |
| `M` | Mute |
| `Tab` | Cycle arenas during a match |

The move list shows each player's current keyboard bindings. On a standard Xbox-style gamepad, use the stick or D-pad to navigate, A to select, B to go back and Start to pause. Button numbering can vary by device.

## Build from source

### Windows with Visual Studio 2022

Install Git, CMake 3.20 or newer, and Visual Studio 2022 with **Desktop development with C++**. Open PowerShell in the project folder.

```powershell
git clone --branch 2025.10.17 --depth 1 https://github.com/microsoft/vcpkg.git "$env:USERPROFILE\vcpkg-kuroken"
& "$env:USERPROFILE\vcpkg-kuroken\bootstrap-vcpkg.bat" -disableMetrics

$VcpkgRoot = Join-Path $env:USERPROFILE "vcpkg-kuroken"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
  "-DCMAKE_TOOLCHAIN_FILE=$VcpkgRoot/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\tools\package_windows.ps1
```

The package is written to `build/packages/KUROKEN-Windows-x64.zip`. Extract it and run the executable from the extracted folder. The first dependency build can take several minutes.

### Rules tests without SFML

```sh
cmake -S . -B build-tests -DKUROKEN_BUILD_GAME=OFF
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

A separate test decodes the three arena GIFs using the same decoder as the game.

For another SFML 3 installation, configure CMake with its package location if needed. Set `KUROKEN_STATIC_SFML=OFF` when using shared libraries.

## Project structure

```text
assets/
  backgrounds/       Animated GIF arenas and other backgrounds
  characters/        Animated fighter sprites
  menu/              Title artwork
  sounds/            Music and effects
src/                 Game, UI, input and audio
tests/               Automated rules tests
tools/               Windows packaging script
docs/media/          Arena preview
art/arena-plates/    Source art for the new GIFs
.github/workflows/   Windows build and tests
```

## Rebuild the arena GIFs

The supplied GIFs work without extra tools. To regenerate them from the source art, install Node.js 18+ and ImageMagick 7, then run `node tools/build_arena_gifs.mjs` from the project folder. This replaces the three generated GIFs in `assets/backgrounds/`.

## Credits and asset notice

KUROKEN began as a collaborative university OOP project. Built with [SFML](https://www.sfml-dev.org/) and [stb_image](https://github.com/nothings/stb). The three added arena illustrations and spectator artwork were generated and animated for this update.

Character artwork is inspired by *The King of Fighters*. Third-party characters, artwork, audio and trademarks belong to their respective rights holders. Verify permissions before redistributing or using those assets commercially.

---

<div align="center"><strong>KUROKEN</strong></div>
