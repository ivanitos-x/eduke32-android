#pragma once
#include <jni.h>
#include <SDL_system.h>

// A call-local owner. Never retain an Activity or its JNIEnv across callbacks,
// threads, or game sessions; SDL supplies the current Activity for each call.
namespace {
struct AndroidActivityCall
{
    JNIEnv *const env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    jobject const activity = env && !env->ExceptionCheck() ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
    jclass const type = activity && !env->ExceptionCheck() ? env->GetObjectClass(activity) : nullptr;

    AndroidActivityCall() = default;
    AndroidActivityCall(AndroidActivityCall const &) = delete;
    AndroidActivityCall &operator=(AndroidActivityCall const &) = delete;

    ~AndroidActivityCall()
    {
        if (type) env->DeleteLocalRef(type);
        if (activity) env->DeleteLocalRef(activity);
    }

    jmethodID method(char const *name, char const *signature) const
    {
        return type && !env->ExceptionCheck() ? env->GetMethodID(type, name, signature) : nullptr;
    }

    bool clearException() const
    {
        if (!env || !env->ExceptionCheck()) return false;
        env->ExceptionClear();
        return true;
    }
};
}
