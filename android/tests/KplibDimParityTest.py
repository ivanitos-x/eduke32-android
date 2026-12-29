"""Guard-page test for the common, metadata-only KPLIB dimension probe."""
from pathlib import Path
import subprocess
import tempfile
import hashlib
root=Path(__file__).resolve().parents[2]
old=subprocess.check_output(['git','show','5b55da437:source/build/src/kplib.cpp'],cwd=root).decode()
start=old.index('void kpgetdim('); end=old.index('int32_t kprender(',start)
oracle=old[start:end]
assert hashlib.sha256(oracle.encode()).hexdigest()=='4948e4bc7186d8e8d72ff7e9ae61f1645350d76d87474a79a82637c8bba1b8f4'
new=(root/'android/app/jni/core_kplib_simple.cpp').read_text()
body=new[new.index('extern "C" void AndroidKpGetDim('):]
pre=r"""
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <random>
#include <cassert>
#include <intrin.h>
#define KPCEL
#define KPDDS
template<class T> T unbuf(const void*p){ T v; memcpy(&v,p,sizeof(v));return v;}
#define B_UNBUF16(x) unbuf<uint16_t>(x)
#define B_UNBUF32(x) unbuf<uint32_t>(x)
#define B_LITTLE16(x) (x)
#define B_LITTLE32(x) (x)
#define B_BIG16(x) _byteswap_ushort(x)
#define B_BIG32(x) _byteswap_ulong(x)
static bool istarga(const uint8_t *buf,int32_t leng) {return leng>=19 && !(buf[1]&0xfe) && buf[2]<12 && ((1<<buf[2])&0xe0e) && !(buf[16]&7) && buf[16]!=0 && buf[16]<=32 && !(buf[17]&0xc0);}
"""
harness=r"""
using Bytes=std::vector<uint8_t>;
static void le(Bytes&b,int o,uint32_t n,int sz=4){for(int i=0;i<sz;i++)b[o+i]=n>>(8*i);}
static void be(Bytes&b,int o,uint32_t n,int sz=4){for(int i=0;i<sz;i++)b[o+i]=n>>(8*(sz-i-1));}
int main(){
 std::vector<Bytes> fixtures;
 Bytes png(64);memcpy(png.data(),"\x89PNG\r\n\x1a\n",8); be(png,8,13); memcpy(png.data()+12,"IHDR",4);be(png,16,321);be(png,20,123);fixtures.push_back(png);
 Bytes odd(64);memcpy(odd.data(),png.data(),8);be(odd,8,1);memcpy(odd.data()+12,"tEXt",4);be(odd,21,13);memcpy(odd.data()+25,"IHDR",4);be(odd,29,321);be(odd,33,123);fixtures.push_back(odd);
 Bytes jpg(64);jpg[0]=0xff;jpg[1]=0xd8;jpg[2]=0xff;jpg[3]=0xe0;be(jpg,4,4,2);jpg[8]=0xff;jpg[9]=0xc2;be(jpg,10,17,2);jpg[12]=8;be(jpg,13,123,2);be(jpg,15,321,2);fixtures.push_back(jpg);
 Bytes gif(64);memcpy(gif.data(),"GIF",3);le(gif,6,321,2);le(gif,8,123,2);fixtures.push_back(gif);
 Bytes bmp(64);memcpy(bmp.data(),"BM",2);le(bmp,14,40);le(bmp,18,321);le(bmp,22,123);le(bmp,26,1,2);fixtures.push_back(bmp);
 Bytes os2(64);memcpy(os2.data(),"BM",2);le(os2,14,12);le(os2,18,321,2);le(os2,20,123,2);le(os2,22,1,2);fixtures.push_back(os2);
 Bytes pcx(64);le(pcx,0,0x0801050a);le(pcx,8,320,2);le(pcx,10,122,2);fixtures.push_back(pcx);
 Bytes cel(64);cel[0]=0x19;cel[1]=0x91;cel[10]=8;le(cel,2,321,2);le(cel,4,123,2);fixtures.push_back(cel);
 Bytes dds(64);memcpy(dds.data(),"DDS ",4);le(dds,4,124);le(dds,16,321);le(dds,12,123);fixtures.push_back(dds);
 Bytes tga(64);tga[2]=2;tga[16]=24;le(tga,12,321,2);le(tga,14,123,2);fixtures.push_back(tga);
 SYSTEM_INFO si;GetSystemInfo(&si);size_t page=si.dwPageSize;
 auto *mem=(uint8_t*)VirtualAlloc(nullptr,page*2,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);assert(mem);DWORD oldprotect;assert(VirtualProtect(mem+page,page,PAGE_NOACCESS,&oldprotect));
 int x,y,a,b, cases=0;
 auto run=[&](Bytes const&v,size_t n){auto *at=mem+page-n; if(n)memcpy(at,v.data(),n);AndroidKpGetDim((char*)at,int(n),&x,&y,1,1);cases++;};
 for(auto const &v:fixtures){kpgetdim((char*)v.data(),int(v.size()),&a,&b);run(v,v.size());assert(a==321&&b==123&&x==a&&y==b);for(size_t n=0;n<=v.size();++n)run(v,n);}
 for(size_t n=16;n<28;n++){run(bmp,n);assert(x==0&&y==0);}
 for(size_t n=16;n<24;n++){run(os2,n);assert(x==0&&y==0);}
 for(size_t n=16;n<20;n++){run(dds,n);assert(x==0&&y==0);}
 for(uint32_t len:{0x7fffffffU,0x80000000U,0xffffffffU}){Bytes v=odd;be(v,8,len);run(v,v.size());assert(x==0&&y==0);}
 // Negative height and alternate optional format flags retain previous result.
 Bytes top=bmp;le(top,22,0xffffffffU);kpgetdim((char*)top.data(),64,&a,&b);run(top,64);assert(x==a&&y==b&&y==-1);
 AndroidKpGetDim((char*)cel.data(),64,&x,&y,0,0);assert(x==0&&y==0);
 AndroidKpGetDim((char*)dds.data(),64,&x,&y,0,0);assert(x==0&&y==0);
 std::mt19937 rand(91283);for(int i=0;i<2048;i++){Bytes v(64);for(auto &e:v)e=uint8_t(rand());run(v,rand()%65);}
 VirtualFree(mem,0,MEM_RELEASE);printf("PASS valid metadata oracle, %d guard-page calls, complete/truncated headers, malformed PNG lengths and optional format flags\n",cases);
}
"""
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp); cpp=p/'dim.cpp'; cpp.write_text(pre+oracle+body+harness)
 subprocess.run(['cl','/nologo','/std:c++17','/EHsc','/Od',str(cpp),'/Fe:'+str(p/'dim.exe')],cwd=p,check=True)
 subprocess.run([str(p/'dim.exe')],cwd=p,check=True)
