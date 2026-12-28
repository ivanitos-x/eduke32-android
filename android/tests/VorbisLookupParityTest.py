"""Check caller-owned Vorbis lookups and synthetic PCM against Debug 287."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile


root = Path(__file__).resolve().parents[2]
baseline = subprocess.check_output(
    ['git', 'show', '30269160f:source/audiolib/src/minivorbis.h'], cwd=root).decode('utf-8')
compiler = sys.argv[1] if len(sys.argv) > 1 else 'cl'
mdct_start = baseline.index('void mdct_init(mdct_lookup *lookup,int n){')
mdct_begin = baseline.index('  int i;', mdct_start)
mdct_end = baseline.index('\nvoid mdct_clear(', mdct_begin)
drft_begin = baseline.index('static void drfti1(')
drft_end = baseline.index('#ifdef EDUKE_SHARED_VORBIS_TRANSFORMS', drft_begin)
mdct = baseline[mdct_begin:mdct_end]
drft = baseline[drft_begin:drft_end]
assert sha256(mdct.encode()).hexdigest() == 'dcd45f62cf1c2e2f1b568c6e19561753cf50c82b16270dd3f15f84300b12b54d'
assert sha256(drft.encode()).hexdigest() == '6e27ddaa6e217a864a19c6fa70be28c02da32eb1f7c852259eb6f011eb9e790f'


fixture = r'''
#include <math.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "vorbis_transform_types.h"

#ifndef M_PI
#define M_PI (3.1415926536f)
#endif
#if defined(_WIN32) && !defined(__SYMBIAN32__)
#define rint(x) (floor((x)+0.5f))
#endif

extern "C" void AndroidVorbis_prepareMdct(mdct_lookup *,int,float *,int *);
extern "C" void AndroidVorbis_prepareDrft(int,float *,int *);
extern "C" void AndroidVorbis_mdct_forward(mdct_lookup *,float *,float *);
extern "C" void AndroidVorbis_mdct_backward(mdct_lookup *,float *,float *);
extern "C" void AndroidVorbis_drft_forward(drft_lookup *,float *);
extern "C" void AndroidVorbis_drft_backward(drft_lookup *,float *);

namespace reference {
void mdct(mdct_lookup *lookup,int n,float *T,int *bitrev){
@MDCT@
@DRFT@
}

namespace {
constexpr float floatGuard = -292.25f;
constexpr int intGuard = -99173;

void require(bool value, char const *message)
{
    if (value) return;
    std::fprintf(stderr, "Vorbis lookups: %s\n", message);
    std::abort();
}

void equal(std::vector<float> const &a, std::vector<float> const &b, char const *message)
{
    require(a.size()==b.size() && std::memcmp(a.data(),b.data(),a.size()*sizeof(float))==0, message);
}

void guards(std::vector<float> const &floats, std::vector<int> const &ints)
{
    require(floats.front()==floatGuard && floats.back()==floatGuard &&
            ints.front()==intGuard && ints.back()==intGuard, "plan buffer bounds");
}

std::vector<float> signal(int n, unsigned seed)
{
    std::vector<float> data(n+2, floatGuard);
    for (int i=1; i<=n; ++i)
    {
        seed = 1664525u*seed+1013904223u;
        data[i] = (int(seed>>16)-32768) * (1.f/32768.f);
    }
    data[1] = -0.f;
    data[1+n/2] = 1.f;
    return data;
}

struct Mdct {
    std::vector<float> trig;
    std::vector<int> bitrev;
    mdct_lookup lookup{};

    explicit Mdct(int n) : trig(n+n/4+2, floatGuard), bitrev(n/4+2, intGuard) {}
};

void mdctParity(int n, int other)
{
    Mdct expected(n), actual(n), second(other), secondRef(other);
    reference::mdct(&expected.lookup,n,expected.trig.data()+1,expected.bitrev.data()+1);
    AndroidVorbis_prepareMdct(&actual.lookup,n,actual.trig.data()+1,actual.bitrev.data()+1);
    AndroidVorbis_prepareMdct(&second.lookup,other,second.trig.data()+1,second.bitrev.data()+1);
    reference::mdct(&secondRef.lookup,other,secondRef.trig.data()+1,secondRef.bitrev.data()+1);
    equal(actual.trig,expected.trig,"MDCT trigonometry bits");
    equal(second.trig,secondRef.trig,"interleaved MDCT trigonometry bits");
    require(actual.bitrev==expected.bitrev && second.bitrev==secondRef.bitrev,"MDCT permutation");
    require(actual.lookup.n==n && actual.lookup.log2n==expected.lookup.log2n && actual.lookup.scale==4.f/n &&
            actual.lookup.trig==actual.trig.data()+1 && actual.lookup.bitrev==actual.bitrev.data()+1,
            "MDCT metadata and caller buffers");
    guards(actual.trig,actual.bitrev);
    guards(second.trig,second.bitrev);

    auto pcm = signal(n, 288+n), pcmRef = pcm;
    std::vector<float> bins(n+2,floatGuard), binsRef(n+2,floatGuard);
    AndroidVorbis_mdct_forward(&actual.lookup,pcm.data()+1,bins.data()+1);
    AndroidVorbis_mdct_forward(&expected.lookup,pcmRef.data()+1,binsRef.data()+1);
    equal(bins,binsRef,"MDCT synthetic PCM coefficient bits");
    require(bins.front()==floatGuard && bins[1+n/2]==floatGuard && bins.back()==floatGuard,"MDCT coefficient bounds");

    auto otherPcm = signal(other, 289+other), otherRef = otherPcm;
    std::vector<float> otherBins(other/2+2,floatGuard), otherBinsRef(other/2+2,floatGuard);
    AndroidVorbis_mdct_forward(&second.lookup,otherPcm.data()+1,otherBins.data()+1);
    AndroidVorbis_mdct_forward(&secondRef.lookup,otherRef.data()+1,otherBinsRef.data()+1);
    AndroidVorbis_mdct_backward(&actual.lookup,bins.data()+1,bins.data()+1);
    AndroidVorbis_mdct_backward(&expected.lookup,binsRef.data()+1,binsRef.data()+1);
    AndroidVorbis_mdct_backward(&second.lookup,otherBins.data()+1,otherPcm.data()+1);
    AndroidVorbis_mdct_backward(&secondRef.lookup,otherBinsRef.data()+1,otherRef.data()+1);
    equal(bins,binsRef,"MDCT in-place inverse PCM bits");
    equal(otherPcm,otherRef,"interleaved MDCT inverse PCM bits");
    require(bins.front()==floatGuard && bins.back()==floatGuard,"MDCT inverse bounds");
}

struct Drft {
    std::vector<float> trig;
    std::vector<int> factors;
    drft_lookup lookup;

    explicit Drft(int n) : trig(3*n+2), factors(34), lookup{n,trig.data()+1,factors.data()+1}
    {
        trig.front() = trig.back() = floatGuard;
        factors.front() = factors.back() = intGuard;
    }
};

void drftParity(int n, int other)
{
    Drft expected(n), actual(n), second(other), secondRef(other);
    reference::fdrffti(n,expected.lookup.trigcache,expected.lookup.splitcache);
    AndroidVorbis_prepareDrft(n,actual.lookup.trigcache,actual.lookup.splitcache);
    AndroidVorbis_prepareDrft(other,second.lookup.trigcache,second.lookup.splitcache);
    reference::fdrffti(other,secondRef.lookup.trigcache,secondRef.lookup.splitcache);
    equal(actual.trig,expected.trig,"DRFT trigonometry bits");
    equal(second.trig,secondRef.trig,"interleaved DRFT trigonometry bits");
    require(actual.factors==expected.factors && second.factors==secondRef.factors,"DRFT factorization");

    auto pcm = signal(n, 291+n), pcmRef = pcm;
    auto otherPcm = signal(other, 292+other), otherRef = otherPcm;
    AndroidVorbis_drft_forward(&actual.lookup,pcm.data()+1);
    AndroidVorbis_drft_forward(&second.lookup,otherPcm.data()+1);
    AndroidVorbis_drft_forward(&expected.lookup,pcmRef.data()+1);
    AndroidVorbis_drft_forward(&secondRef.lookup,otherRef.data()+1);
    equal(pcm,pcmRef,"DRFT synthetic PCM coefficient bits");
    equal(otherPcm,otherRef,"interleaved DRFT coefficient bits");
    AndroidVorbis_drft_backward(&actual.lookup,pcm.data()+1);
    AndroidVorbis_drft_backward(&second.lookup,otherPcm.data()+1);
    AndroidVorbis_drft_backward(&expected.lookup,pcmRef.data()+1);
    AndroidVorbis_drft_backward(&secondRef.lookup,otherRef.data()+1);
    equal(pcm,pcmRef,"DRFT inverse PCM bits");
    equal(otherPcm,otherRef,"interleaved DRFT inverse PCM bits");
    require(pcm.front()==floatGuard && pcm.back()==floatGuard,"DRFT PCM bounds");
    guards(actual.trig,actual.factors);
    guards(second.trig,second.factors);
}
}

int main()
{
    for (int n=64; n<=8192; n*=2)
        mdctParity(n, n==64 ? 8192 : n/2);
    for (int n : {1,2,3,4,5,7,16,32,45,63,64,125,256,1024,4096,8192})
        drftParity(n, n==1 ? 64 : 1);
    std::puts("PASS bitwise Vorbis lookup and synthetic PCM parity for 8 MDCT and 16 DRFT sizes, interleaved contexts");
}
'''

with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    source = work / 'vorbis-lookups.cpp'
    source.write_text(fixture.replace('@MDCT@', mdct).replace('@DRFT@', drft), encoding='utf-8')
    include = '/I' + str(root / 'source/audiolib/src')
    core = root / 'android/app/jni/core_vorbis_transforms.cpp'
    subprocess.run([compiler, '/nologo', '/O2', '/EHsc', '/std:c++17', include,
                    str(core), str(source), '/Fe:vorbis-lookups.exe'], cwd=work, check=True)
    subprocess.run([str(work / 'vorbis-lookups.exe')], cwd=work, check=True)
