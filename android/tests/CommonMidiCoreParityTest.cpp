/*
 * Synthetic MIDI number/VLQ/clock characterization. Link with
 * android/app/jni/core_midi.cpp and include source/build/include.
 * No songs, resources, or audio devices are needed.
 */
#include "android_midi_core.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <type_traits>
#include <cstddef>
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); std::abort(); } } while (0)
using namespace AndroidMidiCore;
static_assert(std::is_trivial_v<TickState> && std::is_standard_layout_v<TickState>);
static_assert(sizeof(TickState)==20 && alignof(TickState)==4 && offsetof(TickState,measure)==16);
static uint64_t digest=UINT64_C(14695981039346656037);
static void fold(uint32_t value)
{
    for(unsigned i=0;i<4;++i) digest=(digest^((value>>(i*8))&255u))*UINT64_C(1099511628211);
}
static void numberTests()
{
    unsigned char sample[]={0x00,0x01,0x80,0xff,0x55};
    uint32_t expected[]={0,0,1,0x180,0x180ff,0x180ff};
    for(std::size_t size=0;size<6;++size)
    {
        CHECK(static_cast<uint32_t>(ReadNumber(sample,size))==expected[size]);
        fold(expected[size]);
    }
    unsigned char high[]={0x80,0xff,0x7f,0x01};
    CHECK(ReadNumber(high,1)==128);
    CHECK(ReadNumber(high,2)==0x80ff);
    CHECK(ReadNumber(high,3)==0x80ff7f);
    unsigned char maximum[]={0x7f,0xff,0xff,0xff};
    CHECK(ReadNumber(maximum,4)==INT32_MAX);
    CHECK(ReadNumber(nullptr,0)==0);
    fold(ReadNumber(maximum,4));
}
static void deltaTests()
{
    const uint32_t values[]={0,1,127,128,255,16383,16384,2097151,2097152,0x0fffffff};
    char bytes[64]{};
    char *end=bytes;
    for(uint32_t value:values)
    {
        unsigned char parts[4];
        unsigned n=0;
        do {
            parts[n++]=static_cast<unsigned char>(value&127);
            value>>=7;
        } while(value);
        for(unsigned i=n;i>0;--i) *end++=static_cast<char>(parts[i-1]|(i>1?128:0));
    }
    char *cursor=bytes;
    for(uint32_t value:values)
    {
        unsigned expectedBytes=value<128?1:value<16384?2:value<2097152?3:4;
        char *prev=cursor;
        CHECK(static_cast<uint32_t>(ReadDelta(cursor))==value);
        CHECK(cursor-prev==expectedBytes);
        fold(value);fold(expectedBytes);
    }
    CHECK(cursor==end);
    char *second=bytes;
    CHECK(ReadDelta(second)==0 && cursor==end && second==bytes+1);
    char noncanonical[]={char(0x80),char(0x00),char(0x42)};
    char *p=noncanonical;
    CHECK(ReadDelta(p)==0 && p==noncanonical+2);
    CHECK(ReadDelta(p)==0x42 && p==noncanonical+3);
}
static void clockTests()
{
    for(int ticks:{1,24,96,480})
        for(int beats:{1,3,4,7})
        {
            TickState st{0,0,0,1,1};
            int const step=137;
            for(int i=1;i<=ticks*beats*3+2;++i)
            {
                AdvanceTick(st,step,ticks,beats);
                int const absoluteBeat=(i-1)/ticks;
                CHECK(st.position==static_cast<uint32_t>(i) && st.time==static_cast<uint32_t>(i*step));
                CHECK(st.tick==((i-1)%ticks)+1 && st.beat==absoluteBeat%beats+1 && st.measure==absoluteBeat/beats+1);
                fold(st.position);fold(st.time);fold(st.tick);fold(st.beat);fold(st.measure);
            }
        }
    TickState st{UINT32_MAX,UINT32_MAX-15,480,4,9};
    AdvanceTick(st,48,480,4);
    CHECK(st.position==0 && st.time==32 && st.tick==1 && st.beat==1 && st.measure==10);
    TickState other{40,200,9,5,20};
    AdvanceTick(other,7,4,3);
    CHECK(other.position==41 && other.time==207 && other.tick==2 && other.beat==1 && other.measure==22);
    CHECK(st.position==0 && st.measure==10);
    AdvanceTick(st,16,480,4);
    CHECK(st.position==1 && st.time==48 && st.tick==2);
    fold(st.time);
}
int main()
{
    numberTests(); deltaTests(); clockTests();
    std::printf("PASS MIDI number/VLQ/timing parity %016llx ABI=%zu/%zu\n",
        static_cast<unsigned long long>(digest),sizeof(TickState),alignof(TickState));
}
