#pragma once

// The decoder supplies the state, block sizes, and window indices. The
// provider writes only to the PCM and bookkeeping of this decoder.
extern "C" int AndroidVorbis_SynthesisBlockin(vorbis_dsp_state *state, vorbis_block *block,
                                            const long *blockSizes, int halfRate,
                                            const int *windows, ogg_int64_t *sampleCount);

extern "C" int AndroidVorbis_SynthesisLapout(vorbis_dsp_state *state, float ***pcm,
                                           const long *blockSizes, int halfRate);
