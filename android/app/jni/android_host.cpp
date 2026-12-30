#include "android_host.h"

#include <android/asset_manager_jni.h>
#include <cstdlib>
#include <jni.h>
#include <SDL.h>
#include <SDL_system.h>
#include <sys/stat.h>

#include "android_atomic_file.h"
#include "android_surface_lifecycle.h"

static void AndroidConfigureSDLInput()
{
    // Android touch controls and physical gamepads have their own input paths.
    SDL_SetHintWithPriority(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0", SDL_HINT_OVERRIDE);
    SDL_Log("Android SDL input: accelerometer joystick disabled");
}

namespace {
AndroidGameEntry bloodEntry = nullptr;
}

std::string AndroidGameConfigDirectory()
{
    auto const *home = SDL_AndroidGetInternalStoragePath();
    return home ? std::string(home) + "/.config/eduke32" : std::string();
}

extern "C" void AndroidRegisterBloodEntry(AndroidGameEntry entry)
{
    bloodEntry = entry;
}

extern "C" int AndroidRunGameSession(const char *game, AndroidGameEntry entry, int argc, char **argv)
{
    if (!entry)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Android platform: no entry for %s", game);
        return 1;
    }

    AndroidConfigureSDLInput();
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    if (auto const *home = SDL_AndroidGetInternalStoragePath())
    {
        setenv("HOME", home, 1);
        auto const root = std::string(home) + "/.config";
        auto const config = AndroidGameConfigDirectory();
        mkdir(root.c_str(), 0700);
        mkdir(config.c_str(), 0700);
        setenv("EDUKE32_TOUCH_SETTINGS", (config + "/android-touch.cfg").c_str(), 1);
    }

    SDL_Log("Android platform enter: game=%s", game);
    int const status = entry(argc, argv);
    SDL_Log("Android platform exit: game=%s status=%d", game, status);
    return status;
}

extern "C" int AndroidRunRegisteredBlood(int argc, char **argv)
{
    return AndroidRunGameSession("nblood", bloodEntry, argc, argv);
}

extern "C" void AndroidUpdateMobileHalt(int *halted, Uint32 eventType)
{
    int const action = AndroidSurfaceLifecycle::reduceMobileHalt(eventType);
    if (action >= 0) *halted = action;
}

extern "C" uint32_t AndroidSurfaceEventActions(Uint8 event, uint32_t policy)
{
    return AndroidSurfaceLifecycle::reduceWindowEvent(event, policy);
}

extern "C" void AndroidOpenControlLayout()
{
    auto *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    auto activity = env ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
    if (!activity) return;
    auto type = env->GetObjectClass(activity);
    auto method = type ? env->GetMethodID(type, "openControlLayout", "()V") : nullptr;
    if (method) env->CallVoidMethod(activity, method);
    env->DeleteLocalRef(type);
    env->DeleteLocalRef(activity);
    if (env->ExceptionCheck())
    {
        env->ExceptionClear();
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Cannot open the touch layout editor");
    }
}

extern "C" bool AndroidInstallBundledSoundFont(char const *path)
{
    auto *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    auto activity = env ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
    if (!activity) return false;
    auto type = env->GetObjectClass(activity);
    auto method = type ? env->GetMethodID(type, "getAssets", "()Landroid/content/res/AssetManager;") : nullptr;
    auto object = method ? env->CallObjectMethod(activity, method) : nullptr;
    auto *assets = object ? AAssetManager_fromJava(env, object) : nullptr;
    auto *asset = assets ? AAssetManager_open(assets, "GeneralUser GS SoftSynth v1.44.sf2", AASSET_MODE_STREAMING) : nullptr;
    bool ready = false;
    if (asset)
    {
        auto const length = AAsset_getLength64(asset);
        struct stat info;
        ready = length > 0 && stat(path, &info) == 0 && S_ISREG(info.st_mode) && info.st_size == length;
        if (!ready && length > 0)
            ready = AndroidWriteFileAtomically(path, [&](FILE *file) {
                char data[64 * 1024];
                int count;
                off64_t total = 0;
                while ((count = AAsset_read(asset, data, sizeof(data))) > 0)
                {
                    if (fwrite(data, 1, count, file) != static_cast<size_t>(count)) return false;
                    total += count;
                }
                return count == 0 && total == length;
            });
        AAsset_close(asset);
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->DeleteLocalRef(object);
    env->DeleteLocalRef(type);
    env->DeleteLocalRef(activity);
    return ready;
}
