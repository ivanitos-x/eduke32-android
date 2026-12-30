#pragma once
#include <stddef.h>

// The client allocates and frees the result using its existing codec allocator.
extern "C" float ***AndroidVorbis_SetupToneCurves(const float *curveatt, const float *ath,
                                                 float binHz, int n, float centerBoost,
                                                 float centerDecay, void *(*allocate)(size_t));

// Fields have the same scalar types as minivorbis's caller-owned look and
// tuning structs. Only tone masking needs the view; it owns no storage.
struct VorbisPsyToneView
{
    int n;
    float ***tonecurves;
    const float *ath;
    const long *octave;
    long firstoc, shiftoc;
    int eighth_octave_lines, total_octave_lines;
    float max_curve_dB, tone_abs_limit, ath_adjatt, ath_maxatt;
};

extern "C" void AndroidVorbis_NoiseMask(int n, const long *bark, float *logmdct, float *logmask,
                                        int fixed, const float *noisecompand);
extern "C" void AndroidVorbis_ToneMask(const VorbisPsyToneView *p, float *logfft, float *logmask,
                                       float global_specmax, float local_specmax);
extern "C" void AndroidVorbis_PsyMix(int n, float *noise, float *tone, int offset_select,
                                     float *logmask, float *mdct, float *logmdct,
                                     float toneatt, float cx, const float *noiseoffset, float noisemaxsupp);

extern "C" void AndroidVorbis_FillPsyLookup(float *ath, long *bark, long *octave,
                                            const float *athTable, int n, long rate, long shiftoc,
                                            int lowMin, int highMin, float lowWindow, float highWindow);
