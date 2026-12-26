#pragma once
#include <cstdint>
#include <type_traits>

// Borrowed buffers, valid only during the synchronous mix callback.
struct PcmVoiceState
{
    void const *source;
    uint32_t position, rate;
    int32_t volume, left, right, goalLeft, goalRight;
};

struct PcmMixContext
{
    void *destination;
    int32_t rightOffsetBytes, globalVolume, smoothFactor;
};

static_assert(std::is_trivial_v<PcmVoiceState> && std::is_standard_layout_v<PcmVoiceState>);
static_assert(std::is_trivial_v<PcmMixContext> && std::is_standard_layout_v<PcmMixContext>);

template <typename Sample, bool StereoSource, bool StereoOutput>
uint32_t PcmMix(PcmVoiceState &voice, PcmMixContext &mix, uint32_t frames);
