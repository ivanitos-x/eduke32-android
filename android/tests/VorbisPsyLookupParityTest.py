"""Bitwise cold lookup parity against the pre-extraction implementation."""
from pathlib import Path
import subprocess, sys, tempfile
root = Path(__file__).resolve().parents[2]
audio = root / "source/audiolib/src"
old = subprocess.check_output(["git", "show", "c40f4c5eb:source/audiolib/src/minivorbis.h"], cwd=root).decode()
i = old.index("  for(i=0,j=0;i<MAX_ATH-1;i++){",old.index("void _vp_psy_init(vorbis_look_psy *p,vorbis_info_psy *vi,"))
j=old.index("  p->tonecurves=setup_tone_curves",i)
loops=old[i:j]
current=(audio/"minivorbis.h").read_text()
start=current.index("(inthalfoc==P_BANDS-1) ?")
end=current.index(";",start)
guard=current[start:end]
guard=guard.replace("p->vi->noiseoff[j]","row")
source=r"""
#include <cmath>
#include <vector>
#include <cstring>
#include <cassert>
#include <cstdio>
#include "vorbis_psy_api.h"
#define MAX_ATH 88
#if defined(_WIN32) && !defined(__SYMBIAN32__)
#define rint(x) (floor((x)+0.5f))
#endif
#define toBARK(n) (13.1f*atan(.00074f*(n))+2.24f*atan((n)*(n)*1.85e-8f)+1e-4f*(n))
#define toOC(n) (log(n)*1.442695f-5.965784f)
#define fromOC(o) (exp(((o)+5.965784f)*.693147f))
struct P { float *ath; long *bark, *octave, shiftoc; };
struct V { int noisewindowlomin,noisewindowhimin; float noisewindowlo,noisewindowhi; };
static void reference(P* p,V* vi,const float* ATH,int n,long rate) { long i,j,lo=-99,hi=1;
""" + loops + r"""
}
#include <limits>
static float interpolate(const float *row, int inthalfoc, float del) {
 constexpr int P_BANDS=17;
 return GUARD_EXPRESSION;
}
int main(){
 float row[17];
 for(int q=0;q<32;q++){
  for(int i=0;i<17;i++) row[i]=(q*17+i*13-120)*.125f;
  for(int i=0;i<16;i++) for(int k=0;k<64;k++){
   float del=k/64.f;
   float old=row[i]*(1.-del)+row[i+1]*del;
   float actual=interpolate(row,i,del);
   assert(memcmp(&old,&actual,sizeof(float))==0);
  }
  assert(interpolate(row,16,0)==row[16]);
 }
 row[16]=std::numeric_limits<float>::infinity();
 assert(isinf(interpolate(row,16,0)));
 row[16]=std::numeric_limits<float>::quiet_NaN();
 assert(isnan(interpolate(row,16,0)));
 row[16]=-0.f;
 assert(signbit(interpolate(row,16,0)));
 int cases=0;
 for(long rate: {8000L,11025L,12000L,16000L,22050L,24000L,26000L,32000L,38000L,44100L,46000L,48000L,88200L,96000L,192000L})
 for(int n: {32,64,128,256,512,1024,2048,4096})
 for(long shift: {2L,3L,4L,5L,6L,7L})
 for(int q=0;q<9;q++){
   float A[88];for(int i=0;i<88;i++) A[i]=float((i*39+q*77)%101-50)*.125f;
   std::vector<float> a(n+2,-9999),b=a;
   std::vector<long> c(n+2,1234567),d=c,e=c,f=c;
   P p{a.data()+1,c.data()+1,e.data()+1,shift};
   V v{q+1,q+3,.5f+q*.125f,1.f+q*.25f};
   if(q==8) v={3,3,.5f,.8f};
   reference(&p,&v,A,n,rate);
   AndroidVorbis_FillPsyLookup(b.data()+1,d.data()+1,f.data()+1,A,n,rate,shift,v.noisewindowlomin,v.noisewindowhimin,v.noisewindowlo,v.noisewindowhi);
   assert(memcmp(a.data(),b.data(),a.size()*sizeof(float))==0);
   assert(c==d && e==f);
   if(rate==48000 && n==1024 && q==8) assert((d[765]&65535L)==961);
   assert(a.front()==-9999 && a.back()==-9999 && c.front()==1234567 && c.back()==1234567 && e.front()==1234567 && e.back()==1234567);
   cases++;
 }
 printf("PASS %d bitwise lookup cases with canaries and 32768 guarded interpolation cases\n",cases);
}
"""
with tempfile.TemporaryDirectory() as d:
    d=Path(d); f=d/"parity.cpp"; f.write_text(source.replace("GUARD_EXPRESSION",guard))
    exe=d/"parity.exe"
    subprocess.run([sys.argv[1] if len(sys.argv)>1 else "cl","/nologo","/O2","/EHsc","/std:c++17","/I"+str(audio),str(f),str(root/"android/app/jni/core_vorbis_psy.cpp"),"/Fe:"+str(exe)],cwd=d,check=True)
    subprocess.run([str(exe)],check=True)
