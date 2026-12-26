/*
 * Synthetic OPL3/pitch characterization. No soundtrack, game data, or audio
 * device needed. Compile with source/audiolib/src/{opl3,pitch}.cpp and the
 * existing Build/audiolib headers.
 */
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include "opl3.h"
#include "pitch.h"

// MSVC emits unused allocator wrappers from compat.h. Link the real allocator
// support objects on that platform, but not the engine-wide logging runtime.
// The DSP fixture must never invoke this fatal allocator diagnostic; if it
// does, terminate rather than pretending allocation or logging succeeded.
#ifdef _WIN32
#include "log.h"
namespace loguru {
void log_and_abort(int, char const *, char const *file, unsigned line, char const *, ...)
{
    std::fprintf(stderr, "Unexpected allocator failure in DSP fixture at %s:%u\n", file, line);
    std::abort();
}
}
#endif


#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); return false; } } while (0)

static_assert(OPL_ENABLE_STEREOEXT == 1, "OPL stereo ABI changed");
static_assert(OPL_WRITEBUF_SIZE == 1024, "OPL write queue ABI changed");
#if INTPTR_MAX == INT64_MAX
static_assert(sizeof(opl3_slot) == 72 && alignof(opl3_slot) == 8, "OPL slot ABI changed");
static_assert(sizeof(opl3_channel) == 88 && alignof(opl3_channel) == 8, "OPL channel ABI changed");
static_assert(sizeof(opl3_writebuf) == 16 && alignof(opl3_writebuf) == 8, "OPL write ABI changed");
static_assert(sizeof(opl3_chip) == 20656 && alignof(opl3_chip) == 8, "OPL chip ABI changed");
static_assert(offsetof(opl3_channel,leftpan) == 64 && offsetof(opl3_channel,rightpan) == 68, "OPL pan ABI changed");
static_assert(offsetof(opl3_chip,stereoext) == 4226 && offsetof(opl3_chip,rateratio) == 4228, "OPL rate ABI changed");
#endif
using Frame = std::array<int16_t,2>;
constexpr int FRAMES = 8192;
using Wave = std::array<Frame,FRAMES>;
using WriteReg = void(*)(opl3_chip*,uint16_t,uint8_t);

static void setup(opl3_chip &chip, uint32_t rate, uint8_t pan, uint8_t fnum, WriteReg write)
{
    OPL3_Reset(&chip, rate);
    // Enable OPL3, use a single additive channel with only its carrier audible.
    write(&chip,0x105,0x01);
    write(&chip,0x20,0x21);
    write(&chip,0x23,0x21);
    write(&chip,0x40,0x3f);
    write(&chip,0x43,0x00);
    write(&chip,0x60,0xf0);
    write(&chip,0x63,0xf0);
    write(&chip,0x80,0x0f);
    write(&chip,0x83,0x0f);
    write(&chip,0xc0,static_cast<uint8_t>(pan|1));
    write(&chip,0xa0,fnum);
    write(&chip,0xb0,0x31);
}

static Wave record(opl3_chip &chip)
{
    Wave wave{};
    for(auto &frame:wave) OPL3_GenerateResampled(&chip,frame.data());
    return wave;
}

static uint64_t energy(const Wave &wave,int channel)
{
    uint64_t sum=0;
    for(int i=1024;i<FRAMES;++i) {
        int64_t n=wave[i][channel];
        sum+=static_cast<uint64_t>(n*n);
    }
    return sum;
}

static uint64_t digest(const Wave &wave)
{
    // Fixed little-endian serialization, independent of array object padding.
    uint64_t value=UINT64_C(14695981039346656037);
    for(auto const &frame:wave) for(int16_t sample:frame) {
        auto s=static_cast<uint16_t>(sample);
        value=(value^(s&255))*UINT64_C(1099511628211);
        value=(value^(s>>8))*UINT64_C(1099511628211);
    }
    return value;
}

static bool test_opl(uint32_t rate, WriteReg write)
{
    opl3_chip a{}, b{};
    OPL3_Reset(&a,rate);
    Wave silent=record(a);
    CHECK(energy(silent,0)==0 && energy(silent,1)==0);

    setup(a,rate,0x10,0x98,write);
    Wave left=record(a);
    CHECK(energy(left,0)>100u*FRAMES && energy(left,1)==0);

    setup(a,rate,0x20,0x98,write);
    Wave right=record(a);
    CHECK(energy(right,0)==0 && energy(right,1)>100u*FRAMES);

    setup(a,rate,0x30,0x98,write);
    Wave both=record(a);
    CHECK(energy(both,0)>0 && energy(both,1)>0);
    setup(a,rate,0x30,0x98,write);
    CHECK(record(a)==both);

    // Ensure the two chips keep separate phase, register and queue state.
    setup(a,rate,0x10,0x98,write);
    setup(b,rate,0x20,0xcb,write);
    Wave mixedA{},mixedB{};
    for(int i=0;i<FRAMES;++i) {
        OPL3_GenerateResampled(&a,mixedA[i].data());
        OPL3_GenerateResampled(&b,mixedB[i].data());
    }
    CHECK(mixedA==left);
    setup(b,rate,0x20,0xcb,write);
    CHECK(record(b)==mixedB);
    CHECK(mixedB!=right && energy(mixedB,0)==0 && energy(mixedB,1)>0);

    // Key-off and allow the envelope to decay; keep guard stereo semantics.
    write(&b,0xb0,0x11);
    Wave release=record(b);
    std::printf("release energy: %llu/%llu vs %llu\n",static_cast<unsigned long long>(energy(release,0)),static_cast<unsigned long long>(energy(release,1)),static_cast<unsigned long long>(energy(mixedB,1)));
    CHECK(energy(release,0)==0 && energy(release,1)<energy(mixedB,1));

    std::printf("OPL3 %uHz %s: stereo %016llx, left %016llx, independent-right %016llx\n",
        rate,write==OPL3_WriteReg?"direct":"buffered",
        static_cast<unsigned long long>(digest(both)),static_cast<unsigned long long>(digest(left)),
        static_cast<unsigned long long>(digest(mixedB)));
    return true;
}

static bool test_pitch()
{
    CHECK(PITCH_GetScale(0)==65536u);
    CHECK(PITCH_GetScale(1200)==131072u);
    CHECK(PITCH_GetScale(-1200)==32768u);
    CHECK(PITCH_GetScale(2400)==262144u);
    CHECK(PITCH_GetScale(-2400)==16384u);
    uint32_t prior=PITCH_GetScale(-2400);
    uint64_t hash=UINT64_C(14695981039346656037);
    for(int cents=-2400;cents<=2400;++cents) {
        const uint32_t scale=PITCH_GetScale(cents);
        CHECK(scale>=prior && PITCH_GetScale(cents)==scale);
        if(cents<=1200) CHECK(PITCH_GetScale(cents+1200)>=2u*scale && PITCH_GetScale(cents+1200)<=2u*scale+1);
        prior=scale;
        for(unsigned i=0;i<4;++i)hash=(hash^((scale>>(i*8))&255))*UINT64_C(1099511628211);
    }
    std::printf("Pitch: 4801 cents, octave anchors and deterministic table digest %016llx\n",static_cast<unsigned long long>(hash));
    return true;
}

int main()
{
    if(!test_pitch())return EXIT_FAILURE;
    for(uint32_t rate:{44100u,48000u}) {
        if(!test_opl(rate,OPL3_WriteReg)||!test_opl(rate,OPL3_WriteRegBuffered))return EXIT_FAILURE;
    }
    std::printf("OPL3 ABI: chip=%zu/%zu channel=%zu/%zu slot=%zu/%zu writebuf=%zu/%zu\n",
        sizeof(opl3_chip),alignof(opl3_chip),sizeof(opl3_channel),alignof(opl3_channel),
        sizeof(opl3_slot),alignof(opl3_slot),sizeof(opl3_writebuf),alignof(opl3_writebuf));
    return EXIT_SUCCESS;
}
