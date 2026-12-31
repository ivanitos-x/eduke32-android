#include "android_music_player.h"
#include "android_activity_call.h"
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
    AndroidActivityCall call;
    auto method = call.method("androidMusic", "(IIIZ)Z");
    bool const ok = method && call.env->CallBooleanMethod(call.activity, method, command, track, volume, loop);
    return !call.clearException() && ok;
}
}
