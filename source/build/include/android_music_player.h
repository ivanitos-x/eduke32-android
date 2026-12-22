#pragma once
#ifdef __ANDROID__

// AndroidMusicPlayer.control uses these operations on the engine thread.
namespace AndroidSoundtrack {
enum Operation { Stop, Play, Pause, Volume, Playing };

bool control(Operation command, int track=0, int volume=0, bool loop=false);
}
#endif
