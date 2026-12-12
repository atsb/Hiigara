<div align="center">

<img src="android/app/src/main/res/drawable-nodpi/hiigara_store_icon.png" alt="Hiigara" width="140" />

# Hiigara

**A modern, enhanced, 64-bit cross-platform port of the original 1999 *Homeworld*.**

[![Build Hiigara](https://github.com/atsb/Hiigara/actions/workflows/build.yml/badge.svg)](https://github.com/atsb/Hiigara/actions/workflows/build.yml)
![Platforms](https://img.shields.io/badge/platforms-Windows%20%7C%20Linux%20%7C%20macOS%20%7C%20Android-1f6feb)
![Engine](https://img.shields.io/badge/stack-SDL3%20%7C%20OpenAL%20Soft%20%7C%20OpenGL%20%7C%20FFmpeg-d97706)
![License](https://img.shields.io/badge/license-REULA-555555)

*Built for technical accuracy, modern hardware, and faithful preservation of the classic 3D space RTS.*

[Features](#features) · [Supported Platforms](#supported-platforms) · [Game Data](#game-data) · [Quick Start](#quick-start) · [Graphics Tuning](#graphics-tuning) · [Android](#android) · [Building from Source](#building-from-source) · [Legal](#legal--licensing)

</div>

---

## Features

- **Native 64-bit SDL3 Engine** — Clean C11/C++ CMake build targeting modern 64-bit desktop and mobile platforms, with automatic build-time KAS mission script compilation (`tools/kas2c`).
- **Enhanced Cinematic OpenGL Renderer** — Native GLSL/FBO post-processing pipeline (`HW_RENDER_ENHANCEMENTS`) featuring:
  - HDR rendering with auto-exposure, adaptation, and configurable emissive boost
  - Multi-stage Bloom with tunable strength, threshold, and soft knee
  - MSAA anti-aliasing, VSync, texture mipmaps, and up to 16× anisotropic filtering
  - Soft particles, engine halos, dynamic weapon lighting, and environment/star lighting
  - Extended object detail (`ObjectDetailMultiplier`) and draw distance (`RenderDistanceMultiplier`)
- **Aspect-Correct Widescreen UI Scaling** — Preserves the original 640×480 frontend artwork at sharp, proportional dimensions on modern widescreen displays independently of the 3D render resolution.
- **OpenAL Soft Audio** — Clean low-latency stereo PCM audio streaming via OpenAL Soft across every platform.
- **Original Bink Cutscene Playback** — Native `.bik` animatic decoding and playback powered by FFmpeg (`HW_MOVIES`), supported on desktop and Android.
- **Native Android Port** — Full Android 8.0+ (`arm64-v8a` & `x86_64`) app with a Homeworld-styled game-data importer launcher, OpenGL ES compatibility renderer, OpenAL Soft audio, FFmpeg Bink playback, and USB/Bluetooth mouse & keyboard controls.
- **Optional LAN Multiplayer** — Toggleable `SDL3_net` LAN networking (`HW_NETWORK=ON`).

---

## Supported Platforms

Every push, pull request, and `v*` tag is built automatically via [GitHub Actions](.github/workflows/build.yml):

| Platform | Architecture | Renderer | Audio | Cutscenes | Build System |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Windows** | `x64` | OpenGL + GLSL/FBO | OpenAL Soft | FFmpeg (`.bik`) | CMake + MSVC + vcpkg |
| **Linux** | `x86_64` | OpenGL + GLSL/FBO | OpenAL Soft | FFmpeg (`.bik`) | CMake + Ninja + apt / vcpkg |
| **macOS** | `arm64` | OpenGL + GLSL/FBO | OpenAL Soft | FFmpeg (`.bik`) | CMake + Ninja + Homebrew / MacPorts |
| **Android** | `arm64-v8a`, `x86_64` | OpenGL ES | OpenAL Soft | FFmpeg JNI (`.bik`) | Gradle + Android NDK + vcpkg |

Prebuilt release packages are attached automatically on tagged [Releases](https://github.com/atsb/Hiigara/releases):
- `hiigara-windows-x64.zip`
- `hiigara-linux-x86_64.tar.gz`
- `hiigara-macos-arm64.tar.gz`
- `hiigara-android.apk`

---

## Game Data

> [!IMPORTANT]
> Hiigara does **not** include copyrighted *Homeworld* assets. You must supply your own game files from an original *Homeworld* CD installation or *Homeworld Classic* (included with the *Homeworld Remastered Collection*).

Place the following files together in a single directory:

| File / Folder | Required | Notes |
| :--- | :---: | :--- |
| `Homeworld.big` | Yes | Core game archive (case-insensitive on Android) |
| `HW_Comp.vce` | Yes | Voice audio bank |
| `HW_Music.wxd` | Yes | Soundtrack archive |
| `Update.big` | Original CD only | Required when using the original 1.05 retail patch |
| `Movies/` | Optional | Original `.bik` cutscene videos |

---

## Quick Start

Point the `HW_Data` environment variable to your game data folder and launch `hiigara`:

**Windows (PowerShell):**
```powershell
$env:HW_Data = 'C:\Games\Homeworld\Data'
.\hiigara.exe
```

**Linux / macOS:**
```sh
HW_Data=/path/to/Homeworld/Data ./hiigara
```

---

## Graphics Tuning

Hiigara ships with cinematic defaults in [`Homeworld.cfg`](Homeworld.cfg) under `[graphics options]`. You can tune them to taste:

| Option | Default | Description |
| :--- | :---: | :--- |
| `AntiAliasing` | `4` | MSAA sample count (`0`, `2`, `4`, `8`) |
| `VSync` | `1` | Vertical sync (`0` off, `1` on) |
| `HDR` / `HDRAutoExposure` | `1` / `1` | High-dynamic-range rendering and automatic exposure adaptation |
| `HDRExposure` / `HDREmissive` | `0.65` / `1.4` | Base scene exposure and emissive intensity multiplier |
| `Bloom` / `BloomStrength` | `1` / `0.30` | Glow post-processing toggle and intensity |
| `SoftParticles` / `EngineHalos` | `1` / `1` | Depth-blended particles and ship thruster halos |
| `WeaponLighting` | `1` | Dynamic illumination from weapons fire |
| `TextureMipmaps` / `TextureAnisotropy` | `1` / `16` | Mipmap generation and anisotropic filtering level |
| `ObjectDetailMultiplier` | `6` | Ship LOD detail distance scale |
| `RenderDistanceMultiplier` | `2` | Maximum scene draw distance multiplier |

---

## Android

1. Install `hiigara-android.apk` on an Android 8.0+ (API 26) ARM64 device or x86-64 emulator/Chromebook.
2. Open **Hiigara** and use the built-in launcher to select the folder containing your game files (`Homeworld.big`, `HW_Comp.vce`, `HW_Music.wxd`, optional `Update.big`, and `Movies/`).
3. The launcher copies game data into app-private storage while keeping your saves and settings separate so re-importing never wipes progress.
4. Play in landscape with a **USB or Bluetooth mouse and keyboard** using the standard desktop hotkeys, scroll-wheel zoom, and right-button camera controls.

---

## Building from Source

Hiigara uses **CMake 3.25+**, **Git**, and a 64-bit C11/C++ toolchain. On Windows and Linux, missing dependencies can be fetched automatically via vcpkg.

**Windows (Visual Studio + x64):**
```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
```

**Linux (Ninja):**
```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

**macOS (Homebrew + Ninja):**
```sh
brew install cmake ninja pkg-config sdl3 openal-soft ffmpeg
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DHW_AUTO_DEPENDENCIES=OFF \
  -DCMAKE_PREFIX_PATH="$(brew --prefix openal-soft);$(brew --prefix)"
cmake --build build --parallel
```

**Android (Gradle):**
```sh
cd android
./gradlew :app:assembleRelease
```

### CMake Options

| Option | Default | Purpose |
| :--- | :---: | :--- |
| `HW_RENDER_ENHANCEMENTS` | `ON` | Enable the enhanced GLSL/FBO OpenGL renderer |
| `HW_MOVIES` | `ON` | Enable FFmpeg Bink (`.bik`) cutscene playback |
| `HW_NETWORK` | `OFF` | Enable `SDL3_net` LAN multiplayer |
| `HW_AUTO_DEPENDENCIES` | `ON` | Bootstrap and install missing dependencies with vcpkg |
| `HW_BUILD_TOOLS` | `OFF` | Build optional asset tools (`biggie`, `polycount`, `monochrome-btg`) |
| `HW_DEMO` | `OFF` | Target demo game data |

For complete dependency prerequisites, offline Android builds, and troubleshooting, see **[BUILDING.md](BUILDING.md)**.

---

## Repository Layout

```text
Hiigara/
├── .github/workflows/   # Cross-platform CI/CD (Windows, Linux, macOS, Android)
├── android/             # Android Gradle project, launcher, NDK/vcpkg wiring
├── cmake/               # CMake modules, dependency discovery, KAS generation
├── src/                 # Core game engine, ships, missions, SDL3/OpenGL/OpenAL layer
├── tools/               # KAS script compiler (kas2c) and optional asset utilities
├── Mac/                 # macOS icon resources
├── Homeworld.cfg        # Default graphics, audio, and input configuration
├── CMakeLists.txt       # Root CMake project
└── BUILDING.md          # Detailed platform build instructions
```

---

## Legal & Licensing

*Homeworld* © 1999–2000 Sierra On-Line, Inc. All Rights Reserved. *Homeworld* is a registered trademark of Sierra On-Line, Inc., and *Relic* is a trademark of Relic Entertainment, Inc.

This project is based on the original *Homeworld* source code released by Relic Entertainment and is distributed under the terms of the **[Relic End-User License Agreement (REULA)](COPYING.REULA)**.

- **[COPYING](COPYING)** — Project copyright and REULA notice
- **[COPYING.REULA](COPYING.REULA)** — Full Relic End-User License Agreement
- **[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)** — Licenses for SDL3, SDL3_net, FFmpeg, OpenAL Soft, and stb
- **[documentation/contributors/license-agreement.md](documentation/contributors/license-agreement.md)** — Contributor licensing terms
