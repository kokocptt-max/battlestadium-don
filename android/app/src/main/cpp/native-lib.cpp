#include <jni.h>
#include <android/log.h>

#include <atomic>

namespace {
constexpr char kLogTag[] = "DON-Android";
std::atomic<bool> g_active{false};
std::atomic<float> g_axis_x{0.0f};
std::atomic<float> g_axis_y{0.0f};
std::atomic<int> g_buttons{0};
}

extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_MainActivity_nativeStart(JNIEnv*, jobject) {
    g_active.store(true, std::memory_order_release);
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "Android host lifecycle: resumed");
}

extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_MainActivity_nativeStop(JNIEnv*, jobject) {
    g_active.store(false, std::memory_order_release);
    g_axis_x.store(0.0f, std::memory_order_relaxed);
    g_axis_y.store(0.0f, std::memory_order_relaxed);
    g_buttons.store(0, std::memory_order_relaxed);
    __android_log_print(ANDROID_LOG_INFO, kLogTag, "Android host lifecycle: paused");
}

extern "C" JNIEXPORT void JNICALL
Java_com_kokocptt_don_MainActivity_nativeSetInput(
        JNIEnv*, jobject, jfloat x, jfloat y, jint buttons) {
    g_axis_x.store(x, std::memory_order_relaxed);
    g_axis_y.store(y, std::memory_order_relaxed);
    g_buttons.store(buttons, std::memory_order_relaxed);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_kokocptt_don_MainActivity_nativeStatus(JNIEnv* env, jobject) {
    constexpr char status[] =
            "Android ARM64 host shell loaded. Touch input bridge and lifecycle are active; "
            "PS2 runtime and GS renderer are not integrated yet.";
    return env->NewStringUTF(status);
}
