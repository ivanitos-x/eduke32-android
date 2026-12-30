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

#include <math.h>
#if defined(_WIN32) && !defined(__SYMBIAN32__)
#define rint(x) (floor((x)+0.5f))
#endif
// Both inputs are float; the original C++ caller resolves atan(float) to atanf.
#define toBARK(n) (13.1f*atanf(.00074f*(n))+2.24f*atanf((n)*(n)*1.85e-8f)+1e-4f*(n))
#define toOC(n) (log(n)*1.442695f-5.965784f)
#define fromOC(o) (exp(((o)+5.965784f)*.693147f))

extern "C" void AndroidVorbis_FillPsyLookup(float *ath, long *bark, long *octave,
                                            const float *athTable, int n, long rate, long shiftoc,
                                            int lowMin, int highMin, float lowWindow, float highWindow)
{
  long i,j,lo=-99,hi=1;
  for(i=0,j=0;i<88-1;i++){
    int endpos=rint(fromOC((i+1)*.125-2.)*2*n/rate);
    float base=athTable[i];
    if(j<endpos){
      float delta=(athTable[i+1]-base)/(endpos-j);
      for(;j<endpos && j<n;j++){
        ath[j]=base+100.;
        base+=delta;
      }
    }
  }

  for(;j<n;j++){
    ath[j]=ath[j-1];
  }

  for(i=0;i<n;i++){
    float barkValue=toBARK(rate/(2*n)*i);

    for(;lo+lowMin<i &&
          toBARK(rate/(2*n)*lo)<(barkValue-lowWindow);lo++);

    for(;hi<=n && (hi<i+highMin ||
          toBARK(rate/(2*n)*hi)<(barkValue+highWindow));hi++);

    bark[i]=((lo-1)*65536L)+(hi-1);

  }

  for(i=0;i<n;i++)
    octave[i]=toOC((i+.25f)*.5*rate/n)*(1<<(shiftoc+1))+.5f;
}
#undef toBARK
#undef toOC
#undef fromOC

#if defined(_WIN32) && !defined(__SYMBIAN32__)
#undef rint
#endif
