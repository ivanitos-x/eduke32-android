// Shared minivorbis psychoacoustic CPU execution; all state is supplied by clients.
#include <string.h>
#ifdef _WIN32
#include <malloc.h>
#else
#include <alloca.h>
#endif
#include "vorbis_psy_api.h"
#include "vorbis_psy_kernels.inc"

extern "C" void AndroidVorbis_NoiseMask(int n, const long *bark, float *logmdct, float *logmask,
                                        int fixed, const float *noisecompand)
{
    vorbisPsyNoiseMask(n, bark, logmdct, logmask, fixed, noisecompand);
}

extern "C" void AndroidVorbis_ToneMask(const VorbisPsyToneView *p, float *logfft, float *logmask,
                                       float global_specmax, float local_specmax)
{
    vorbisPsyToneMask(p, logfft, logmask, global_specmax, local_specmax);
}

extern "C" void AndroidVorbis_PsyMix(int n, float *noise, float *tone, int offset_select,
                                     float *logmask, float *mdct, float *logmdct,
                                     float toneatt, float cx, const float *noiseoffset, float noisemaxsupp)
{
    vorbisPsyMix(n, noise, tone, offset_select, logmask, mdct, logmdct, toneatt, cx,
                 noiseoffset, noisemaxsupp);
}
