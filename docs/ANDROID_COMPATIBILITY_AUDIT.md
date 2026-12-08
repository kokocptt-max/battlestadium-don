# Android compatibility audit

Status: **blocked at the current graphics/VU dependency boundary**. This is a source/configuration audit, not a successful Android build. No APK has been built.

Target: Android 64-bit (`arm64-v8a`), landscape, native app, SDL3 host, user-owned game image kept private.

## 1. Dependency matrix

| Component | Current role in this repository | Android / ARM64 finding | Audit status |
|---|---|---|---|
| SDL3 | Window, input, audio, shared-library loading | SDL3 publishes an Android integration path using its Android project or AAR, Gradle, CMake and NDK. | **Supported upstream**; integrate and test this project's lifecycle/input/audio use. |
| PCSX2 GS bridge | Required graphics implementation; built inside PCSX2's CMake tree and links PCSX2 targets | PCSX2's official build documentation says PCSX2 does not support building for ARM. This repository's GS build script is a Linux desktop container build, enables Vulkan, X11 and Wayland, and copies desktop ELF shared libraries/resources. | **Blocking / unsupported upstream**; cannot claim Android compatibility. |
| PCSX2 microVU | Optional accelerated VU implementation | `src/vubridge/CMakeLists.txt` explicitly fails configuration unless the processor is x86-64 and compiles PCSX2's `pcsx2/x86/microVU.cpp` plus x86 emitter sources with SSE flags. | **Not ARM64-compatible as written**. |
| VU interpreter | Runtime fallback when microVU library is absent | The host selection code supports the runtime interpreter path; the project decision record says the interpreter already exists and can boot. | **Promising fallback**, but must be verified on ARM64 and profiled before it can replace microVU for Android. |
| PCSX2 SPU2 bridge | Sound emulation behind a C API | The bridge compiles a selected SPU2 source subset with local shims and no obvious x86-only guard in its own CMake file. However, it is based on a PCSX2 source tree whose official build support excludes ARM. | **Unverified**; requires an isolated NDK compile and audio tests. |
| PS2Recomp runtime | Recompiled game/runtime execution | Root CMake applies `-march=x86-64-v3` globally to GNU/Clang builds. Runtime is fetched at a pinned revision and patched. No ARM64 build has been run in this audit. | **Unverified and currently blocked by global x86 flags**; inspect runtime sources and test separately. |
| FFmpeg | Optional game-video decoding; disabled by default | Existing setup script/build path is Linux/Windows-oriented. No Android NDK integration is present in this repository. | **Optional; defer** until core runtime/GS is viable. |
| Shaderc, Vulkan and other PCSX2 dependencies | GS shader compilation and renderer dependencies | Existing container installs Linux development packages and produces Linux libraries. The GS build is configured with desktop X11/Wayland options. Android NDK equivalents and PCSX2 integration are not established. | **Unverified / part of GS blocker**. |
| Ghidra, PS2Recomp tools, generated game code | Private local ISO preparation and static recompilation pipeline | Existing pipeline is a desktop/container workflow. Generated C++ and all game-derived data must remain out of public Git and public CI. | **Not an APK runtime dependency**, but private preparation needs a separate design. |

## 2. Concrete incompatibilities found

1. Root `CMakeLists.txt` unconditionally appends `-march=x86-64-v3` to C and C++ flags for GNU/Clang. This is not a valid Android ARM64 target flag.
2. `src/host/CMakeLists.txt` repeats `-march=x86-64-v3` on host targets and includes desktop-oriented profiling, crash reporting, system information, sockets, SDL renderer backends and file handling.
3. `src/host/cpu_check.cpp` is written around the desktop x86 AVX2/FMA/BMI2 check. Its non-x86 branch returns success, but the build still needs architecture-specific CMake treatment.
4. `src/vubridge/CMakeLists.txt` has an explicit x86-64 processor guard, SSE compiler flags, x86 emitter source files and an x86-only microVU source path.
5. `src/gsbridge/CMakeLists.txt` is designed to be included from PCSX2's CMake project and links its internal `PCSX2` and `PCSX2_FLAGS` targets. It is not a standalone Android renderer.
6. `tools/pipeline/build_gs.sh` enables Vulkan plus X11/Wayland, then copies Linux `.so` files and PCSX2 resources. It is not an Android packaging script.
7. `tools/pipeline/build_vu.sh` builds the x86-only microVU target; it cannot be reused for `arm64-v8a` unchanged.
8. `tools/pipeline/build_spu2.sh` builds a desktop shared library and self-test. It has no Android ABI/toolchain or Android audio-output validation.
9. The repository's existing CMake presets are Linux and Windows only. There is no Android Gradle module, NDK toolchain entry point, or Android workflow in the audited tree.
10. `src/host/gs_glue.cpp`, `spu2_glue.cpp` and `vu_glue.cpp` use SDL's dynamic library API and desktop library names/paths. Android packaging must use Android's native-library layout and app-private/resource paths.

## 3. Files requiring Android-specific work

### Build and packaging
- `CMakeLists.txt`
- `CMakePresets.json` (or a separate Android-only CMake entry point)
- `src/host/CMakeLists.txt`
- `src/gsbridge/CMakeLists.txt`
- `src/vubridge/CMakeLists.txt`
- `src/spu2bridge/CMakeLists.txt`
- `tools/pipeline/build_gs.sh`
- `tools/pipeline/build_vu.sh`
- `tools/pipeline/build_spu2.sh`
- New Gradle Android application module, manifest, JNI entry point and NDK build configuration.

### Host platform integration
- `src/host/main.cpp`, `cpu_check.cpp`
- `window.cpp`, `window_native.cpp`
- `input.cpp`, `input_sdl.cpp`
- `audio.cpp`
- `gs_glue.cpp`, `spu2_glue.cpp`, `vu_glue.cpp`
- `profile.cpp`, `profile_linux.cpp`
- `sysinfo_posix.cpp`
- POSIX crash-report/trace implementation files
- `log_redirect.cpp`, `options.cpp`, `file_browser.cpp` and other host code that assumes desktop filesystem paths or environment variables.

This is a review list, not permission to edit all listed files at once. The current repository rules require preserving the existing PC build and its floating-point behavior.

## 4. Recommended technical direction

1. Keep SDL3 as the Android application/window/input/audio layer; use its documented Android Gradle/CMake integration.
2. Do not attempt to compile microVU for ARM64. First test the existing PS2Recomp VU interpreter path on ARM64.
3. Treat the PCSX2 GS as the release-blocking dependency. Before writing an Android app shell around it, establish a supported ARM64 graphics implementation. Possible architecture changes require a separate design decision because the current project decision selects PCSX2 GS.
4. Test SPU2 independently with the NDK only after the GS direction is resolved.
5. Keep the desktop x86-64-v3 flags and PC build unchanged. Any ARM-specific configuration must be isolated, not a global weakening of desktop requirements.
6. Build an SDL3-only Android smoke-test app as a separate A1 milestone; it proves the packaging/toolchain path, not that the game can run.
7. Keep ISO extraction, generated C++, BIOS and all game-derived files local/private. Public CI must never receive them.

## 5. Gate result

**A0 result: partial, with a release-blocking dependency question.**

- SDL3 has an upstream Android integration path.
- microVU is definitively x86-64-only in this repository.
- The selected PCSX2 graphics dependency is not supported for ARM builds according to PCSX2's official build documentation, and this repository's bridge/build script is desktop-specific.
- VU interpreter and SPU2 ARM64 compatibility have not been demonstrated.
- No Android build, NDK compile, device launch, or APK verification was run as part of this audit.

**Do not start A2 or advertise a native Android game APK yet.** The next decision is whether to replace the PCSX2 GS dependency with a renderer that can be built and supported on Android ARM64, or stop the native port at this gate. An SDL3-only shell can be developed separately, but it is not the game port.
