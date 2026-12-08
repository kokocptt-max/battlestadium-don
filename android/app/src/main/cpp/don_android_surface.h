/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef DON_ANDROID_SURFACE_H
#define DON_ANDROID_SURFACE_H

#ifdef __ANDROID__
#include <android/native_window.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Returns an acquired window reference. Release it with don_android_release_native_window. */
ANativeWindow* don_android_acquire_native_window(int* width, int* height);
void don_android_release_native_window(ANativeWindow* window);
#ifdef __cplusplus
}
#endif
#endif /* __ANDROID__ */

#endif /* DON_ANDROID_SURFACE_H */
