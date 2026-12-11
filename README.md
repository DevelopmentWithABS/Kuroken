<div align="center">

# KUROKEN

**Classic arcade energy. Built from the ground up in C++.**

A 2D fighting game inspired by the golden era of arcade fighters, featuring animated characters, local multiplayer and a custom-built gameplay system powered by SFML.

![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![SFML 3](https://img.shields.io/badge/SFML-3-8CC445?style=flat-square&logo=sfml&logoColor=white)
![CMake](https://img.shields.io/badge/Build-CMake-064F8C?style=flat-square&logo=cmake&logoColor=white)
![Windows](https://img.shields.io/badge/Platform-Windows-555555?style=flat-square)

[Download Game](https://github.com/DevelopmentWithABS/Kuroken/archive/refs/heads/main.zip) · [Features](#features) · [Controls](#controls) · [Build from Source](#build-from-source)

<img src="assets/menu/menu.png" alt="KUROKEN main menu artwork" width="100%">

<sub>New main menu design — available in the updated source code.</sub>

</div>

## About

KUROKEN began as a university Object-Oriented Programming project. Instead of using a commercial game engine, the game brings together C++ and SFML to handle character animations, input, collision detection, game states, audio and visual effects.

Choose your character, challenge the computer or compete against a friend on the same device.

## Features

| | |
| :--- | :--- |
| **Single Player** | Challenge a CPU opponent on Easy, Normal or Hard difficulty. |
| **Local Versus** | Play against a friend using a shared keyboard or supported gamepads. |
| **Character Roster** | Choose from Kyo, Iori and Ryo, each with an extensive animated sprite set. |
| **Arcade Gameplay** | Movement, combos, special abilities, blocking and a configurable match system. |
| **Visual Effects** | Animated backgrounds, particles, dynamic camera movement and impact effects. |
| **Custom Controls** | Rebind keys, configure gamepads and test input directly in the game. |
| **New Main Menu** | Artwork-driven interface, difficulty selection, mouse navigation and animated embers. |

## Play on Windows

1. [Download the repository as a ZIP](https://github.com/DevelopmentWithABS/Kuroken/archive/refs/heads/main.zip).
2. Extract the entire archive.
3. Open `KUROKEN.exe` inside the extracted project folder.

Keep the `assets/` folder alongside the executable. The included Windows executable is statically linked and does not require separate SFML or MinGW runtime DLLs.

> **Build note:** The currently included executable predates the redesigned main menu. To experience the latest menu implementation, build the updated source code using the instructions below.

## Controls

Default keyboard layout:

| Action | Player 1 | Player 2 |
| :--- | :---: | :---: |
| Move | `A` / `D` | `←` / `→` |
| Jump | `W` | `↑` |
| Crouch | `S` / Left Ctrl | `↓` / Right Ctrl |
| Punch | `F` | `,` |
| Kick | `G` | `.` |
| Block | `H` | `/` |

**Shortcuts:** `F1` hitboxes · `F2` input debug · `F3` controls and key test · `M` mute · `Esc` back/menu

The updated main menu supports mouse selection and keyboard navigation. Character and match selection use the on-screen keyboard instructions. Control preferences are saved in `controls.cfg`.

## Build from Source

### Requirements

- C++17-compatible compiler
- [CMake](https://cmake.org/download/) 3.16 or newer
- [SFML 3](https://www.sfml-dev.org/download/) with static Graphics, Window, System and Audio libraries
- On Windows, a MinGW compiler compatible with your chosen SFML package

### Windows (MinGW)

Open Command Prompt and clone the repository (or extract the downloaded ZIP):

```cmd
git clone https://github.com/DevelopmentWithABS/Kuroken.git
cd Kuroken
```

If your compiler is not already on PATH, add its `bin` directory. The following example assumes the compiler and SFML are installed in `C:\mingw64` and `C:\SFML`:

```cmd
set "PATH=C:\mingw64\bin;%PATH%"
g++ --version
cmake --version
```

Configure and compile the Release build:

```cmd
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DSFML_DIR=C:/SFML/lib/cmake/SFML
cmake --build build -j 4
```

Adjust the SFML directory if it is installed elsewhere. Use the same compiler version and architecture that the SFML package was built with.

Copy the newly compiled executable into the project root before launching it, so the game can locate its assets:

```cmd
copy /Y build\KUROKEN.exe KUROKEN.exe
KUROKEN.exe
```

To inspect the DLL imports of the resulting executable:

```cmd
objdump -p KUROKEN.exe | findstr /C:"DLL Name"
```

Normal Windows system DLLs are expected. With the matching static SFML libraries, external SFML and MinGW runtime DLLs should not be required.

## Behind the Game

```text
Kuroken/
├── assets/
│   ├── backgrounds/      Arena artwork
│   ├── characters/       Animated character sprites
│   ├── menu/             Main menu artwork
│   └── sounds/           Music and sound effects
├── src/                  C++ game systems
├── tools/                Asset processing utilities
├── CMakeLists.txt        Build configuration
├── controls.cfg          Player bindings
├── DOCUMENTATION.md      Technical reference
└── KUROKEN.exe           Windows executable
```

The game uses encapsulated classes, inheritance and runtime polymorphism to separate the game loop, fighters, animations, rendering and input. Human and CPU controllers share an abstract interface, allowing the same character system to work across both game modes.

For a deeper look at the implementation, see [DOCUMENTATION.md](DOCUMENTATION.md). The build instructions in this README reflect the current CMake configuration.

## Development

KUROKEN is an evolving student project. The next areas of development include additional arenas, improved loading performance, interface refinements and automated build verification.

## Credits & Asset Notice

Developed as a collaborative university OOP project. Built with [SFML](https://www.sfml-dev.org/) and [stb_image](https://github.com/nothings/stb).

Character artwork is inspired by *The King of Fighters*. Third-party characters, artwork, audio and trademarks remain the property of their respective rights holders. The repository does not currently include a license or complete asset attribution; permission for redistribution or commercial use should be verified separately.

---

<div align="center">

**KUROKEN** — The arcade spirit, in every frame.

</div>
