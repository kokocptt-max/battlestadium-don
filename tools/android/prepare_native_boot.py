#!/usr/bin/env python3
"""Patch the pinned PS2Recomp/raylib Android entry path for the local boot ELF.

The disc and ELF remain on the device. NativeActivity derives the same private
files directory used by Android Context.getFilesDir(), then passes its boot path
to the runner through an environment variable before calling main().
"""
from pathlib import Path
import sys

if len(sys.argv) != 3:
    raise SystemExit("usage: prepare_native_boot.py PS2RECOMP_MAIN.cpp RCORE_ANDROID.c")

main_path, raylib_path = map(Path, sys.argv[1:])
main_text = main_path.read_text(encoding="utf-8")
raylib_text = raylib_path.read_text(encoding="utf-8")

main_marker = '        const char *androidBootPath = std::getenv("PS2X_BOOT_ELF");'
main_anchor = '#if defined(PS2X_DEFAULT_BOOT_ELF)'
main_block = """#if defined(__ANDROID__)
        const char *androidBootPath = std::getenv("PS2X_BOOT_ELF");
        if (androidBootPath != nullptr && androidBootPath[0] != '\\0')
        {
            std::cout << "Using Android private boot ELF path" << std::endl;
            return std::filesystem::path(androidBootPath);
        }
#endif
"""
if main_marker not in main_text:
    if main_text.count(main_anchor) != 1:
        raise SystemExit("PS2Recomp main.cpp did not match the expected boot-path anchor")
    main_text = main_text.replace(main_anchor, main_block + main_anchor, 1)
    main_path.write_text(main_text, encoding="utf-8")

raylib_marker = 'setenv("PS2X_BOOT_ELF", bootPath, 1);'
raylib_anchor = '    platform.app = app;'
raylib_block = """    // Pass the app-private ELF extracted by the Java ISO picker to PS2Recomp.
    if (app != NULL && app->activity != NULL && app->activity->internalDataPath != NULL)
    {
        char bootPath[1024];
        int pathLength = snprintf(bootPath, sizeof(bootPath), "%s/SLPS_256.75",
                                  app->activity->internalDataPath);
        if (pathLength > 0 && (size_t)pathLength < sizeof(bootPath))
        {
            setenv("PS2X_BOOT_ELF", bootPath, 1);
        }
    }
"""
if raylib_marker not in raylib_text:
    if raylib_text.count(raylib_anchor) != 1:
        raise SystemExit("raylib rcore_android.c did not match the expected android_main anchor")
    include_anchor = '#include <jni.h>'
    if include_anchor not in raylib_text:
        raise SystemExit("raylib rcore_android.c is missing its JNI include anchor")
    raylib_text = raylib_text.replace(include_anchor,
        include_anchor + '\\n#include <stdio.h>\\n#include <stdlib.h>', 1)
    raylib_text = raylib_text.replace(raylib_anchor, raylib_anchor + '\\n' + raylib_block, 1)
    raylib_path.write_text(raylib_text, encoding="utf-8")

print("Android NativeActivity boot ELF handoff patch verified.")
