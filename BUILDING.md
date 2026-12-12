# Building Hiigara

Use CMake 3.25 or newer, Git, and a 64-bit C11/C++ toolchain. Hiigara uses SDL3 3.2 or newer, OpenAL Soft, and OpenGL. FFmpeg is required with movie playback enabled, and SDL3_net is required with LAN networking enabled.

Run the commands below from the repository root.

## Windows

Install Visual Studio with the **Desktop development with C++** workload and a Windows SDK. CMake uses vcpkg from `VCPKG_ROOT` or `C:\vcpkg`. If neither exists, it can bootstrap vcpkg in the build directory. An explicit `CMAKE_TOOLCHAIN_FILE` takes precedence.

```powershell
cmake -S . -B build-cmake -A x64
cmake --build build-cmake --config Release --parallel
```

The Visual Studio build produces `build-cmake\bin\Release\hiigara.exe`. For a Debug build, use `--config Debug`.

## Linux

Install a C/C++ compiler, Ninja, pkg-config, and your distribution's OpenGL development packages. You can use system SDL3, OpenAL Soft, and FFmpeg development packages or let CMake build missing dependencies with vcpkg.

```sh
cmake -S . -B build-cmake -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-cmake --parallel
```

The executable is `build-cmake/bin/hiigara`.

## macOS

Install the Apple Command Line Tools with `xcode-select --install`. With MacPorts, install the dependencies and build with Ninja.

```sh
sudo port install cmake ninja pkgconfig SDL3 openal-soft ffmpeg
cmake -S . -B build-cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DHW_AUTO_DEPENDENCIES=OFF
cmake --build build-cmake --parallel
```

The executable is `build-cmake/bin/hiigara`. CMake also searches Homebrew and custom prefixes provided through `CMAKE_PREFIX_PATH`.

## CMake options

| Option | Default | Purpose |
| --- | --- | --- |
| `HW_MOVIES` | ON | Enable FFmpeg cutscene playback. |
| `HW_NETWORK` | OFF | Enable SDL3_net LAN multiplayer. |
| `HW_RENDER_ENHANCEMENTS` | ON | Enable the enhanced OpenGL renderer. |
| `HW_AUTO_DEPENDENCIES` | ON | Let CMake download and build missing dependencies through vcpkg. Set to OFF when dependencies are already installed. |
| `HW_BUILD_TOOLS` | OFF | Build optional asset tools. |

Pass options when configuring, for example `-DHW_MOVIES=OFF`. Mission code is generated during the build using the bundled KAS compiler sources.

## Game data

Use the data from an original Homeworld installation or Homeworld Classic in the Remastered Collection. Put `Homeworld.big`, `HW_Comp.vce`, and `HW_Music.wxd` in the same directory. For the original release, include `Update.big` from the 1.05 patch. Keep the `Movies` directory there if you want cutscenes.

Set `HW_Data` to that directory before launching:

```powershell
$env:HW_Data = 'C:\Games\Homeworld\Data'
.\build-cmake\bin\Release\hiigara.exe
```

```sh
HW_Data=/path/to/Homeworld/Data ./build-cmake/bin/hiigara
```

## Android

Open the [android](android) directory in Android Studio. Select JDK 21 for
Gradle and install SDK Platform 36, NDK 28.2.13676358 and CMake 4.1.2 from
SDK Manager. The native build also needs a host C compiler to generate the
mission code. On Windows install the Visual Studio C++ workload and keep a
CMake version that recognizes your Visual Studio installation on PATH.
On macOS install the Xcode Command Line Tools. On Linux install a C
compiler and make.

Select the `app` configuration and run it on an ARM64 phone or tablet, or
an x86-64 Android emulator. The minimum version is Android 8.0 (API 26).
From the `android` directory the equivalent build is
`./gradlew assembleDebug` on macOS or Linux and
`.\gradlew.bat assembleDebug` on Windows. The APK is
`app/build/outputs/apk/debug/app-debug.apk`.

Gradle fetches and verifies the pinned SDL and OpenAL Soft source archives
on first sync. For an offline native dependency setup, put
`libsdl-org-SDL-release-3.4.20.tar.gz` and
`kcat-openal-soft-1.25.2.tar.gz` into a folder and pass
`-PhiigaraArchiveCache=/path/to/folder`. Gradle, the Android SDK and
Gradle plugin dependencies must already be available for an offline build.

On the launcher, select **Import game files**, then multi-select
`Homeworld.big`, `HW_Comp.vce` and `HW_Music.wxd` from Homeworld Classic.
Include `Update.big` when using the original CD with the 1.05 patch.
The picker accepts lower-case filenames. The app copies the data into
private storage and keeps settings and saves separately so reimporting
the data preserves them. Game data is supplied by the player.

Play in landscape with a USB or Bluetooth mouse and keyboard. The game
uses the desktop hotkeys, wheel zoom and right-button camera controls.
The Android launcher and system picker can be operated by touch.
Android uses the OpenGL ES compatibility renderer and OpenAL Soft.
Desktop shader effects, FMV playback and LAN multiplayer are disabled in
the Android build.
