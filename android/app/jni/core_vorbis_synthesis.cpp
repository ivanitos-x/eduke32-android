#define OV_EXCLUDE_STATIC_CALLBACKS
#include "minivorbis.h"
#include "vorbis_shared_tables.h"
#include "vorbis_synthesis_api.h"

#define VORBIS_PCM_WINDOW(index) AndroidVorbis_Window(index)
#include "vorbis_synthesis_kernels.inc"
#undef VORBIS_PCM_WINDOW

extern "C" int AndroidVorbis_SynthesisBlockin(vorbis_dsp_state *state, vorbis_block *block,
                                            const long *blockSizes, int halfRate,
                                            const int *windows, ogg_int64_t *sampleCount)
{
    return vorbisSynthesisBlockin(state, block, blockSizes, halfRate, windows, sampleCount);
}

extern "C" int AndroidVorbis_SynthesisLapout(vorbis_dsp_state *state, float ***pcm,
                                           const long *blockSizes, int halfRate)
{
    return vorbisSynthesisLapout(state, pcm, blockSizes, halfRate);
}
