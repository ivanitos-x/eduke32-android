#include "android_menu_runtime.h"

#include <algorithm>
#include <atomic>
#include <jni.h>
#include <SDL.h>
#include <SDL_system.h>

namespace
{
std::atomic<int> pendingRenderer{-1};

struct GameActivity
{
    JNIEnv *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    jobject activity = env ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
    jclass type = activity ? env->GetObjectClass(activity) : nullptr;

    ~GameActivity()
    {
        if (type)
            env->DeleteLocalRef(type);
        if (activity)
            env->DeleteLocalRef(activity);
        if (env && env->ExceptionCheck())
        {
            env->ExceptionClear();
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Android video menu call failed");
        }
    }

    jmethodID method(const char *name, const char *signature) const
    {
        return type ? env->GetMethodID(type, name, signature) : nullptr;
    }

    void set(const char *name, int value) const
    {
        if (auto id = method(name, "(I)V"))
            env->CallVoidMethod(activity, id, static_cast<jint>(value));
    }
};
}

int AndroidMenuFrameRates(int *rates, int capacity)
{
    if (capacity <= 0)
        return 0;

    const GameActivity game;
    if (auto method = game.method("getMenuFrameRates", "()[I"))
    {
        auto values = static_cast<jintArray>(game.env->CallObjectMethod(game.activity, method));
        if (values)
        {
            const int count = std::min(capacity, game.env->GetArrayLength(values));
            game.env->GetIntArrayRegion(values, 0, count, rates);
            game.env->DeleteLocalRef(values);
            if (count > 0 && !game.env->ExceptionCheck())
                return count;
        }
    }
    rates[0] = 60;
    return 1;
}

int AndroidMenuCurrentRefreshRate()
{
    const GameActivity game;
    if (auto method = game.method("getMenuCurrentRefreshRate", "()I"))
    {
        const int rate = game.env->CallIntMethod(game.activity, method);
        if (rate >= 30 && rate <= 1000)
            return rate;
    }
    return 60;
}

void AndroidMenuSelectFrameRate(int rate)
{
    GameActivity{}.set("setMenuFrameRate", rate);
}

void AndroidMenuOpenRenderer(int current)
{
    GameActivity{}.set("openRendererMenu", current);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeQueueRenderer(JNIEnv *, jclass, jint mode)
{
    pendingRenderer.store(mode == 2 || mode == 3 ? mode : -1, std::memory_order_relaxed);
}

int AndroidMenuTakeRenderer()
{
    return pendingRenderer.exchange(-1, std::memory_order_relaxed);
}

void AndroidMenuReportRenderer(int mode)
{
    GameActivity{}.set("onMenuRendererResult", mode);
}
