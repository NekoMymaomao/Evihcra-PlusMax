// Android JNI 桥：包名 com.evihcra.plusmax（脱敏，无私人标识）。
// 与原仓库 src/android/jni.cpp 同构，仅暴露 generate / restore 两个核心能力。
#include "plusmax/core.hpp"
#ifdef ANDROID
#include <jni.h>

extern "C" JNIEXPORT jstring JNICALL
Java_com_evihcra_plusmax_MainActivity_generate(JNIEnv *env, jobject thiz,
                                               jstring jsrc, jstring jout, jint times) {
    (void)thiz;
    const char *src = env->GetStringUTFChars(jsrc, nullptr);
    const char *out = env->GetStringUTFChars(jout, nullptr);
    plusmax::Result r = plusmax::generate(src, out, (std::uint32_t)times);
    env->ReleaseStringUTFChars(jsrc, src);
    env->ReleaseStringUTFChars(jout, out);
    char b[160];
    std::snprintf(b, sizeof(b), "%.3f,%llu,%llu,%d", r.ratio,
                  (unsigned long long)r.archive, (unsigned long long)r.original, r.ok);
    return env->NewStringUTF(b);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_evihcra_plusmax_MainActivity_restore(JNIEnv *env, jobject thiz,
                                              jstring jpkg, jstring jout) {
    (void)thiz;
    const char *pkg = env->GetStringUTFChars(jpkg, nullptr);
    const char *out = env->GetStringUTFChars(jout, nullptr);
    int r = plusmax::restore(pkg, out);
    env->ReleaseStringUTFChars(jpkg, pkg);
    env->ReleaseStringUTFChars(jout, out);
    char b[32];
    std::snprintf(b, sizeof(b), "%d", r);
    return env->NewStringUTF(b);
}
#endif
