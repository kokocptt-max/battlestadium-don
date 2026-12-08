# Android port status

## Android host shell

The Android application is a separate ARM64 host target. It does not compile the desktop
SDL/PCSX2 host as part of the Gradle app build.

Current shell responsibilities:

- landscape Activity lifecycle and immersive display;
- ARM64-only JNI library loaded as `libdon_android.so`;
- multi-touch virtual stick and four face-button input surface;
- native input-state handoff and Android logcat lifecycle messages;
- Gradle/NDK build and APK ABI validation in GitHub Actions.

## Important boundary

This is an Android host-shell foundation, **not yet the ported game**. The JNI input values
are not yet consumed by PS2Recomp, the game loop is not started, and no PS2 graphics,
GS renderer, SPU2 audio, save-data integration, or game assets are packaged.

The existing desktop executable remains a separate target. Android integration must proceed
in isolated layers:

1. ARM64-compatible PS2 runtime and interpreter-only VU build.
2. Android-native host loop and lifecycle, with no desktop-only SDL window assumptions.
3. Android GS rendering backend and surface-loss/recreation handling.
4. SPU2 audio output through Android audio APIs.
5. Mapping touch/gamepad input into the runtime's existing input model.
6. Private local game-data import and validation; never commit disc contents or generated
   game code to this repository.

Do not enable the root desktop executable target for Android until its host, GS, VU, SPU2,
and dependency graphs have explicit Android implementations. The Android Gradle workflow
currently verifies only the host shell and its ARM64 JNI library.


## Native input contract (T-ANDROID-016)

- `don_android_get_input(DonAndroidInputState*)` exposes touch axes, the A/B/X/Y bitmask, and lifecycle-active state through a stable C ABI.
- Axes are normalized and clamped; inactive lifecycle state reports neutral controls.
- Multi-touch release ignores only the lifted pointer, preserving any other finger still holding a control.
- This is an integration seam for the future runtime loop, not yet a connection to the PS2 pad model.
