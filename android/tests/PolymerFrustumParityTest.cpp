#include "android_polymer_frustum.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>

// Retained, independent exact CPU branch from 311 source/build/src/polymer.cpp
// and its generated NBlood copy. Do not simplify or change expression order.
static void legacy(float* modelview,float* projection,float* frustum)
{
    float matrix[16];
    int32_t i;
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row)
            matrix[col * 4 + row] = projection[row] * modelview[col * 4]
                + projection[4 + row] * modelview[col * 4 + 1]
                + projection[8 + row] * modelview[col * 4 + 2]
                + projection[12 + row] * modelview[col * 4 + 3];
    i = 0;
    do
    {
        uint32_t ii = i<<2, iii = (i<<2) + 3;
        frustum[i] = matrix[iii] + matrix[ii];
        frustum[i + 4] = matrix[iii] - matrix[ii];
        frustum[i + 8] = matrix[iii] - matrix[ii + 1];
        frustum[i + 12] = matrix[iii] + matrix[ii + 1];
        frustum[i + 16] = matrix[iii] - matrix[ii + 2];
    }
    while (++i < 4);
}

static uint32_t bits(float a) {uint32_t u;std::memcpy(&u,&a,4);return u;}
static float fromBits(uint32_t u) {float a;std::memcpy(&a,&u,4);return a;}
static int count=0, nanCount=0, exactCount=0;

static void compare(float (&m)[16],float (&p)[16], int alias)
{
    // Different independent buffers, exact write boundaries. Alias tests
    // overlap a complete matrix temporarily just as the legacy local does.
    float ref[64],candidate[64];
    for(int i=0;i<64;++i) ref[i]=candidate[i]=float(i+300);
    std::memcpy(ref+4,m,sizeof m);std::memcpy(ref+24,p,sizeof p);
    std::memcpy(candidate,ref,sizeof ref);
    int const dest= alias==1?4:alias==2?24:alias==3?8:44;
    legacy(ref+4,ref+24,ref+dest);
    EDukeExtractPolymerFrustum(candidate+4,candidate+24,candidate+dest);
    for(int i=0;i<64;++i)
    {
        if (bits(ref[i])==bits(candidate[i]))
        {
            if(i>=dest && i<dest+20) ++exactCount;
        }
        else if(i>=dest && i<dest+20 && std::isnan(ref[i]) && std::isnan(candidate[i]))
            ++nanCount; // NaN payload is implementation-defined, compare classification
        else
        {
            std::fprintf(stderr,"case %d alias%d value%d expected %08x actual %08x\n",
                         count,alias,i,bits(ref[i]),bits(candidate[i]));
            std::abort();
        }
    }
    ++count;
}

int main()
{
    std::mt19937 rng(0x3112);
    float m[16]{},p[16]{};
    for(int i=0;i<16;++i) m[i]=p[i]=i%5==0?1.f:0.f;
    for(int alias=0;alias<4;++alias) compare(m,p,alias);
    // Explicit translation/perspective, mirror scale, shear, signed zero.
    m[12]=-1234.f;m[13]=0.05f;m[14]=123.f;m[0]=-1.f;m[5]=.001f;
    p[0]=.93f;p[5]=1.6f;p[8]=.2f;p[9]=-.1f;p[10]=-1.0002f;
    p[11]=-1.f;p[14]=-.020002f;p[15]=-0.f;
    for(int alias=0;alias<4;++alias) compare(m,p,alias);
    for(int k=0;k<16000;++k)
    {
        for(int i=0;i<16;++i)
        {
            // Finite bounded random values across exponent range, cancellation and
            // subnormal inputs, including signed zero. No -ffast-math.
            if(k<8000)
            {
                m[i]=std::ldexp(float(int(rng()%1025)-512),int(rng()%81)-40);
                p[i]=std::ldexp(float(int(rng()%1025)-512),int(rng()%81)-40);
            }
            else
            {
                m[i]=fromBits(rng());p[i]=fromBits(rng());
            }
        }
        for(int alias=0;alias<4;++alias) compare(m,p,alias);
    }
    std::printf("PASS %d complete buffer comparisons, %d exact output words, %d NaN-payload matches by classification\n",count,exactCount,nanCount);
}
