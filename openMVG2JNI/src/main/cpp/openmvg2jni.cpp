#include <jni.h>
#include <string>

static_assert(__cplusplus == 202302);

#define METHOD(T, NAME, ...)                                \
    extern "C"                                              \
    JNIEXPORT T JNICALL                                     \
    Java_com_dv_apps_xyz_openmvg_jni_OpenMVG2JNI_##NAME     \
    (JNIEnv* env, jobject thiz __VA_OPT__(,) __VA_ARGS__)

METHOD(jstring, stringFromJNI, jstring name) {
    auto const chars = env->GetStringUTFChars(name, nullptr);
    auto const hello = "from C++ JNI: ";
    auto container = std::string(hello) + chars;
    env->ReleaseStringUTFChars(name, chars);
    return env->NewStringUTF(container.c_str());
}