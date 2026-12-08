# Android graphics backend candidate review

Status: **candidate identified; integration not yet proven**.
Repository branch: `android-port`.
Target: native Android `arm64-v8a`, not a PS2 emulator frontend.

## Executive finding

The strongest candidate found so far is the **ARMSX2 PCSX2 fork**, not upstream PCSX2 v2.8.2 and not Play!.

ARMSX2 is a PCSX2-derived project with an Android NDK/Gradle application path and ARM64-specific PCSX2 core configuration. Its Android CMake entry point builds the PCSX2 core target and links it into an Android JNI shared library. The fork's `WindowInfo::Type` includes `Android`, and its Android native host uses `ANativeWindow` to manage the display surface. The PCSX2 GS source list includes ARM64 software-rasterizer implementations and Android-aware GPU profile code.

This makes it a technically credible base for the GS backend, but **does not prove that this repository's existing bridge will compile or run against it**.

## Candidate comparison

| Candidate | Android / ARM64 evidence | Fit with this project's existing C API bridge | Decision |
|---|---|---|---|
| Upstream PCSX2 v2.8.2 (currently pinned) | Official build documentation says ARM builds are unsupported. | Existing bridge was built against this upstream revision, but it is not a supported Android/ARM64 base. | Reject for Android target. Keep for desktop builds. |
| ARMSX2 PCSX2 fork | Repository includes an Android Gradle/NDK app, Android-specific CMake entry point, ARM64 build configuration, Android window type and native-window lifecycle. Its PCSX2 core target includes GS and ARM64-specific code. | Best architectural fit because it retains PCSX2's GS implementation and C++ APIs. However, the existing bridge's API and CMake hook were written for upstream PCSX2 v2.8.2 and need a compatibility port. | **Preferred candidate for a prototype**, subject to pinned-source and bridge tests. |
| Play! PS2 emulator core | Libretro documentation lists Android support and OpenGL ES 3.2 as the renderer requirement; MIT license. | Different emulator architecture and graphics API. It does not expose the PCSX2 GS internals that `src/gsbridge/don_gs.cpp` calls. Replacing PCSX2 GS with Play! is a renderer rewrite, not a drop-in library swap. | Not preferred for this project. |

## Evidence from ARMSX2 source

Reviewed public source at commit:

- Repository: https://github.com/ARMSX2/ARMSX2
- Reviewed commit: `fbecbf74de3d52caf1224b9bc3bbda25ae6d45a7`
- Commit date: 2026-12-08

Relevant source observations:

1. `platforms/android/README.md` documents Gradle APK builds.
2. `platforms/android/app/src/main/cpp/CMakeLists.txt` is an Android-specific CMake entry point. It adds the root `common` and `pcsx2` source trees, then links `PCSX2` into the Android `emucore` JNI shared library.
3. The Android CMake entry point still contains a comment saying its wiring had not yet been compiled against a real Android NDK. However, the exact reviewed commit `fbecbf74de3d52caf1224b9bc3bbda25ae6d45a7` has a successful GitHub Actions run: workflow `Build All Platforms`, run #1192, run ID `47981317698`. Its `Android APK` job completed successfully, including the `Install NDK + CMake`, `Build release APK` and `Upload APK` steps. The CI result is stronger evidence than the stale source comment; it establishes that this pinned revision can produce an Android APK in its own project.
4. `platforms/android/app/src/main/cpp/native-lib.cpp` includes Android native-window APIs and maintains an `ANativeWindow*` for the GS thread.
5. `common/WindowInfo.h` includes `WindowInfo::Type::Android`.
6. `cmake/BuildParameters.cmake` contains an ARM64 architecture branch; the Android-specific copy configures `arm64-v8a` baseline compiler flags and Android platform definitions.
7. `pcsx2/CMakeLists.txt` includes ARM64 software GS rasterizer source files and GPU-profile sources including PowerVR.
8. The repository license is GPL-3.0, compatible in principle with this project's GPL-3.0-or-later license, subject to preserving notices and meeting source-distribution obligations.

## Exact integration gaps in this project

### 1. Window and surface handling

The current `src/gsbridge/don_gs.cpp` `MakeWindow()` accepts only X11, Wayland and Win32 window types. The current `src/host/window_native.cpp` recognizes SDL video drivers `x11`, `wayland` and `windows`, then rejects every other driver.

ARMSX2's PCSX2 fork has an Android window type and uses `ANativeWindow`. The Android port must add an Android-specific bridge configuration that passes a valid Android native window and correctly handles surface destruction/recreation. A stale native-window pointer must never be used after Android releases the surface.

### 2. PCSX2 bridge compatibility

The existing `patches/pcsx2/0001-bridge-cmake-hook.patch` inserts `src/gsbridge` into the upstream PCSX2 top-level CMake project after `add_subdirectory(pcsx2)`.

ARMSX2 bypasses the desktop top-level CMake for Android and has a separate Android entry point. The bridge must be added in that Android entry point after the `pcsx2` target exists. Its `don_gs.cpp` calls internal PCSX2 GS functions and includes internal Vulkan renderer headers; those signatures and internal targets must be compared with the pinned ARMSX2 revision before compilation.

### 3. Runtime/library boundary

The Android ARMSX2 build links PCSX2 into `emucore`, while this project currently expects a separate dynamically loaded `libdon_gs.so`. The prototype should initially build the bridge as a separate target linked against the ARMSX2 `PCSX2` target only if the Android toolchain and symbol model allow it. If that is not viable, the C API bridge can be compiled into the app's native library, but then the existing dynamic-loader boundary needs a deliberate Android-specific implementation.

### 4. VU and SPU2

Do not reuse this project's x86-only microVU target. First use the existing PS2Recomp VU interpreter and verify it on ARM64. ARMSX2 has ARM64 recompiler code in its PCSX2 core, but reusing it would require a separate API/ownership design.

SPU2 must be independently tested against the same pinned ARMSX2 PCSX2 core. No Android audio compatibility is established merely because the full emulator app has an Android audio backend.

### 5. Device GPU

ARMSX2 contains a PowerVR GPU profile implementation, which is relevant to the target phone's PowerVR GPU family. This is not proof that the phone's Vulkan driver exposes every feature needed by the GS renderer or that this specific game performs acceptably. The prototype must log the Vulkan device, required features and selected renderer on the actual phone. OpenGL ES is a fallback to evaluate, not an assumed solution.

## Recommended next implementation sequence

1. Pin the ARMSX2 source commit in a private/local dependency checkout; do not copy its large source tree or generated artifacts into this repository.
2. Verify the exact commit's Android CI build status and toolchain pins.
3. Build a minimal Android-only CMake target that compiles the PCSX2 core using the ARMSX2 Android configuration, without game files.
4. Add the existing `don_gs` C API bridge to that target and resolve compile-time API differences.
5. Add the Android `ANativeWindow` bridge and test surface lifecycle, orientation, pause/resume and Vulkan initialization on a real device.
6. Build the SPU2 bridge and run its existing self-test on ARM64.
7. Only after these tests pass, integrate the PS2Recomp runtime and private local game-preparation pipeline.

## Gate and limitations

**Recommendation: proceed with an ARMSX2-based GS prototype, not a renderer rewrite yet.**

This is a candidate architecture, not a verified port. No source files have been changed for runtime behavior, no Android NDK compile was run here, no APK was built, and no device test was performed. The desktop PCSX2 dependency and build must remain unchanged until the Android prototype passes its own tests.

Sources reviewed:
- ARMSX2 repository: https://github.com/ARMSX2/ARMSX2
- ARMSX2 Android build workflow: https://github.com/ARMSX2/ARMSX2/blob/master/.github/workflows/build-all.yml
- ARMSX2 Android native CMake entry point: https://github.com/ARMSX2/ARMSX2/blob/master/platforms/android/app/src/main/cpp/CMakeLists.txt
- ARMSX2 Android host: https://github.com/ARMSX2/ARMSX2/blob/master/platforms/android/app/src/main/cpp/native-lib.cpp
- Play! core documentation: https://docs.libretro.com/library/play/


## Verified Android CI evidence

- Source commit: `fbecbf74de3d52caf1224b9bc3bbda25ae6d45a7`
- Workflow: `Build All Platforms`, run #1192
- Run: https://github.com/ARMSX2/ARMSX2/actions/runs/47981317698
- Android job: `Android APK`, completed with conclusion `success`
- Successful steps included Android SDK setup, NDK + CMake installation, shaderc dependency fetch, Rust Android target installation, `./gradlew :app:assembleRelease`, and APK artifact upload.

This proves the ARMSX2 application itself built for Android at that commit. It does **not** prove that this project's `don_gs` bridge, PS2Recomp-generated game runtime, or Battle Stadium D.O.N game data can be integrated or run. Those remain separate gates.
