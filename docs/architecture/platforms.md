# Platforms

[Русская версия](platforms.ru.md)

Where games made with the engine run besides Windows and Linux: macOS,
Android, iOS and the web, and how consoles can be added later.

Status marks: see [README](README.md).

## Decisions [planned, after the MVP]

After the Vulkan backend of the RHI ([rendering](rendering.md)): every
platform below draws through it or through a backend beside it, the
engine above the RHI does not change.

- **The platform layer stays thin and in one place**: windows, input,
  files, threads, time, dynamic libraries and the message box are behind
  `platform/` already (SDL for most of it). A new platform is a new
  implementation there and a build preset, not `#ifdef` across the engine;
  the first phase checks that nothing outside `platform/` and the
  backends knows the OS.
- **macOS**: Vulkan through MoltenVK (Apache 2.0) on Metal, a signed and
  notarized `.app` bundle made by the build window, Apple silicon and
  Intel in one universal binary. The editor runs there too.
- **Android**: Vulkan, an `.aab` and `.apk` made by the build window
  through Gradle and the NDK (installed by the user, found by the editor),
  the game package inside the APK read through the asset manager, the
  life cycle (pause when sent to the background, the GPU context lost and
  restored), the save folder of the app.
- **iOS**: Vulkan through MoltenVK, an Xcode project made by the build
  window (signing needs the user's Apple account), the same life cycle.
- **Touch input**: touches as raw input (`Input::touches()`), gestures
  (tap, drag, pinch, swipe) as input action bindings, and ready controls
  of the game interface for touch: a virtual stick and buttons that drive
  input actions, so a game made for a gamepad runs on a phone by adding a
  touch overlay. Tilt (accelerometer, gyroscope) as axes.
- **Mobile performance**: quality presets in Graphics with a `Mobile`
  preset (no TAA, half resolution with FSR 1, fewer shadow cascades,
  smaller texture budget), thermal state read from the OS to lower the
  frame rate when the phone is hot.
- **The web**: WebGPU through Emscripten and the browser (a WebGPU
  backend beside Vulkan), the package downloaded and kept in the browser
  storage, threads only where the page allows them (shared memory with
  isolation headers), otherwise the worker pool runs on the main thread.
  The build window makes a folder to put on any web server.
- **Consoles** need the makers' SDKs under NDA: they cannot be in this
  open repository. The engine keeps the platform layer and the RHI
  separable so a licensed developer can add a console as a private
  module; this plan covers only that separation.
- The editor runs on Windows, Linux and macOS; the other platforms run
  built games only, started from the editor on a connected device
  (Android over adb) with the log sent back.

## Where the engine ends and the game begins

The engine runs on the platforms, builds for them and gives touch input
and presets. Which platforms a game ships on and how it adapts its
interface to a phone is the game.

## Phases (a commit per phase)

### PL.1 The platform layer

- An audit: OS knowledge only in `platform/` and the backends; the
  missing parts of the layer (paths of save folders, the life cycle
  events) as interfaces.
- Tests: the engine library builds with a stub platform that has no OS
  calls; life cycle events reach the scene as pause and resume.

### PL.2 macOS

- The MoltenVK backend setup, the `.app` bundle with signing and
  notarization in the build window, the universal binary, the editor on
  macOS.
- Tests: the test suite passes on macOS in CI; a built game starts from
  its bundle and finds its package.

### PL.3 Android and touch

- The Android build through Gradle and the NDK, the asset manager reader,
  the life cycle with the lost GPU context, touches, gestures, the
  virtual stick and buttons, tilt, the `Mobile` preset, running on a
  device from the editor.
- Tests: the package reader reads a file from an APK test archive; a
  simulated drag on the virtual stick drives `MoveX` and `MoveY`; a pinch
  gesture gives its scale; a lost context restores every texture and
  buffer.

### PL.4 iOS

- The Xcode project from the build window, MoltenVK, the life cycle.
- Tests: the generated project builds in CI on macOS.

### PL.5 The web

- The WebGPU backend, the Emscripten build, the package in browser
  storage, threads where allowed, the web folder from the build window.
- Tests: the RHI test suite passes on the WebGPU backend (native Dawn in
  CI); a built test game runs in a headless browser and reports its first
  frame.

### PL.6 Documents

This file (marks [done]), build (targets), input (touch), rendering
(backends), the guide "Building for a phone", README.
