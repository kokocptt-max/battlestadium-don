# Android port plan

Status: investigation only. This document does not claim that an Android build or APK exists.

Target: Android 64-bit (`arm64-v8a`), landscape, native application (not a PS2 emulator app), with touch controls. The user's own disc image and all files derived from it must remain on the user's device or another private machine.

## 1. Current repository facts

- The existing application is a desktop SDL3 host. Its CMake presets currently cover Linux and Windows only.
- The root build unconditionally adds `-march=x86-64-v3` for GNU/Clang builds. That is incompatible with an ARM64 Android target and must be replaced with platform/architecture-aware options, not simply removed globally.
- The host contains desktop-specific implementations (Linux/Windows profiling, system information, crash handling, storage paths, sockets and window handling). Android needs explicit implementations or carefully selected portable alternatives.
- The GS, VU and SPU2 bridges load libraries dynamically using the desktop host's loading model. Android packaging and loading paths must be designed and tested.
- The current build pipeline depends on PS2Recomp, PCSX2, generated C++ and local disc extraction. The generated code and game data are intentionally excluded from Git.

## 2. Non-negotiable constraints

1. Do not commit or upload disc images, BIOS files, extracted game data, generated game C++, memory dumps, savestates, or emulator captures.
2. Do not make the public GitHub Actions runner depend on a private ISO. CI may compile/test public code and dependencies that do not require game data.
3. Keep the existing PC build working. Android changes must be isolated behind platform checks and a separate Android build path.
4. Do not advertise an APK until the native libraries link, the Android app launches, and a user-provided local game image can be prepared and run.
5. Do not assume that Android Vulkan support on a phone proves that the PCSX2 GS bridge or its current dependencies are Android-compatible.

## 3. Work stages

### A0 — Compatibility audit (first gate)

- Inventory every dependency and its Android/arm64 support: PS2Recomp runtime, PCSX2 GS/VU/SPU2, SDL3, FFmpeg, shader compiler/tooling and all vendored libraries.
- Trace desktop-only APIs and x86 assumptions in the root build, host, bridges and packaging scripts.
- Decide which PCSX2 components can be built for Android as libraries, and identify any component that needs a supported replacement.
- Output: a dependency matrix and a list of source files requiring Android-specific work.
- Gate: stop if a required core component cannot be built or legally redistributed for Android; document the blocker rather than producing a placeholder APK.

### A1 — Android application shell

- Add a Gradle Android application module and NDK CMake entry point.
- Target `arm64-v8a` first; use the Android NDK CMake toolchain file and a separate build directory.
- Integrate SDL3's Android lifecycle/window/input path.
- Add landscape orientation, app pause/resume handling, safe storage access and basic touch controls.
- Build a small native smoke-test screen before linking the game runtime.

### A2 — Portable host and runtime

- Replace the x86-only compile flags with architecture-aware settings while preserving the existing x86-64 PC settings.
- Add Android implementations for storage paths, dynamic library loading, timing, logging, crash handling and any required networking APIs.
- Build the PS2Recomp runtime and each required bridge for Android/arm64.
- Verify the app can initialize SDL3, load its native libraries and create a graphics/audio context.

### A3 — Graphics, sound and controls

- Validate the GS backend on actual Android hardware; do not assume desktop Vulkan code works unchanged.
- Validate VU and SPU2 libraries, audio output, frame pacing and pause/resume behavior.
- Implement touch controls that can coexist with physical controllers.
- Test on a real ARM64 Android device and record logs and performance.

### A4 — Private game preparation and delivery

- Design a local import/preparation flow that reads the user's own disc image from Android's Storage Access Framework or app-private storage.
- Keep extracted assets and generated code private and outside the Git repository.
- Package only the application and legally redistributable runtime components in the APK.
- Test a complete install, local preparation, first boot, gameplay, save data and update path.

## 4. GitHub Actions policy

GitHub Actions can build the Android shell and public native dependencies once their Android build scripts are ready. It must not receive the user's ISO, BIOS, extracted assets or generated game code. A green CI run for the shell is not proof that the game itself works.

## 5. First implementation decision

Do not add an Android preset to the root CMake project yet. The current unconditional x86 flags and desktop host dependencies would make such a preset misleading. Complete A0 first, then add the smallest Android-only build target that can be verified independently.
