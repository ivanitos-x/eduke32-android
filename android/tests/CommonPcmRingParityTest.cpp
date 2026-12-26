/*
 * Portable characterization of the shared Android PCM ring.
 * Link this test with android/app/jni/core_pcm_ring.cpp, including
 * source/build/include. No SDL device, game assets or external fixtures.
 *
 * The producer and pause/capture lifecycle below are deterministic test stubs;
 * the byte transport under test is the real PcmRingFill. The two golden traces
 * come from the old driver's extracted fillData/BeginPlayback/Capture fixture
 * prior to the extraction. Actual SDL wrapper/device integration is separate.
 */
#include "android_pcm_ring.h"
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); std::abort(); } } while (0)

namespace {
PcmRing ring{};
char data[16384];
int callbacks, pauses;
bool playing, capturing;
uint64_t digest, traceBytes;

void putByte(unsigned char byte)
{
    digest = (digest ^ byte) * UINT64_C(1099511628211);
    ++traceBytes;
}
void dump(int value)
{
    // Match the existing native little-endian trace format on every host.
    uint32_t word = static_cast<uint32_t>(value);
    for (int i = 0; i < 4; ++i) putByte(static_cast<unsigned char>(word >> (i * 8)));
}
void dumpBytes(unsigned char const *bytes, int count)
{
    for (int i = 0; i < count; ++i) putByte(bytes[i]);
}
void refill()
{
    dump(++callbacks); dump(ring.current); dump(ring.used);
    // Verify the callback still sees the previous cursor at a division boundary.
    int page = callbacks == 1 ? 0 : (ring.current + 1) % ring.count;
    for (int i = 0; i < ring.size; ++i)
        data[page * ring.size + i] = char((callbacks * 79 + i * 17) & 255);
}
void pauseStub(int pause)
{
    pauses = pauses * 3 + pause + 1;
}
bool beginStub(char *buffer, int size, int pages, void (*callback)())
{
    PcmRing const next{buffer,size,pages,0,0,callback};
    if (!next.valid()) return false;
    if (playing) pauseStub(1);
    ring = next;
    ring.refill();
    if (!capturing) pauseStub(0);
    playing = true;
    return true;
}
bool beginCaptureStub()
{
    if (!playing || capturing) return false;
    pauseStub(1);
    capturing = true;
    ring.used = ring.size;
    return true;
}
void endCaptureStub()
{
    if (!capturing) return;
    capturing = false;
    if (playing) pauseStub(0);
}

void runGolden(bool capture)
{
    ring = {};
    playing = capturing = false;
    callbacks = pauses = 0;
    digest = UINT64_C(14695981039346656037);
    traceBytes = 0;
    unsigned char dst[8194];
    std::memset(dst,0x6a,sizeof(dst));
    PcmRingFill(ring,dst,1);
    CHECK(dst[0] == 0x6a);
    for (int channels : {1,2})
    for (int frames : {1,7,256})
    for (int pages : {1,2,8})
    {
        int size = frames * channels * 2;
        std::memset(data,0,sizeof(data));
        callbacks = pauses = 0;
        CHECK(beginStub(data,size,pages,refill));
        CHECK(callbacks == 1 && ring.current == 0 && ring.used == 0);
        int total = 0;
        for (int bytes : {-1,0,1,size-1,0,1,size+3,2*size,4097,8192,7})
        {
            std::memset(dst,0x6a,sizeof(dst));
            PcmRingFill(ring,dst+1,bytes);
            if (bytes > 0) total += bytes;
            CHECK(callbacks == 1 + (total ? (total-1)/size : 0));
            CHECK(ring.current == (callbacks-1)%pages);
            CHECK(ring.used == (total ? 1+(total-1)%size : 0));
            CHECK(dst[0] == 0x6a && dst[bytes>0 ? bytes+1 : 1] == 0x6a);
            dump(ring.current); dump(ring.used); dump(callbacks);
            if (bytes > 0) dumpBytes(dst+1,bytes);
        }
        if (capture)
        {
            CHECK(beginCaptureStub());
            CHECK(!beginCaptureStub());
            int before = callbacks;
            PcmRingFill(ring,dst,0);
            CHECK(callbacks == before);
            PcmRingFill(ring,dst,size+1);
            CHECK(callbacks == before+2);
            dumpBytes(dst,size+1);
            endCaptureStub();
            endCaptureStub();
        }
        dump(pauses);
        ring.refill = nullptr;
        dst[0] = 42;
        PcmRingFill(ring,dst,1);
        CHECK(dst[0] == 42);
        ring.refill = refill;
        ring.buffer = nullptr;
        PcmRingFill(ring,dst,1);
        CHECK(dst[0] == 42);
    }
    CHECK(traceBytes == (capture ? UINT64_C(629874) : UINT64_C(624672)));
    CHECK(digest == (capture ? UINT64_C(0xc1859e7e35c62ae3) : UINT64_C(0x5093134af10306a3)));
    std::printf("PASS ring %s: %llu bytes, FNV1a=%016llx\n",
        capture ? "capture" : "playback",
        static_cast<unsigned long long>(traceBytes),static_cast<unsigned long long>(digest));
}

void checkBoundaries()
{
    // A generic ring may have a non-power-of-two count.
    ring = {data,4,3,0,0,refill};
    callbacks = pauses = 0;
    std::memset(data,0,sizeof(data));
    refill();
    unsigned char dst[32];
    std::memset(dst,0x44,sizeof(dst));
    PcmRingFill(ring,dst+1,4);
    CHECK(callbacks == 1 && ring.current == 0 && ring.used == 4);
    PcmRingFill(ring,dst+5,0);
    CHECK(callbacks == 1 && ring.current == 0 && ring.used == 4);
    PcmRingFill(ring,dst+5,9);
    CHECK(callbacks == 4 && ring.current == 0 && ring.used == 1);
    CHECK(dst[0] == 0x44 && dst[14] == 0x44);
    for (int i=0;i<13;++i)
        CHECK(dst[i+1] == static_cast<unsigned char>(((1+i/4)*79+(i%4)*17)&255));

    // Malformed states must not refill, touch the destination, or advance the cursor.
    for (auto invalid : {PcmRing{nullptr,4,2,0,0,refill},
        PcmRing{data,4,2,0,0,nullptr}, PcmRing{data,0,1,0,0,refill},
        PcmRing{data,-1,1,0,0,refill}, PcmRing{data,3,0,0,0,refill},
        PcmRing{data,4,-1,0,0,refill}, PcmRing{data,4,2,2,0,refill},
        PcmRing{data,4,2,-1,0,refill}, PcmRing{data,4,2,0,-1,refill},
        PcmRing{data,4,2,0,5,refill}, PcmRing{data,INT_MAX,2,0,0,refill}})
    {
        auto previous = invalid;
        int before = callbacks;
        std::memset(dst,0x5a,sizeof(dst));
        CHECK(!invalid.valid());
        PcmRingFill(invalid,dst,1);
        CHECK(callbacks == before && invalid.current == previous.current && invalid.used == previous.used);
        for (auto byte : dst) CHECK(byte == 0x5a);
    }
    auto previous = ring;
    int before = callbacks;
    PcmRingFill(ring,nullptr,4);
    CHECK(callbacks == before && ring.current == previous.current && ring.used == previous.used);
    CHECK(!beginStub(nullptr,4,1,refill));
    CHECK(!beginStub(data,4,1,nullptr));
    CHECK(!beginStub(data,INT_MAX,2,refill));
    CHECK(ring.buffer == previous.buffer && ring.current == previous.current && ring.used == previous.used);
    std::puts("PASS ring boundaries, wrap, invalid geometry");
}
} // namespace

int main()
{
    runGolden(false);
    runGolden(true);
    checkBoundaries();
}
