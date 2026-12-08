#include "don_android_input.h"

#include <jni.h>
#include <android/log.h>

#include <algorithm>
#include <atomic>
#include <cmath>

namespace {
constexpr char kLogTag[] = "DON-Android";
constexpr int kFaceButtonMask = 0x0f;
std::atomic<bool> g_active{false};
std::atomic<float> g_axis_x{0.0f};
std::atomic<float> g_axis_y{0.0f};
std::atomic<int> g_buttons{0};

float ClampAxis(float value) {
    if (!std::isfinite(value))
        return 0.0f;
    return std::clamp(value, -1.0f, 1.0f);
}
void ClearInput() {
    g_axis_x.store(0.0f, std::memory_order_relaxed);
    g_axis_y.store(0.0f, std::memory_order_relaxed);
    g_buttons.store(0, std::memory_order_relaxed);
}
}  // namespace

extern "C" int don_android_get_input(DonAndroidInputState* out_state) {
    if (out_state == nullptr)
        return 0;
    out_state->active = g_active.load(std::memory_order_acquire) ? 1 : 0;
    out_state->axis_x = g_axis_x.load(std::memory_order_relaxed);
    out_state->axis_y = g_axis_y.load(std::memory_order_relaxed);
    out_state->buttons = g_buttons.load(std::memory_order_relaxed) & kFaceButtonMask;
    if (out_state->active == 0) {
        out_state->axis_x = 0.0f;
        out_state->axis_y = 0.0f;
        out_state->buttons = 0;
    }
    return 1;
}

extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_MainActivity_nativeStart(JNIEnv*, jobject) {
    g_active.store(true, std::memory_order_release);
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "Android host lifecycle: resumed");
}
extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_MainActivity_nativeStop(JNIEnv*, jobject) {
    g_active.store(false, std::memory_order_release);
    ClearInput();
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "Android host lifecycle: paused");
}
extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_MainActivity_nativeSetInput(JNIEnv*, jobject, jfloat x, jfloat y, jint buttons) {
    if (!g_active.load(std::memory_order_acquire)) {
        ClearInput();
        return;
    }
    g_axis_x.store(ClampAxis(x), std::memory_order_relaxed);
    g_axis_y.store(ClampAxis(y), std::memory_order_relaxed);
    g_buttons.store(buttons & kFaceButtonMask, std::memory_order_relaxed);
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_kokocptt_don_MainActivity_nativeStatus(JNIEnv* env, jobject) {
    constexpr char status[] =
        "Android ARM64 host loaded. Touch state is exposed through the native input API; "
        "PS2 runtime and GS renderer are not integrated yet.";
    return env->NewStringUTF(status);
}
