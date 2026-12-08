# T-ANDROID-001 · Android ARM64 build foundation

Model · Sonnet + review · Depends on: Android target authorized by owner; desktop baseline remains unchanged · Time box: 90 minutes

Read first:
- `AGENTS.md` (all rules)
- `docs/ANDROID_PORT_PLAN.md`
- `docs/ANDROID_COMPATIBILITY_AUDIT.md`
- `docs/ANDROID_ARMSX2_INTEGRATION_SPIKE.md`
- `CMakeLists.txt` (top-level platform/compiler setup only)
- `CMakePresets.json`

Input:
- Public source tree only. No ISO, BIOS, game assets, generated game code, or private dumps.
- Android NDK installed by the CI workflow; target ABI is `arm64-v8a`.

Output:
- A minimal, independent Android build scaffold under `android/` (Gradle project, manifest, native CMake/JNI smoke library).
- A GitHub Actions workflow that builds a debug APK for `arm64-v8a`.
- No changes to the existing PC target or its compiler flags.

Steps:
1. Inspect current repository workflow conventions and pin compatible Android Gradle Plugin / Gradle versions.
2. Add a minimal landscape Android Activity shell with a JNI native smoke entry point. It must display a clear diagnostic screen; do not claim game rendering.
3. Configure the native smoke library using the Android NDK toolchain. Do not include the game's existing top-level CMake target yet.
4. Add CI that installs the required JDK/Android SDK components and runs the Gradle assemble task for `arm64-v8a`.
5. Keep all game data private and out of CI artifacts. Upload only the debug APK and build logs if the workflow succeeds.

Done when:
- GitHub Actions runs on this branch and completes the Android debug APK build successfully.
- The produced APK contains `lib/arm64-v8a/libdon_android_smoke.so`.
- The workflow log confirms the configured ABI is exactly `arm64-v8a`.
- Existing desktop CMake files and build flags are unchanged.

Limits:
- Do not integrate PCSX2, GS, microVU, SPU2, PS2Recomp, or game assets in this task.
- Do not modify `docs/PLAN.md`, `docs/TASKS.md`, `docs/STATUS.md`, or `docs/DECISIONS.md`; report any needed owner decision separately.
- Do not claim compatibility or gameplay from a successful smoke APK.
- Stop if the required workflow conventions, licensing, or build dependencies cannot be established within the time box.
