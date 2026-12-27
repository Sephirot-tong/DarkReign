# Dark Reign Reconstruction

A C++ reconstruction of the *Dark Reign: The Future of War* and *Rise of the Shadowhand* (v1.4) engine powered by SDL2 and OpenGL / OpenGL ES 2.0. It runs natively on **Windows (x64)**, **Linux (x86_64 & ARM64)**, and **ARM64 Linux handhelds (PortMaster)** using assets from an owned copy of the official English **GOG v1.4** release.

| Main Menu | Gameplay | Display Settings |
| :---: | :---: | :---: |
| ![Dark Reign main menu](images/mainmenu.png) | ![Dark Reign gameplay](images/gameplay.png) | ![Dark Reign display settings](images/displaysettings.png) |

## Highlights

- **Faithful v1.4 Engine:** Preserves classic gameplay, campaigns, map editor, Smacker cutscenes, and music/SFX playback.
- **Modern Display & Scaling:** Resizable window and borderless fullscreen (`Alt+Enter`), dynamic gameplay resolution, and GPU pixel-art scaling filters (**2xSaI**, **2xBRZ**, **HQ4x**).
- **In-Game Settings Menu:** Unified **Gameplay**, **Audio**, and **Display** tabs persisted to `TACTICS.CFG`.
- **Cross-Platform Multiplayer:** Lockstep multiplayer verified across Windows, Linux, and ARM64 handhelds.
- **Handheld Ready:** Native PortMaster build with GLES 2.0 GPU palette rendering and gamepad/touch support.

---

### Enhanced Visuals

This macOS build incorporates [visual preview 5](https://github.com/DragDay7/DarkReign/commit/08b9b8e20ae52f467171768d73402b90be512f12) from the upstream `enchanced-visuals` branch. In the main menu, open **Settings → Display**, change **Enhanced Visuals** below **Brightness** to **ON**, and click **Apply**. The setting applies to both campaigns. Vehicle headlights and powered radar searchlights appear at dusk.

| Enhanced Visuals OFF | Enhanced Visuals ON |
| :---: | :---: |
| ![First Freedom Guard mission with original lighting](images/freedom-01-night-enhanced-off.png) | ![The same scene at night with a radar searchlight and vehicle headlights](images/freedom-01-night-enhanced-on.png) |

## Game Assets & Requirements

No commercial game assets, maps, audio, or original binaries are included in this repository. You need a legitimately owned copy of the official English **GOG v1.4** release of *Dark Reign + Expansion*.

- At startup, `dkreign-re` reads static data tables directly from the original `dkreign.exe` without executing it.
- Both official English GOG v1.4 executables (the packed original and GOG's updated executable) are supported.
- Running a standalone build requires `dkreign.exe`, `TACTICS.CFG`, `dark/`, `music/`, and optional `servers.dat` in the game directory (or `gamedata/` on Linux and macOS).

---

## Settings & Runtime Options

All user preferences are configured from **Game Settings** in the main menu and saved to `TACTICS.CFG`.

- **Display:** Choose **Resolution**, **Display Mode** (Windowed / Borderless / Fullscreen), **Screen**, **Scale** (`1x`–`4x`), and **Scaling Filter** (**OFF**, **2xSaI**, **2xBRZ**, **HQ4x**).
  - Gameplay resolution adapts to the drawable size at the chosen pixel scale; menus and movies render at 640×480 and scale to fit.
  - **Enhanced Visuals** defaults to **OFF**. Turn it on for smoother motion, weather, vehicle tracks, water spray and combat lighting. Welding sparks and a rising sweep mark construction and upgrades. Medics, mechanics, boost units and freighters each have distinct effects.
  - With **Enhanced Visuals** on, arrows at the edge of the map view point to your forces taking fire offscreen. Pan to the hit to clear an arrow. A glint travels up the power bar, and bubbles rise through stored water. The white line marks demand. Yellow and red warn of power shortages.
  - Wind lifts sand and snow, leaves tumble from jungle trees and small ripples spread across open water. Shock Waves split the ground and throw up debris. Temporal Rift lightning can strike units and buildings caught in the vortex. When an HQ falls, a ball of energy rises from the ruins, stretches into a beam and expands into a fireball.
  - The desktop version adds shoreline foam, reflections and layered snowfall. At dusk, vehicle headlights and searchlights on your powered radar buildings come on. Both Imperium HQ searchlights follow their antennas through each upgrade. Amber docking lights turn cyan and pulse toward the exit while a factory builds a unit.
  - Pixel-art filters run on the GPU and apply only when upscaling (`2xBRZ` is omitted on PortMaster for performance).
  - Press `Alt+Enter` at any time to toggle borderless fullscreen.
  - CLI flags `--linear` and `--nearest` choose texture sampling when **Scaling Filter** is **OFF** (default: `--nearest`).
- **Gameplay:** Configure **Game Speed**, **Scroll Speed**, **Edge Scroll**, **Mouse Capture**, and **Run in Background**.
  - When **Mouse Capture** is enabled in windowed mode, middle-click temporarily releases the cursor; clicking inside the window recaptures it.
  - **Run in Background** keeps single-player matches running when the window loses focus (multiplayer always continues in the background to prevent disconnects).
- **Audio:** Independent **Sound Effects** and **Music** volume sliders.

## Building from Source

### Windows (x64)

**Prerequisites:** Desktop OpenGL 2.1+ driver, Python 3.11+, CMake 3.24+, Visual Studio 2022 (C++ tools & Windows SDK, or Ninja), and an owned GOG v1.4 installation.

```powershell
# Stage assets into runtime/future-of-war (original install is untouched) and build
py -3 -B tools/project.py setup --install 'C:\Games\Dark Reign' --target darkreign --parallel 1

# Run the reconstructed executable
py -3 -B tools/project.py run --mode native
```

To build a standalone release package in `artifacts/dist/darkreign/` (`dkreign-re.exe`, `README-RUN.txt`, `SHA256SUMS.txt`):

```powershell
py -3 -B tools/project.py package
```

### macOS (Apple Silicon, experimental)

Use Xcode Command Line Tools, native arm64 Homebrew and Python 3.11+. This build uses SDL2 and desktop OpenGL 2.1. Run the following commands from the repository root in a logged-in desktop session.

```sh
brew install cmake ninja pkgconf sdl2 sdl2_mixer
export PKG_CONFIG_PATH="$(brew --prefix readline)/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
python3 -B tools/project.py deps
cmake -S . -B artifacts/build-macos -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build artifacts/build-macos --parallel 8
ctest --test-dir artifacts/build-macos -L macos-smoke --output-on-failure --no-tests=error
```

The smoke tests run without game data. To repeat the window test, run `./artifacts/build-macos/dkreign-re --video-test`. It displays eight color bars, checks the uploaded texture and closes automatically.

To play, place the contents of your English GOG v1.4 installation in the ignored `gog/` directory or replace `gog` below with the directory containing `dkreign.exe`. The staging tool supports both the 2015 soundtrack (tracks 02–11) and the extended layout (02–10 and 12–20). Import once, then run the executable directly on subsequent launches.

```sh
python3 -B ports/portmaster/stage_gog.py gog artifacts/build-macos/gamedata
./artifacts/build-macos/dkreign-re
```

The executable checks for `gamedata/` in the working directory first, then beside the executable. Back up `save/`, `conf/` and any custom maps under `gamedata/dark/scenario/` before removing a build directory. This development build links to Homebrew libraries and requires a local installation of those libraries.

To launch from Finder, build the local app after importing the game data. Run this command again after updating the engine.

```sh
cmake --build artifacts/build-macos --target macos-app --parallel 8
```

Double-click `artifacts/build-macos/Dark Reign.app`. Keep the app beside `gamedata/`, `conf/` and `save/` so it shares the command-line build's assets, preferences and saves. For a shortcut elsewhere, create a Finder alias. The app is signed locally for testing and depends on the Homebrew libraries above.

After staging the game data, you can check both main menus and all 43 campaign maps, including the tutorials. The tests use disposable preferences and saves, open and close SDL windows automatically, and use dummy audio. They check mission initialization, text, simulation and rendering. They skip cinematics and stop before mission completion.

```sh
ctest --test-dir artifacts/build-macos -L campaign-startup --output-on-failure --no-tests=error
```

Prefix the command with `DARKREIGN_TEST_ENHANCED=1` to enable effects in the isolated test profiles and require a GPU overlay frame in each mission.

### Linux (x86_64 & ARM64)

**Prerequisites:** OpenGL ES 2.0 driver, CMake 3.24+, Python 3.11+, and an owned GOG v1.4 installation.

Install build dependencies (Debian / Ubuntu):

```sh
sudo apt install build-essential cmake ninja-build pkg-config python3 git curl libsdl2-dev libsdl2-mixer-dev
```

Fetch pinned dependencies and build:

```sh
python3 -B tools/project.py deps
cmake -S . -B artifacts/build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build artifacts/build-linux --parallel
```

Stage game assets into `artifacts/build-linux/gamedata/` (either copy `dkreign.exe`, `TACTICS.CFG`, `dark/`, `music/`, and optional `servers.dat` manually, or use the staging helper) and run:

```sh
python3 -B ports/portmaster/stage_gog.py /path/to/gog-dark-reign artifacts/build-linux/gamedata
cd artifacts/build-linux
./dkreign-re
```

### PortMaster (ARM64 Handhelds)

Cross-compilation, packaging, and device documentation live in:

- [ports/portmaster/package/BUILD.md](ports/portmaster/package/BUILD.md)
- [ports/portmaster/README.md](ports/portmaster/README.md)

---

## Testing & Verification

**Windows:**

```powershell
ctest --test-dir artifacts/build -C Release --output-on-failure
py -3 -B -m unittest discover -s tests
```

**Linux:**

```sh
ctest --test-dir artifacts/build-linux --output-on-failure
```

For multiplayer diagnostics and the verified cross-platform matrix, see [docs/multiplayer-verification.md](docs/multiplayer-verification.md).

---

## Contributing

This project focuses on preserving the original *Dark Reign* v1.4 experience—bug fixes, portability improvements, and subtle quality-of-life additions are welcome, while major overhauls are out of scope (forks are always welcome). Please read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a pull request.

## Credits

- **DragDay7** — project creator, direction, testing, and maintenance.
- Original *Dark Reign: The Future of War* created by Auran and published by Activision.

> Developed with AI assistance, with human direction, review, and testing.

## License & Legal Notice

The reconstruction code, build system, tests, and tooling in this repository are licensed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`); see [LICENSE](LICENSE). Third-party notices (including vendored `zlib 1.0.4`) are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

*Dark Reign: The Future of War* is a trademark of its respective owners (Activision / Auran). This is an independent preservation and reimplementation project and is not affiliated with or endorsed by Activision or Auran. No commercial game assets, maps, audio, middleware DLLs, original binaries, or extracted binary data tables are distributed in this repository; a legitimately owned copy of the official GOG Dark Reign v1.4 release is required.
