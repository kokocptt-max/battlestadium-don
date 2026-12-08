# Android ARMSX2 integration spike

Status: **architecture identified; implementation not started**.
Target: native Android arm64-v8a build of Battle Stadium D.O.N using the existing recompiled game runtime and an Android-capable PCSX2 GS backend.

## 1. Pinned candidate evidence

Candidate repository: https://github.com/ARMSX2/ARMSX2

Pinned source revision for this investigation:
`fbecbf74de3d52caf1224b9bc3bbda25ae6d45a7`

Verified GitHub Actions run:
- Workflow: `Build All Platforms`
- Run number: `1192`
- Run ID: `47981317698`
- Android job: `Android APK`
- Job conclusion: `success`
- Run URL: https://github.com/ARMSX2/ARMSX2/actions/runs/47981317698

The successful job ran on GitHub's Ubuntu 24.04 runner and completed the Android SDK setup, NDK/CMake installation, dependency preparation, Rust Android target installation, Gradle `:app:assembleRelease`, and APK artifact upload.

This proves that this ARMSX2 revision's own Android app can be built in its CI environment. It does **not** prove this project's bridge or game runtime can be integrated.

## 2. Why this is the preferred graphics base

ARMSX2 is a GPL-3.0 PCSX2 fork with an ARM64 Android build path. Its Android CMake entry point:
- configures the ARM64 Android core,
- adds the shared PCSX2 `common` and `pcsx2` source trees,
- creates the `PCSX2` target,
- creates Android JNI target `emucore`,
- links `emucore` against `PCSX2`, `PCSX2_FLAGS`, SDL3, Vulkan-related dependencies and Android system libraries.

The PCSX2 core source list includes the GS implementation and ARM64-specific software-rasterizer source files. The Android native host uses `ANativeWindow` and protects the window reference during Android surface lifecycle changes.

The project's current GS bridge already calls PCSX2 GS entry points and has a small C API. This is a closer match than replacing the renderer with a different emulator architecture.

## 3. Integration boundary that must be solved

The current desktop architecture is:

`don host executable -> dynamically loads libdon_gs.so -> PCSX2 GS`

The ARMSX2 Android application architecture is:

`Android Activity/JNI -> libemucore.so -> PCSX2 core`

The current bridge is not directly portable because:
1. `src/gsbridge/don_gs.cpp` maps only X11, Wayland and Win32 windows.
2. `src/host/window_native.cpp` rejects SDL Android video driver windows.
3. The current GS bridge CMake target is a separate shared library linked against the desktop PCSX2 target.
4. ARMSX2's Android CMake builds the PCSX2 core into its `emucore` JNI library. Building another shared object that statically links another PCSX2 copy risks duplicate global GS state and is not an acceptable default.
5. ARMSX2's Android host has a carefully synchronized `ANativeWindow` lifecycle. A new bridge must not retain or use a stale native-window pointer across surface destruction/recreation.
6. The bridge uses PCSX2 internal C++ APIs. The signatures, compile definitions, include paths and renderer initialization must be compared against the exact pinned ARMSX2 commit.

## 4. Recommended prototype architecture

Do not copy the ARMSX2 source tree into this repository and do not replace the desktop PCSX2 pin.

Use a private/local dependency checkout pinned to the revision above, or a separately maintained Android dependency checkout. Keep all game data and generated game code out of that dependency and out of public CI.

For the first integration spike:
1. Add an Android-only CMake hook immediately after ARMSX2's Android entry point adds the `pcsx2` directory, so the bridge can see the same `PCSX2` and `PCSX2_FLAGS` targets.
2. Initially compile the bridge source into the same `emucore` shared library rather than producing a second shared library containing a second PCSX2 core.
3. Add an Android-specific window configuration that accepts a valid native Android surface/window supplied by the Android host. Define ownership and synchronization explicitly; follow ARMSX2's surface lifecycle handling rather than retaining raw pointers.
4. Preserve the existing desktop `libdon_gs.so` implementation and C API. Keep Android-specific integration in a separate source/configuration path.
5. Compile only the bridge and core first. No ISO, generated game code, or game assets are needed for this test.
6. Add a minimal GS smoke test using synthetic register/GIF traffic already covered by the project's public tests. Verify renderer initialization, surface recreation, resize and shutdown.
7. Only after that, test the PS2Recomp runtime and its VU interpreter on ARM64. Do not attempt to reuse the x86-only microVU bridge.
8. Port SPU2 separately after GS succeeds. Confirm Android audio output and threading rather than assuming the full emulator's Oboe integration automatically fits this host.

## 5. Device-specific validation

The target device is a Redmi Note 14 5G with a PowerVR BXM-8-256 GPU and Vulkan support. That does not guarantee every Vulkan feature or driver behavior required by the PCSX2 GS.

On-device validation must record:
- Vulkan physical-device name and API/driver versions,
- required feature availability,
- selected GS renderer and fallback reason,
- surface lifecycle events,
- frame pacing and memory use during a synthetic GS test.

If Vulkan initialization fails, test the software GS path first. Performance may be insufficient, but it can separate a driver problem from a bridge problem. Do not promise playable frame rates before testing the actual device.

## 6. Licensing and dependency handling

ARMSX2 declares GPL-3.0. This project is GPL-3.0-or-later, so the license family is compatible in principle. Any source reuse or linked combined distribution still requires preserving copyright/license notices and complying with GPL source and corresponding-source obligations. Recheck all included third-party components individually; do not assume the entire dependency tree has one license.

## 7. Go / no-go criteria

**Proceed to a small Android bridge prototype only if all are true:**
- the pinned ARMSX2 source checkout is reproducibly available to the build,
- the Android NDK can configure and compile the bridge in the same `emucore` target,
- the existing public synthetic GS tests can be adapted without private game material,
- Android surface ownership is explicit and safe,
- the desktop build remains unchanged.

**Do not start full game integration until:**
- GS synthetic tests pass on an ARM64 Android build,
- the VU interpreter and PS2Recomp runtime compile and pass their relevant tests on ARM64,
- SPU2 audio works on Android,
- the host has a viable Android lifecycle/input/audio implementation,
- the actual phone completes a device smoke test.

## 8. Current result

The graphics backend blocker is no longer an automatic no-go: ARMSX2 is a credible ARM64 PCSX2 base with a verified successful Android APK CI job at the pinned revision.

The remaining blocker is the integration boundary: this project's existing GS bridge and desktop host have not been compiled against ARMSX2's Android core. No source runtime code has been changed, no Android APK for Battle Stadium D.O.N has been built, and no device test has been run.
