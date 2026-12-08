# Android port: architecture and verified status

## Target

- Android native application package, not a PS2 emulator wrapper.
- ABI: `arm64-v8a`.
- Landscape orientation and Android touch input.
- Original disc and generated game code remain local to the owner. They are never uploaded to this repository or CI.

## Verified milestone: Android host shell

The GitHub Actions workflow `.github/workflows/android-arm64-smoke.yml` builds the Gradle debug APK with JDK 17, Android SDK 35, NDK 27.2.12479018 and CMake 3.22.1. It verifies that the APK contains `lib/arm64-v8a/libdon_android.so` and no other ABI copy.

The shell contains an Android Activity, lifecycle JNI calls, and an on-screen virtual stick plus four face buttons. This is a host/input prototype only. The JNI input state is not yet connected to the PS2 runtime.

## Source audit: integration blockers

### VU

`src/vubridge/CMakeLists.txt` is explicitly x86-64-only. It currently compiles PCSX2's microVU implementation, x86 emitter sources, SSE flags, and x86 preprocessor definitions. Android ARM64 cannot build that target as written.

PCSX2's VU interpreter sources (`VU1microInterp.cpp`, `VU0microInterp.cpp`, `VUops.cpp`, `VUflags.cpp`) are separate from the x86 microVU recompiler. An ARM64 target should use the interpreter path and omit microVU and x86 emitter code. This is not a one-line CMake switch: the current `don_vu.cpp`, forced-include prefix, and shim implementation also reference microVU, x86 emitter, CPUID, and executable code-cache facilities. These need a separately reviewed interpreter-only implementation and an ARM64 NDK build test.

### Host/window/input

The existing host is a desktop SDL3 application and links desktop-specific sources and services. `src/host/window_native.cpp` currently recognizes X11, Wayland, and Win32 only. There is no Android native-window mapping or lifecycle/surface-recreation path in the existing GS glue. The Android Java touch overlay is not yet wired into the host's PS2 pad model.

### GS renderer

`src/gsbridge/CMakeLists.txt` builds a PCSX2 GS shared library from within PCSX2's desktop CMake target graph. Its public window API currently defines X11, Wayland, Win32, or headless; it has no Android native-window type. Android needs a supported Android Vulkan surface path (or a deliberately implemented alternative), plus surface loss/recreation handling. The current Android shell does not render the game.

### SPU2/audio

`src/spu2bridge/CMakeLists.txt` builds PCSX2 SPU2 as a standalone library, but the existing host audio output is SDL-based. Android audio output, focus changes, and lifecycle behavior are not integrated or verified.

### Game code and private data

The root build expects generated game source lists and `ps2_recompiled_functions.h` when `DON_LINK_GENERATED=ON`. Those generated files are excluded from the repository by design. They must remain local and must not be sent to GitHub Actions. The shell build therefore does not compile or link the game.

## Required implementation sequence

1. **VU interpreter ARM64:** isolate a portable PCSX2 interpreter-only VU target, replace x86-only shim dependencies, and build/test it with the Android NDK.
2. **Android runtime target:** build the PS2Recomp runtime for ARM64 without desktop executable, x86 microVU, or PC-only host sources. Keep the existing PC build flags and behavior unchanged.
3. **Android host loop:** implement native Activity/window lifecycle and connect the touch/gamepad input adapter to the runtime's actual pad interface.
4. **GS Android surface:** add and test the Android Vulkan surface backend, resize and surface recreation, then verify rendered frames on a real Android device.
5. **SPU2 audio:** connect the SPU2 output stream to Android audio and verify lifecycle and latency.
6. **Private game integration:** document a local-only import/build route for the owner's disc-derived ELF and generated code. No game assets or generated functions enter git or CI.
7. **Device validation:** install and run the resulting APK on an ARM64 Android device; test boot, gameplay, input, graphics, audio, save behavior, pause/resume, and memory use.

## Do not mark as complete until

- The complete native game runtime is linked into the APK.
- The APK is installed and launched on a physical ARM64 Android device.
- A game scene renders and accepts input.
- Audio and lifecycle behavior are verified.
- The test is performed with the owner's local game data without uploading it.

The successful host-shell APK is a verified build milestone, not a playable game port.


### Detailed VU ARM64 dependency inventory (follow-up audit)

The current VU wrapper has additional x86 coupling beyond the top-level CMake guard:

- `src/vubridge/don_vu.cpp` writes `x86Emitter::use_avx`, reads `g_cpu.vectorISA`, and uses `CpuMicroVU1` / `BaseVUmicroCPU` in engine selection, reset, shutdown, and option changes. The interpreter path is therefore not independently selectable simply by omitting `microVU.cpp`.
- `src/vubridge/shim/don_vu_prefix.h` force-includes `x86/iR5900.h`, `common/emitter/x86emitter.h`, and the shared `VUmicro.h` declarations into every translation unit. It also includes the full desktop-oriented header set before defining the shim aliases.
- `src/vubridge/shim/don_vu_shims.cpp` uses `<cpuid.h>`, inline `xgetbv`, the x86 emitter namespace, and executable code-cache allocation. The code-cache functions exist only for microVU and should not be part of an interpreter-only Android library.
- `src/vubridge/shim/don_vu_eerec_stubs.cpp` supplies x86 EE-recompiler symbols and uses x86 register/emitter types. It is currently compiled into the same VU object target, even though the Android interpreter does not need an EE dynarec.
- `src/vubridge/don_vu.h` documents the library as x86-64-only and describes the default open call as microVU. That public contract will need a platform-aware default while preserving the existing desktop ABI and behavior.

#### Safe implementation boundary

Do not modify the existing desktop `don_vu_vu` object list in place to make it appear ARM64-compatible. Introduce a distinct interpreter-only target and source set for Android, with no microVU, x86 emitter, CPUID/XGETBV, executable code cache, or EE dynarec stubs. Share only code and headers proven architecture-neutral. Keep the existing desktop target and its compiler flags unchanged.

Before connecting this target to the app, its CI must compile and link the ARM64 shared library with the pinned PCSX2 source revision, then run a VU API self-test using known interpreter test vectors. A successful compile alone is not evidence of correct VU execution. The source audit has not yet established that all required PCSX2 interpreter headers and support symbols can be isolated without further source-level shims; this remains an explicit investigation item, not a completed port.
