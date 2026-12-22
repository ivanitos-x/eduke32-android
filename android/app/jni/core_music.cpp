#include "android_music_player.h"
#include <SDL_system.h>
#include <jni.h>
#include "_multivc.h"

// One game runs per Android game process. The active client owns VoiceList,
// while these values are shared by the mix kernels and set by the client.
char *MV_MixDestination;
int MV_RightChannelOffset;
fix16_t MV_GlobalVolume = fix16_one;
fix16_t MV_VolumeSmoothFactor = fix16_one;

namespace AndroidSoundtrack {
bool control(Operation command, int track, int volume, bool loop)
{
    auto *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    if (!env) return false;
    auto activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!activity) return false;
    auto cls = env->GetObjectClass(activity);
    auto method = env->GetMethodID(cls, "androidMusic", "(IIIZ)Z");
    bool ok = method && env->CallBooleanMethod(activity, method, command, track, volume, loop);
    if (env->ExceptionCheck()) { env->ExceptionClear(); ok = false; }
    env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    return ok;
}
}
