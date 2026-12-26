/*
 Copyright (C) 2009 Jonathon Fowler <jf@jonof.id.au>

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

 See the GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

 */

#include "core_pcm.h"
#include "_multivc.h"

template <typename Sample, bool StereoSource, bool StereoOutput>
uint32_t PcmMix(PcmVoiceState &voice, PcmMixContext &mix, uint32_t frames)
{
    auto const * __restrict source = static_cast<Sample const *>(voice.source);
    auto * __restrict dest = static_cast<int16_t *>(mix.destination);
    auto const volume = fix16_fast_trunc_mul(voice.volume, mix.globalVolume);
    auto const smooth = [&](fix16_t gain, fix16_t goal) {
        return gain + fix16_fast_trunc_mul(goal - gain, mix.smoothFactor);
    };
    uint32_t position = voice.position;
    for (; frames; --frames)
    {
        uint32_t const index = (position >> 16) * (StereoSource ? 2u : 1u);
        int left = CONVERT_LE_SAMPLE_TO_SIGNED<Sample, int16_t>(source[index]);
        int right = left;
        if constexpr (StereoSource)
        {
            right = CONVERT_LE_SAMPLE_TO_SIGNED<Sample, int16_t>(source[index + 1]);
            if constexpr (!StereoOutput) left = (left + right) >> 1;
        }
        position += voice.rate;
        *dest = MIX_SAMPLES<int16_t>(SCALE_SAMPLE(left, fix16_fast_trunc_mul(volume, voice.left)), *dest);
        if constexpr (StereoOutput)
        {
            auto &out = dest[mix.rightOffsetBytes / sizeof(*dest)];
            out = MIX_SAMPLES<int16_t>(SCALE_SAMPLE(right, fix16_fast_trunc_mul(volume, voice.right)), out);
            voice.right = smooth(voice.right, voice.goalRight);
        }
        voice.left = smooth(voice.left, voice.goalLeft);
        dest += StereoOutput ? 2 : 1;
    }
    mix.destination = dest;
    return position;
}

template uint32_t PcmMix<uint8_t, false, false>(PcmVoiceState &, PcmMixContext &, uint32_t);
template uint32_t PcmMix<uint8_t, false, true>(PcmVoiceState &, PcmMixContext &, uint32_t);
template uint32_t PcmMix<uint8_t, true, false>(PcmVoiceState &, PcmMixContext &, uint32_t);
template uint32_t PcmMix<uint8_t, true, true>(PcmVoiceState &, PcmMixContext &, uint32_t);
template uint32_t PcmMix<int16_t, false, false>(PcmVoiceState &, PcmMixContext &, uint32_t);
template uint32_t PcmMix<int16_t, false, true>(PcmVoiceState &, PcmMixContext &, uint32_t);
template uint32_t PcmMix<int16_t, true, false>(PcmVoiceState &, PcmMixContext &, uint32_t);
template uint32_t PcmMix<int16_t, true, true>(PcmVoiceState &, PcmMixContext &, uint32_t);
