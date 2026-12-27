// PlayStation XA (ADPCM) decoder kernels factored without arithmetic changes from xa.cpp.
#include "compat.h"
#include "android_xa_decode.h"
#define USE_FXD 1
#define kNumOfSamples 224
#define kNumOfSGs 18
#define kBufSize (kNumOfSGs*kNumOfSamples*(16/8))
#define FXD_Pcm16ToFxd(dt) ((int)dt*2)
#define FXD_FxdToPcm16(dt) (max(min((dt)/2,32767),-32768))
typedef int8_t SoundGroup[128];
struct XASector { int8_t sectorFiller[48]; SoundGroup SoundGroups[18]; };
static_assert(sizeof(XASector) == 2352 && kBufSize == 8064, "XA sector/output ABI");
#define XA_STATE_TYPE AndroidXaHistory
#include "xa_decode_kernels.inc"
extern "C" void AndroidXa_decodeMono(const int8_t *sector, AndroidXaHistory *history, int8_t *output)
{
    decodeSoundSectMono(reinterpret_cast<const XASector *>(sector), history, output);
}
extern "C" void AndroidXa_decodeStereo(const int8_t *sector, AndroidXaHistory *history, int8_t *output)
{
    decodeSoundSectStereo(reinterpret_cast<const XASector *>(sector), history, output);
}
