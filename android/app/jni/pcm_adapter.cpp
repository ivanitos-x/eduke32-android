#include "_multivc.h"
#include "core_pcm.h"
#include "../../../source/audiolib/src/mix_reverb.inc"

// Build this wrapper with the caller's VoiceNode. Its async task never crosses the ABI.
template <typename Sample, bool StereoSource, bool StereoOutput>
static uint32_t mixVoice(VoiceNode * const voice, uint32_t frames)
{
    PcmVoiceState state{voice->sound, voice->position, voice->RateScale, voice->volume,
                        voice->PannedVolume.Left, StereoOutput ? voice->PannedVolume.Right : 0,
                        voice->GoalVolume.Left, StereoOutput ? voice->GoalVolume.Right : 0};
    PcmMixContext mix{MV_MixDestination, StereoOutput ? MV_RightChannelOffset : 0, MV_GlobalVolume, MV_VolumeSmoothFactor};
    auto const position = PcmMix<Sample, StereoSource, StereoOutput>(state, mix, frames);
    voice->PannedVolume.Left = state.left;
    if constexpr (StereoOutput) voice->PannedVolume.Right = state.right;
    MV_MixDestination = static_cast<char *>(mix.destination);
    return position;
}

template <typename S, typename D>
uint32_t MV_MixMono(VoiceNode * const voice, uint32_t frames)
{
    return mixVoice<S, false, false>(voice, frames);
}
template uint32_t MV_MixMono<uint8_t, int16_t>(VoiceNode * const, uint32_t);
template uint32_t MV_MixMono<int16_t, int16_t>(VoiceNode * const, uint32_t);

template <typename S, typename D>
uint32_t MV_MixStereo(VoiceNode * const voice, uint32_t frames)
{
    return mixVoice<S, false, true>(voice, frames);
}
template uint32_t MV_MixStereo<uint8_t, int16_t>(VoiceNode * const, uint32_t);
template uint32_t MV_MixStereo<int16_t, int16_t>(VoiceNode * const, uint32_t);

template <typename S, typename D>
uint32_t MV_MixMonoStereo(VoiceNode * const voice, uint32_t frames)
{
    return mixVoice<S, true, false>(voice, frames);
}
template uint32_t MV_MixMonoStereo<uint8_t, int16_t>(VoiceNode * const, uint32_t);
template uint32_t MV_MixMonoStereo<int16_t, int16_t>(VoiceNode * const, uint32_t);

template <typename S, typename D>
uint32_t MV_MixStereoStereo(VoiceNode * const voice, uint32_t frames)
{
    return mixVoice<S, true, true>(voice, frames);
}
template uint32_t MV_MixStereoStereo<uint8_t, int16_t>(VoiceNode * const, uint32_t);
template uint32_t MV_MixStereoStereo<int16_t, int16_t>(VoiceNode * const, uint32_t);
