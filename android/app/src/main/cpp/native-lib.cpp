#include <jni.h>

extern "C" JNIEXPORT jstring JNICALL
Java_com_kokocptt_don_MainActivity_nativeStatus(JNIEnv* env, jclass /* clazz */) {
    constexpr char status[] = "Native JNI library loaded successfully. ABI: arm64-v8a";
    return env->NewStringUTF(status);
}
