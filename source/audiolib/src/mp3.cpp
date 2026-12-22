#ifdef __ANDROID__
#include "_multivc.h"

#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_STDIO
#ifndef EDUKE_CORE_CLIENT
#define MINIMP3_IMPLEMENTATION
#endif
#include "minimp3/minimp3_ex.h"

struct Mp3Voice
{
    mp3dec_ex_t decoder;
    mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    size_t pendingSamples;
};

static playbackstatus MV_GetNextMP3Block(VoiceNode *voice)
{
    auto &mp3 = *static_cast<Mp3Voice *>(voice->rawdataptr);
    size_t samples = mp3.pendingSamples;
    mp3.pendingSamples = 0;
    if (!samples)
    {
        samples = mp3dec_ex_read(&mp3.decoder, mp3.pcm, ARRAY_SIZE(mp3.pcm));
        if (!samples && !mp3.decoder.last_error && voice->Loop.Size > 0 && mp3dec_ex_seek(&mp3.decoder, 0) == 0)
            samples = mp3dec_ex_read(&mp3.decoder, mp3.pcm, ARRAY_SIZE(mp3.pcm));
    }

    if (!samples)
        return NoMoreData;

    voice->position = 0;
    voice->sound = reinterpret_cast<const char *>(mp3.pcm);
    voice->length = (samples / voice->channels) << 16;
    return KeepPlaying;
}

int MV_PlayMP3(char *ptr, uint32_t length, int loopstart, int /* loopend */, int pitchoffset,
               int vol, int left, int right, int priority, fix16_t volume, intptr_t callbackval)
{
    if (!MV_Installed)
        return MV_SetErrorCode(MV_NotInstalled);

    Mp3Voice mp3 = {};
    auto &decoder = mp3.decoder;
    if (mp3dec_ex_open_buf(&decoder, reinterpret_cast<const uint8_t *>(ptr), length, MP3D_SEEK_TO_SAMPLE) != 0)
        return MV_SetErrorCode(MV_InvalidFile);

    mp3.pendingSamples = mp3dec_ex_read(&decoder, mp3.pcm, ARRAY_SIZE(mp3.pcm));
    if (!mp3.pendingSamples || decoder.info.channels < 1 || decoder.info.channels > 2 || decoder.info.hz <= 0)
    {
        mp3dec_ex_close(&decoder);
        return MV_SetErrorCode(MV_InvalidFile);
    }

    auto voice = MV_AllocVoice(priority, sizeof(Mp3Voice));
    if (!voice)
    {
        mp3dec_ex_close(&decoder);
        return MV_SetErrorCode(MV_NoVoices);
    }

    *static_cast<Mp3Voice *>(voice->rawdataptr) = mp3;
    voice->wavetype = FMT_MP3;
    voice->bits = 16;
    voice->channels = decoder.info.channels;
    voice->priority = priority;
    voice->callbackval = callbackval;
    voice->Loop = { nullptr, nullptr, 0, loopstart >= 0 };
    voice->GetSound = MV_GetNextMP3Block;
    MV_SetVoicePitch(voice, decoder.info.hz, pitchoffset);
    MV_SetVoiceMixMode(voice);
    MV_SetVoiceVolume(voice, vol, left, right, volume);
    MV_PlayVoice(voice);
    return voice->handle;
}

int MV_GetMP3Position(VoiceNode *voice)
{
    auto const &mp3 = *static_cast<Mp3Voice const *>(voice->rawdataptr);
    return min<uint64_t>(mp3.decoder.cur_sample / voice->channels, INT32_MAX);
}

void MV_SetMP3Position(VoiceNode *voice, int position)
{
    auto &mp3 = *static_cast<Mp3Voice *>(voice->rawdataptr);
    if (mp3dec_ex_seek(&mp3.decoder, uint64_t(max(0, position)) * voice->channels) == 0)
    {
        mp3.pendingSamples = 0;
        voice->position = 0;
        voice->length = 0;
    }
}

void MV_ReleaseMP3Voice(VoiceNode *voice)
{
    auto &mp3 = *static_cast<Mp3Voice *>(voice->rawdataptr);
    mp3dec_ex_close(&mp3.decoder);
    ALIGNED_FREE_AND_NULL(voice->rawdataptr);
    voice->rawdatasiz = 0;
}
#endif
