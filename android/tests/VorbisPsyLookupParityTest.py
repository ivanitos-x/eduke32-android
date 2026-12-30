"""Bitwise cold lookup parity against the pre-extraction implementation."""
from pathlib import Path
import subprocess, sys, tempfile
root = Path(__file__).resolve().parents[2]
audio = root / "source/audiolib/src"
old = subprocess.check_output(["git", "show", "23357efa6:source/audiolib/src/minivorbis.h"], cwd=root).decode()
i = old.index("  for(i=0,j=0;i<MAX_ATH-1;i++){",old.index("void _vp_psy_init(vorbis_look_psy *p,vorbis_info_psy *vi,"))
j=old.index("  p->tonecurves=setup_tone_curves",i)
loops=old[i:j]
source=r"""
#include <math.h>
#include <vector>
#include <cstring>
#include <cassert>
#include <cstdio>
#include "vorbis_psy_api.h"
#define MAX_ATH 88
#define toBARK(n) (13.1f*atan(.00074f*(n))+2.24f*atan((n)*(n)*1.85e-8f)+1e-4f*(n))
#define toOC(n) (log(n)*1.442695f-5.965784f)
#define fromOC(o) (exp(((o)+5.965784f)*.693147f))
struct P { float *ath; long *bark, *octave, shiftoc; };
struct V { int noisewindowlomin,noisewindowhimin; float noisewindowlo,noisewindowhi; };
static void reference(P* p,V* vi,const float* ATH,int n,long rate) { long i,j,lo=-99,hi=1;
""" + loops + r"""
}
int main(){
 int cases=0;
 for(long rate: {8000L,11025L,12000L,16000L,22050L,24000L,26000L,32000L,38000L,44100L,46000L,48000L,88200L,96000L,192000L})
 for(int n: {32,64,128,256,512,1024,2048,4096})
 for(long shift: {2L,3L,4L,5L,6L,7L})
 for(int q=0;q<8;q++){
   float A[88];for(int i=0;i<88;i++) A[i]=float((i*39+q*77)%101-50)*.125f;
   std::vector<float> a(n+2,-9999),b=a;
   std::vector<long> c(n+2,1234567),d=c,e=c,f=c;
   P p{a.data()+1,c.data()+1,e.data()+1,shift};
   V v{q+1,q+3,.5f+q*.125f,1.f+q*.25f};
   reference(&p,&v,A,n,rate);
   AndroidVorbis_FillPsyLookup(b.data()+1,d.data()+1,f.data()+1,A,n,rate,shift,v.noisewindowlomin,v.noisewindowhimin,v.noisewindowlo,v.noisewindowhi);
   assert(memcmp(a.data(),b.data(),a.size()*sizeof(float))==0);
   assert(c==d && e==f);
   assert(a.front()==-9999 && a.back()==-9999 && c.front()==1234567 && c.back()==1234567 && e.front()==1234567 && e.back()==1234567);
   cases++;
 }
 printf("PASS %d bitwise lookup cases with canaries\\n",cases);
}
"""
with tempfile.TemporaryDirectory() as d:
    d=Path(d); f=d/"parity.cpp"; f.write_text(source)
    exe=d/"parity.exe"
    subprocess.run([sys.argv[1] if len(sys.argv)>1 else "cl","/nologo","/O2","/EHsc","/std:c++17","/I"+str(audio),str(f),str(root/"android/app/jni/core_vorbis_psy.cpp"),"/Fe:"+str(exe)],cwd=d,check=True)
    subprocess.run([str(exe)],check=True)
