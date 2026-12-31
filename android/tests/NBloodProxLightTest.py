"""Compare pinned original vs actual generated animation clock + production light branch.
Usage: python NBloodProxLightTest.py original-replace.cpp generated-replace.cpp cl.exe
Run from a configured MSVC developer shell (compiler /J matches Android chars).
No game files or assets are read; CRC fixtures are metadata of original frames.
"""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]
src=Path(sys.argv[1]).read_text()
generated=Path(sys.argv[2]).read_text()
lights=(root/"android/app/jni/nblood_lights.inc").read_text()
def method(source,sig):
    start=source.index(sig); brace=source.index("{",start)
    depth=1;end=brace+1
    while depth:
        depth+=(source[end]=="{")-(source[end]=="}");end+=1
    return source[start:end]
orig=method(src,"int qanimateoffs(int a1, int a2)").replace("int qanimateoffs(","int oldAnimate(",1)
explicit=method(generated,"int NBloodAnimationOffsetAtClock(")
wrap=method(generated,"int qanimateoffs(int a1, int a2)")
branch=method(lights,"if (pSprite->statnum == kStatThing && pSprite->type == kThingArmedProxBomb)")
fixture=r"""
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#define __attribute__(...)
#include "nblood_prox_light.h"
enum {kMaxTiles=4096,kMaxXSprites=1024,kStatThing=4,kThingArmedProxBomb=401,
 PICANM_ANIMTYPE_MASK=192,PICANM_ANIMTYPE_NONE=0,PICANM_ANIMTYPE_OSC=64,
 PICANM_ANIMTYPE_FWD=128,PICANM_ANIMTYPE_BACK=192,PICANM_ANIMSPEED_MASK=15,
 kTicsPerFrame=4,PR_LIGHT_PRIO_LOW_GAME=1};
struct Pic{int num,sf,extra;};
Pic picanm[kMaxTiles]{};
struct Size{int x,y;};Size tilesiz[kMaxTiles]{};
intptr_t waloff[kMaxTiles]{};
struct Sprite{int statnum,type,picnum,extra;};
struct Hit{int florhit;};Hit gSpriteHit[kMaxXSprites]{};
struct Light{void*lightptr;int lightcount;};Light gPolymerLight[16384]{};
int gFrameClock,totalclocklock,editstatus,lastRange,calls;
int sintable[2048]{};
int tileCrcReads;uint32_t tileCrc;
char syntheticPixels[406]{};
uint32_t Bcrc32(const void *data,int len,uint32_t crc){
    if(len==406){if(data!=syntheticPixels)std::abort();tileCrcReads++;return tileCrc;}
    uint32_t x=~crc;auto p=(unsigned char const*)data;
    while(len--){x^=*p++;for(int i=0;i<8;i++)x=(x>>1)^((x&1)?0xedb88320u:0);}
    return ~x;
}
int klabs(int x){return x<0?-x:x;}
void G_AddGameLight(int radius,int nSprite,int z,int range,int color,int prio){
    if(radius!=0||z!=128||color!=(144<<8)||prio!=PR_LIGHT_PRIO_LOW_GAME)std::abort();
    lastRange=range;calls++;gPolymerLight[nSprite].lightptr=(void*)1;
}
void DeleteLight(int nSprite){gPolymerLight[nSprite].lightptr=nullptr;}
"""
fixture+=orig+"\n"+explicit+"\n"+wrap+"\nvoid update(Sprite *pSprite,int nSprite){\n"+branch+"\n}\n"
fixture+=r"""
static void check(bool value){if(!value)std::abort();}
int main(){
    uint64_t parity=0,lights=0;const int base=3444;
    for(int type=0;type<4;type++)for(int speed=0;speed<16;speed++)
    for(int n: {0,1,4,7,63}){
        picanm[base]={n,(type<<6)|speed,3};
        for(int clock=-50;clock<150;clock++)for(int key: {0,16384,32768,32769,42999,49151}){
            editstatus=0;gFrameClock=clock;totalclocklock=12345;
            check(oldAnimate(base,key)==qanimateoffs(base,key));parity++;
            editstatus=1;totalclocklock=clock;gFrameClock=6789;
            check(oldAnimate(base,key)==qanimateoffs(base,key));parity++;
        }
    }
    editstatus=0;picanm[base]={4,132,3};
    const uint32_t crc[5]={0xc06f45fb,0x80a47683,0xd815fa88,0x1be4c18b,0xfa3d7714};
    const int range[5]={1024,888,738,738,888};
    for(int i=0;i<5;i++){tilesiz[base+i]={29,14};waloff[base+i]=(intptr_t)syntheticPixels;}
    Sprite s={kStatThing,kThingArmedProxBomb,base,1};gSpriteHit[1].florhit=1;
    for(int id=0;id<16384;id++)for(int clock=0;clock<80;clock++){
        gFrameClock=clock+4;
        int frame=oldAnimate(base,32768+id);
        check(frame>=0&&frame<5);
        tileCrc=crc[frame];gFrameClock=clock;
        int before=tileCrcReads;update(&s,id);
        check(lastRange==range[frame]&&tileCrcReads==before+1);lights++;
    }
    gFrameClock=0;sintable[0]=8000;int id=0;
    for(int i=0;i<5;i++)check(NBloodOriginalProxRange(base+i,crc[i])==range[i]&&NBloodOriginalProxRange(base+i,crc[i]+1)==-1);
    int frame=base+NBloodAnimationOffsetAtClock(base,32768,4);
    tileCrc=0;update(&s,id);check(lastRange==500); // modified resident art
    int before=tileCrcReads;waloff[frame]=0;update(&s,id);check(lastRange==500&&before==tileCrcReads);
    waloff[frame]=(intptr_t)syntheticPixels;gSpriteHit[1].florhit=0;
    update(&s,id);check(lastRange==500&&before==tileCrcReads); // airborne
    gSpriteHit[1].florhit=1;picanm[base].sf=131;
    update(&s,id);check(lastRange==500&&before==tileCrcReads); // altered metadata
    picanm[base].sf=132;s.picnum=3457;
    update(&s,id);check(lastRange==500&&before==tileCrcReads); // alternate base
    s.type=402;int oldcalls=calls;update(&s,id);check(calls==oldcalls); // other type not touched
    std::printf("PASS %llu animation parity checks, %llu exact per-sprite/frame lights, modified/cold/airborne fallback\n",(unsigned long long)parity,(unsigned long long)lights);
}
"""
fixture=fixture.replace("#include <cstdlib>","#include <cstdlib>\n#include <initializer_list>")
with tempfile.TemporaryDirectory() as td:
    tmp=Path(td); source=tmp/"test.cpp"; source.write_text(fixture)
    exe=tmp/"test.exe"
    subprocess.run([sys.argv[3] if len(sys.argv)>3 else "cl.exe","/nologo","/EHsc","/J","/std:c++17","/O2","/I"+str(root/"android/app/jni"),str(source),"/Fe:"+str(exe)],cwd=tmp,check=True)
    subprocess.run([str(exe)],cwd=tmp,check=True)
