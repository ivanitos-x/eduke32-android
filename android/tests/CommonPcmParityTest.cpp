// Synthetic tests of the eight existing MultiVoc callbacks. Link either the
// original mix.cpp + mixst.cpp or the Android adapter and core_pcm.cpp.
#include "_multivc.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef _WIN32
namespace loguru {
void log_and_abort(int, char const *, char const *, unsigned, char const *, ...) { std::abort(); }
}
#endif

char *MV_MixDestination;
int MV_RightChannelOffset;
fix16_t MV_GlobalVolume, MV_VolumeSmoothFactor;

static uint64_t digest = 14695981039346656037ULL;
static void capture(void const *data, size_t size)
{
    auto bytes = static_cast<unsigned char const *>(data);
    while (size--) digest = (digest ^ *bytes++) * 1099511628211ULL;
}
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::abort(); } } while (0)

int main()
{
    using Callback = uint32_t (*)(VoiceNode *, uint32_t);
    Callback const callbacks[] = {
        MV_MixMono<uint8_t,int16_t>, MV_MixStereo<uint8_t,int16_t>,
        MV_MixMono<int16_t,int16_t>, MV_MixStereo<int16_t,int16_t>,
        MV_MixMonoStereo<uint8_t,int16_t>, MV_MixStereoStereo<uint8_t,int16_t>,
        MV_MixMonoStereo<int16_t,int16_t>, MV_MixStereoStereo<int16_t,int16_t>
    };
    uint8_t u8[128];
    int16_t s16[128];
    for (int i=0; i<128; ++i)
    {
        u8[i] = uint8_t(i*113);
        s16[i] = int16_t((i*16381 & 65535) - 32768);
    }
    u8[1]=255; u8[2]=128; s16[1]=32767; s16[2]=0;
    unsigned calls=0;
    for (int k=0; k<8; ++k)
    for (uint32_t rate : {0u, 32768u, 65536u, 101233u, 131072u})
    for (int smooth : {0, 711, 32768, 65536})
    for (int gain : {0, 41777, 65536})
    for (int reverse : {0, 1})
    {
        int16_t dst[64], initial[64];
        for (int i=0;i<64;++i) dst[i]=initial[i]=int16_t((i%4<2 ? -1 : 1)*(reverse ? 32760:19));
        VoiceNode v{};
        v.sound = static_cast<char const *>(k&2 ? static_cast<void const *>(s16) : static_cast<void const *>(u8));
        v.RateScale=rate; v.position=15971;
        v.volume=reverse ? 65536 : 51377;
        v.PannedVolume={reverse ? 65536 : 127, reverse ? 0 : 65536};
        v.GoalVolume={reverse ? 5 : 65536, reverse ? 65536 : 0};
        MV_GlobalVolume=gain; MV_VolumeSmoothFactor=smooth;
        MV_RightChannelOffset=(k&1) ? 2 : 1;
        MV_MixDestination=static_cast<char *>(static_cast<void *>(dst+2));
        for (uint32_t frames : {1u, 7u, 15u})
        {
            auto const start=v.position;
            auto const right=v.PannedVolume.Right;
            auto const dest=MV_MixDestination;
            auto const next=callbacks[k](&v,frames);
            CHECK(v.position==start && next==start+frames*rate);
            CHECK(MV_MixDestination==dest+frames*((k&1)?4:2));
            if (!(k&1)) CHECK(v.PannedVolume.Right==right);
            CHECK(dst[1]==initial[1] && dst[48]==initial[48]);
            if (!gain) CHECK(!std::memcmp(dst,initial,sizeof(dst)));
            capture(dst,sizeof(dst)); capture(&next,sizeof(next));
            capture(&v.PannedVolume.Left,sizeof(fix16_t)); capture(&v.PannedVolume.Right,sizeof(fix16_t));
            v.position=next;
            ++calls;
        }
    }
    std::printf("PCM %u calls, digest %016llx\n",calls,static_cast<unsigned long long>(digest));
    CHECK(calls==2880);
    CHECK(digest==0xf85b1b90e5356212ULL);
}
