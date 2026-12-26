#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
struct vec3f_t { float x,y,z; };
#define buildgl_unprojectMatrixToViewport ReferenceUnproject
#include "unproject-oracle.inc"
#undef buildgl_unprojectMatrixToViewport
#include "unproject-wrapper.inc"

using Mat=std::array<float,16>;
using View=std::array<int,4>;
Mat identity() { return {1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}; }
int tests=0, successes=0, failures=0;
void compare(vec3f_t win,const Mat& model,const Mat& proj,const View& vp,int expected=-1)
{
    float a[5]={19.25f,-123.5f,987.125f,-0.0f,33.5f},b[5];
    std::memcpy(b,a,sizeof(a));
    float const sentinel[5]={19.25f,-123.5f,987.125f,-0.0f,33.5f};
    Mat const m=model,p=proj; View const v=vp;
    const int r=ReferenceUnproject(win,model.data(),proj.data(),vp.data(),a+1,a+2,a+3);
    const int s=buildgl_unprojectMatrixToViewport(win,model.data(),proj.data(),vp.data(),b+1,b+2,b+3);
    assert(r==s);
    if(expected>=0)assert(r==expected);
    assert(!std::memcmp(a,b,sizeof(a)));
    assert(!std::memcmp(a,sentinel,sizeof(float)) && !std::memcmp(a+4,sentinel+4,sizeof(float)));
    if(!r){assert(!std::memcmp(a,sentinel,sizeof(a)));++failures;}else ++successes;
    // Preserve the old write order even if caller aliases two output pointers.
    float c[]={67.f,90.f},d[]={67.f,90.f};
    assert(ReferenceUnproject(win,model.data(),proj.data(),vp.data(),c,c+1,c)==
           buildgl_unprojectMatrixToViewport(win,model.data(),proj.data(),vp.data(),d,d+1,d));
    assert(!std::memcmp(c,d,sizeof(c)));
    assert(!std::memcmp(m.data(),model.data(),sizeof(Mat)));
    assert(!std::memcmp(p.data(),proj.data(),sizeof(Mat)));
    assert(v==vp);
    ++tests;
}

int main()
{
    Mat const ident=identity(),perspective={1.2f,0,0,0,0,1.6f,0,0,0,0,-1.002f,-1,0,0,-0.2002f,0};
    Mat const orthographic={.25f,0,0,0,0,.5f,0,0,0,0,-.02f,0,-.3f,.125f,-1.002f,1};
    Mat translate=ident;translate[12]=2.25f;translate[13]=-4.5f;translate[14]=7.75f;
    Mat near=ident;near[5]=1e-8f;
    Mat zeroW=ident;zeroW[10]=0;zeroW[15]=0;zeroW[11]=1;zeroW[14]=1;
    Mat singular={};
    View usual={0,0,800,600},asym={-57,17,1921,721},tiny={9,-5,1,3};
    compare({400,300,.5f},ident,ident,usual,1);
    float x=19,y=20,z=21;
    assert(buildgl_unprojectMatrixToViewport({400,300,.5f},ident.data(),ident.data(),usual.data(),&x,&y,&z));
    assert(x==0&&y==0&&z==0);
    compare({400,300,.5f},ident,zeroW,usual,0);
    compare({400,300,.5f},singular,ident,usual,0);
    compare({400,300,.5f},near,ident,usual,1);
    for(const auto& m:{ident,translate,near})
    for(const auto& p:{ident,perspective,orthographic,zeroW,singular})
    for(const auto& vp:{usual,asym,tiny})
    for(float f:{-1.f,0.f,.25f,.5f,.75f,1.f,2.f})
    for(float depth:{0.f,.001f,.5f,.999f,1.f})
        compare({vp[0]+vp[2]*f,vp[1]+vp[3]*(1.f-f),depth},m,p,vp);
    uint32_t rng=0x7936c12bu;
    auto next=[&](){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;};
    auto f=[&](){return float(int(next()%4096)-2048)/256.f;};
    for(int i=0;i<5000;++i){
        Mat m,p;
        for(auto& val:m)val=f();
        for(auto& val:p)val=f();
        if(i%7==0)m[0]*=1e-10f;
        if(i%11==0)m.fill(0.f);
        View vp={int(next()%300)-150,int(next()%200)-100,1+int(next()%2048),1+int(next()%1024)};
        compare({f()*241,f()*153, f()*.125f},m,p,vp);
    }
    assert(successes>0&&failures>0);
    std::printf("PASS %d cases (%d success, %d failure), bit-exact outputs, aliased writes, untouched failure sentinels\n",tests,successes,failures);
}
