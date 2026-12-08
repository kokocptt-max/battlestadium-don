# Android port: architecture and verified status

## Target

- Android native application package, not a PS2 emulator wrapper.
- ABI: `arm64-v8a`.
- Landscape orientation and Android touch input.
- Original disc and generated game code remain local to the owner. They are never uploaded to this repository or CI.

## Verified milestone: Android host shell

The GitHub Actions workflow `.github/workflows/android-arm64-smoke.yml` builds the Gradle debug APK with JDK 17, Android SDK 35, NDK 27.2.12479018 and CMake 3.22.1. It verifies that the APK contains `lib/arm64-v8a/libdon_android.so` and no other ABI copy.

The shell contains an Android Activity, lifecycle JNI calls, and an on-screen virtual stick plus four face buttons. The ARM64 VU interpreter shared library is also compiled and packaged. The native input state now has a stable C ABI snapshot (don_android_get_input), normalized axes, lifecycle-neutral behavior, and multi-touch pointer-release handling. This remains a host/input foundation: the input API is not yet connected to the PS2 pad model or runtime.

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

1. **VU interpreter ARM64:** the interpreter-only library now compiles and links with the Android NDK and is packaged in the APK. A runtime self-test using known VU instruction vectors is still required.
2. **Android runtime target:** a dedicated CI compile check now configures the pinned, project-patched PS2Recomp tree with the Android NDK and builds ps2_runtime, ps2_iop, and the upstream Android shared entry runner. This validates the ARM64 runtime libraries independently; it does not yet link them into this app's Activity or game module.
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


### Interpreter-only implementation design (follow-up source inspection)

The PCSX2 API shape makes a separate interpreter library feasible in principle:

- `InterpVU0` and `InterpVU1` are concrete subclasses of `BaseVUmicroCPU` declared in `VUmicro.h`; the current wrapper can point `CpuVU0` and `CpuVU1` at those interpreter instances without needing a microVU instance.
- The VU interpreter translation units are `VU0microInterp.cpp`, `VU1microInterp.cpp`, `VUops.cpp`, and `VUflags.cpp`. They are separate from `x86/microVU.cpp` and the x86 emitter source set.
- The current wrapper's engine-selection logic is the remaining direct blocker: it always references `CpuMicroVU1`, `x86Emitter::use_avx`, and executable code-cache allocation even when the interpreter is requested. The Android implementation should be a separate interpreter-only C API translation unit, not a conditional compile of the desktop implementation that leaves x86 references behind.
- The current shim source combines portable interpreter services (PCSX2 globals, GIF packet collection, IRQ/event hooks) with x86-only CPU feature detection and JIT code-cache allocation. Android needs a reduced shim implementation containing only the interpreter services.
- `don_vu_eerec_stubs.cpp` exists to satisfy the EE dynarec symbols pulled in by the microVU translation unit. It should not be included in the interpreter-only target unless a link test proves a specific symbol is still required.
- The current `vu_selftest.cpp` is not a valid Android test target: it includes `xmmintrin.h`, calls MXCSR intrinsics, and tests both microVU and interpreter engines. An Android test must be interpreter-only and use architecture-neutral checks; the desktop self-test remains unchanged.

#### Next concrete build target

Create a new `don_vu_interpreter` Android shared-library target with a dedicated Android wrapper, dedicated reduced shim, and a reviewed forced-include header. Start with the four interpreter translation units above and the minimum PCSX2 common sources they actually require. Do not include `microVU.cpp`, `common/emitter/*`, `don_vu_eerec_stubs.cpp`, CPUID/XGETBV detection, or executable code-memory allocation. Build this target with NDK clang for `arm64-v8a`, then add a portable API test for arithmetic, branches, cycle slicing, register transfer, and XGKICK packet delivery. Keep the existing `don_vu` desktop target and its source list untouched.

This is a source-level implementation design only. No Android interpreter library has been compiled yet, and the exact minimum PCSX2 common dependency set and architecture-neutral header closure still require an NDK compile/link pass.


### Verified follow-up: native input contract

T-ANDROID-016 adds a stable C ABI snapshot for Android touch input. The API reports normalized left-stick axes, the A/B/X/Y bitmask, and whether the Activity lifecycle is active. It clamps invalid/out-of-range axes and reports neutral input while paused. The Java touch view now preserves other active fingers when one pointer is released. This does not yet call the PS2 runtime's pad interface.


### Runtime ARM64 build validation (T-ANDROID-017)

A dedicated workflow configures the pinned PS2Recomp revision after applying this repository's patch series, disables desktop-only tools/UI and FFmpeg, then builds the runtime, IOP library, and Android native entry runner for arm64-v8a / API 24. It verifies the shared runner is AArch64 and uploads the libraries for inspection. This is a compile/link milestone only: it does not package the runner into the app, connect Android touch input to PS2 pad state, or load the owner's private generated game module.


### T-ANDROID-017 failure analysis and correction

The runtime, IOP, and Android entry runner all compiled and linked successfully for `arm64-v8a`. The first workflow attempt failed only because the verification step called `llvm-readelf` from PATH; the tool is shipped inside the pinned Android NDK. The verification now invokes the NDK's explicit `llvm-readelf` path and checks that it exists before use.

The host-shell workflow also encountered Maven Central HTTP 429 rate limiting while resolving Gradle dependencies. Its build step now limits Gradle workers and retries the same build up to three times with a delay. This is a repository rate-limit mitigation, not a source-code workaround. Both workflows must pass on the new commit before this correction is considered verified.


## T-ANDROID-018: runtime library packaging milestone (in progress)

The runtime artifact and the Android host APK are now connected at the build-pipeline level. The combined workflow rebuilds the pinned ARM64 runner, transfers it between jobs as a CI artifact, stages `libps2EntryRunner.so` plus the matching NDK `libc++_shared.so` under Android's ARM64 JNI library directory, and builds one APK containing the host, VU interpreter, and PS2 entry runner.

Important boundary: this milestone packages the runner into the same APK; it does **not** yet launch the runner. The app's launcher remains the Java `MainActivity`, while the PS2 runner exports `ANativeActivity_onCreate` and expects the Android NativeActivity lifecycle. A later milestone must implement and test the NativeActivity launch/lifecycle handoff, connect the touch state to the runtime's actual pad API, and validate graphics/audio. No game ELF, ISO, generated game functions, or private assets are uploaded to CI.


## T-ANDROID-030: NativeActivity boot handoff (implementation in CI)

- The Java launcher remains the ISO picker and validation screen.
- A separate Android NativeActivity entry is declared for the ARM64 PS2 runner.
- The launcher enables the runtime button only after the expected game ELF exists in the app-private files directory.
- The CI preparation script patches the pinned PS2Recomp boot-path resolver and raylib Android entry so NativeActivity passes the app-private `SLPS_256.75` path to the runner.
- This milestone only attempts runtime initialization and ELF loading. It does not prove the generated game module, GS rendering, controls, or gameplay are operational. Device validation remains mandatory.


## T-ANDROID-031: runtime touch overlay

- The NativeActivity entry is now wrapped by the app's `RuntimeActivity` subclass.
- A transparent Android view is layered above the native content and draws the virtual stick plus A/B/X/Y controls in landscape.
- Runtime overlay touches update the existing app-private native input snapshot through JNI; pause/resume clears and reactivates the snapshot safely.
- This is a UI/input-bridge milestone only. The PS2 runner has not yet been changed to consume `don_android_get_input`, and the GS Android Vulkan surface and generated game module remain unintegrated. A visible overlay does not imply gameplay input or rendering is complete.
