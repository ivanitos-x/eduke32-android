
/**
 * PlayStation XA (ADPCM) source support for MultiVoc
 * Adapted and remixed from superxa2wav
 */

#include "_multivc.h"
#include "compat.h"
#include "multivoc.h"
#include "pitch.h"
#include "pragmas.h"

//#define NO_XA_HEADER

#define USE_FXD 1

#define kNumOfSamples   224
#define kNumOfSGs       18
#define TTYWidth        80

#define kBufSize (kNumOfSGs*kNumOfSamples*(16/8))
#define kSamplesMono (kNumOfSGs*kNumOfSamples)
#define kSamplesStereo (kNumOfSGs*kNumOfSamples/2)

/* ADPCM */
#define XA_DATA_START   (0x44-48)

#define FXD_FxdToPCM(dt)        (max(min((int16_t)((dt)>>16), 32767), -32768))
#define DblToPCM(dt)            (int16_t)(max(min((dt), 32767), -32768))

#if USE_FXD
#define FXD_FxdToPcm16(dt)      (max(min((dt)/2, 32767), -32768))
#define FXD_Pcm16ToFxd(dt)      ((int)dt*2)
#endif

typedef struct {
   void * ptr;
   size_t length;
   size_t pos;

#if USE_FXD
   int t1, t2;
   int t1_x, t2_x;
#else
   double t1, t2;
   double t1_x, t2_x;
#endif

   int8_t block[kBufSize];

   VoiceNode *owner;
} xa_data;

typedef int8_t SoundGroup[128];

typedef struct XASector {
    int8_t     sectorFiller[48];
    SoundGroup SoundGroups[18];
} XASector;

#if defined(__ANDROID__) && (defined(EDUKE_CORE_CLIENT) || defined(EDUKE_SHARED_XA))
#include "android_xa_decode.h"
static_assert(USE_FXD == 1 && sizeof(XASector) == 2352 && kBufSize == 8064, "XA shared decoder ABI");
static void decodeSoundSectMono(XASector *ssct, xa_data *xad, int8_t *output)
{
    AndroidXaHistory h{ xad->t1, xad->t2, xad->t1_x, xad->t2_x };
    AndroidXa_decodeMono(reinterpret_cast<const int8_t *>(ssct), &h, output);
    xad->t1=h.t1; xad->t2=h.t2; xad->t1_x=h.t1_x; xad->t2_x=h.t2_x;
}
static void decodeSoundSectStereo(XASector *ssct, xa_data *xad, int8_t *output)
{
    AndroidXaHistory h{ xad->t1, xad->t2, xad->t1_x, xad->t2_x };
    AndroidXa_decodeStereo(reinterpret_cast<const int8_t *>(ssct), &h, output);
    xad->t1=h.t1; xad->t2=h.t2; xad->t1_x=h.t1_x; xad->t2_x=h.t2_x;
}
#else
#define XA_STATE_TYPE xa_data
#include "xa_decode_kernels.inc"
#undef XA_STATE_TYPE
#endif

int MV_GetXAPosition(VoiceNode *voice)
{
    auto xad = (xa_data *) voice->rawdataptr;
    return xad->pos;
}

void MV_SetXAPosition(VoiceNode *voice, int position)
{
    auto xad = (xa_data *) voice->rawdataptr;

    if (position < XA_DATA_START || (size_t)position >= xad->length)
    {
        position = XA_DATA_START;
        xad->t1 = xad->t2 = xad->t1_x = xad->t2_x = 0;
    }

    xad->pos = position;
}

/*---------------------------------------------------------------------
Function: MV_GetNextXABlock

Controls playback of XA data
---------------------------------------------------------------------*/

static playbackstatus MV_GetNextXABlock
(
 VoiceNode *voice
)
{
    auto xad = (xa_data *) voice->rawdataptr;
    XASector ssct;
    int coding;

    do
    {
        size_t bytes = xad->length - xad->pos;

        if (sizeof(XASector) < bytes)
            bytes = sizeof(XASector);

        memcpy(&ssct, (int8_t *)xad->ptr + xad->pos, bytes);
        xad->pos += bytes;
    }
#define SUBMODE_REAL_TIME_SECTOR (1 << 6)
#define SUBMODE_FORM             (1 << 5)
#define SUBMODE_AUDIO_DATA       (1 << 2)
    while (ssct.sectorFiller[46] != (SUBMODE_REAL_TIME_SECTOR | SUBMODE_FORM | SUBMODE_AUDIO_DATA));

    coding = ssct.sectorFiller[47];

    voice->channels = (coding & 3) + 1;
    voice->SamplingRate = (((coding >> 2) & 3) == 1) ? 18900 : 37800;

    // CODEDUP multivoc.c MV_SetVoicePitch
    voice->RateScale    = divideu64((uint64_t)voice->SamplingRate * voice->PitchScale, MV_MixRate);
    voice->FixedPointBufferSize = (voice->RateScale * MV_MIXBUFFERSIZE) - voice->RateScale;
    MV_SetVoiceMixMode(voice);

    uint32_t samples;

    if (voice->channels == 2)
    {
        decodeSoundSectStereo(&ssct, xad, xad->block);
        samples = kSamplesStereo;
    }
    else
    {
        decodeSoundSectMono(&ssct, xad, xad->block);
        samples = kSamplesMono;
    }

    voice->sound    = (char *)xad->block;
    voice->length   = samples << 16;
    voice->position = 0;

    if (xad->length == xad->pos)
    {
        if (voice->Loop.Size > 0)
        {
            xad->pos = XA_DATA_START;
            xad->t1 = xad->t2 = xad->t1_x = xad->t2_x = 0;
        }
        else
            return NoMoreData;
    }

    return KeepPlaying;
}


/*---------------------------------------------------------------------
Function: MV_PlayXA3D

Begin playback of sound data at specified angle and distance
from listener.
---------------------------------------------------------------------*/

int MV_PlayXA3D(char *ptr, uint32_t length, int loophow, int pitchoffset, int angle, int distance, int priority, fix16_t volume,
                    intptr_t callbackval)
{
    int left;
    int right;
    int mid;
    int vol;
    int status;

    if (!MV_Installed)
        return MV_SetErrorCode(MV_NotInstalled);

    if (distance < 0)
    {
        distance = -distance;
        angle += MV_NUMPANPOSITIONS / 2;
    }

    vol = MIX_VOLUME(distance);

    // Ensure angle is within 0 - 127
    angle &= MV_MAXPANPOSITION;

    left  = MV_PanTable[angle][vol].left;
    right = MV_PanTable[angle][vol].right;
    mid   = max(0, 255 - distance);

    status = MV_PlayXA(ptr, length, loophow, -1, pitchoffset, mid, left, right, priority, volume, callbackval);

    return status;
}


/*---------------------------------------------------------------------
Function: MV_PlayXA

Begin playback of sound data with the given sound levels and
priority.
---------------------------------------------------------------------*/

int MV_PlayXA(char *ptr, uint32_t length, int loopstart, int loopend, int pitchoffset, int vol, int left, int right,
                  int priority, fix16_t volume, intptr_t callbackval)
{
   UNREFERENCED_PARAMETER(loopend);

   if (!MV_Installed)
       return MV_SetErrorCode(MV_NotInstalled);

   // Request a voice from the voice pool
   auto voice = MV_AllocVoice(priority, sizeof(xa_data));

   if (voice == nullptr)
       return MV_SetErrorCode(MV_NoVoices);

   auto xad = (xa_data *)voice->rawdataptr;

   xad->ptr = ptr;
   xad->pos = XA_DATA_START;
   xad->t1 = xad->t2 = xad->t1_x = xad->t2_x = 0;
   xad->length = length;

   xad->owner = voice;

   voice->wavetype    = FMT_XA;
   voice->GetSound    = MV_GetNextXABlock;
   voice->NextBlock   = (char *)xad->block;
   voice->PitchScale  = PITCH_GetScale(pitchoffset);
   voice->priority    = priority;
   voice->callbackval = callbackval;

   voice->bits        = 16;

   voice->Paused      = FALSE;

   voice->Loop = { nullptr, nullptr, 0, loopstart >= 0 };

   MV_SetVoiceVolume(voice, vol, left, right, volume);
   MV_PlayVoice(voice);

   return voice->handle;
}


void MV_ReleaseXAVoice(VoiceNode * voice)
{
    Bassert(voice->wavetype == FMT_XA && voice->rawdataptr != nullptr && voice->rawdatasiz == sizeof(xa_data));

    if (MV_LazyAlloc)
        return;

    auto xad = (xa_data *)voice->rawdataptr;

    voice->rawdataptr = nullptr;
    voice->rawdatasiz = 0;

    ALIGNED_FREE_AND_NULL(xad);
}
