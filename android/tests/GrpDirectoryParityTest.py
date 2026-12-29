"""Synthetic pinned GRP directory parity, malformed metadata and real client lifetime tests."""
from pathlib import Path
import subprocess, tempfile, sys
root=Path(__file__).resolve().parents[2]
compiler=sys.argv[1] if len(sys.argv)>1 else 'cl'
old=subprocess.check_output(['git','show','d05f83ab66733764bae2639049ed53c57674ac0d:source/build/src/vfs.cpp'],cwd=root).decode()
a=old.index('        gnumfiles[numgroupfiles] = B_LITTLE32(*((int32_t *)&buf[12]));'); b=old.index('    }\n    klseek_grp(numgroupfiles, 0, BSEEK_SET);',a)
legacy=old[a:b]
fixture=r"""
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>
#include <algorithm>
#define check(x) do { if(!(x)) { std::fprintf(stderr,"FAIL line %d\n",__LINE__);std::abort(); } } while(0)
static int32_t numgroupfiles=1,gnumfiles[2]={},groupfilpos[2]={};
static uint8_t groupfilgrp[2]={};static intptr_t groupfil[2]={};
static char *gfilelist[2]={},*groupname[2]={};static int32_t *gfileoffs[2]={};
constexpr uint8_t GRP_FILESYSTEM=255;
static int64_t logicalLength,physicalLength;
static std::vector<uint8_t> dir;
static int reads,readLimit,closed,allocations,physicalCalls,logicalCalls;
static void *Xmalloc(size_t n){check(n<1'000'000);++allocations;return malloc(n?n:1);}
static void Xfree(void*p){if(p){--allocations;free(p);}}
static char *Xstrdup(const char *s){size_t n=strlen(s)+1;auto p=(char*)Xmalloc(n);memcpy(p,s,n);return p;}
static int32_t kread_grp(int32_t h,void *out,int32_t bytes){check(h==1);++reads;int n=(std::min)({bytes,readLimit,int(dir.size())});if(n<0)return n;memcpy(out,dir.data(),n);return n;}
static void kclose_grp(int32_t h){check(h==1);++closed;}
static int64_t buildvfs_length(intptr_t){++physicalCalls;return physicalLength;}
int32_t kfilelength_internal(int32_t h,const uint8_t*,intptr_t*,int32_t*){check(h==1);++logicalCalls;return int32_t(logicalLength);}
#include "android_grp_directory_client.inc"
#include "android_grp_directory.h"
using bssize_t=int64_t;
#define B_LITTLE32(x) (x)
static int refLoad(const char *filename,char *buf){
#include "legacy.inc"
}
static void put32(uint8_t*p,uint32_t n){for(int i=0;i<4;i++)p[i]=uint8_t(n>>(i*8));}
static std::vector<uint8_t> header(uint32_t count){std::vector<uint8_t> h(16);memcpy(h.data(),"KenSilverman",12);put32(h.data()+12,count);return h;}
static void reset(bool nested){check(allocations==0);numgroupfiles=1;gnumfiles[1]=-99;gfilelist[1]=nullptr;gfileoffs[1]=nullptr;groupname[1]=nullptr;groupfilgrp[1]=nested?0:GRP_FILESYSTEM;reads=closed=physicalCalls=logicalCalls=0;readLimit=INT32_MAX;}
static void release(){Xfree(gfilelist[1]);Xfree(gfileoffs[1]);Xfree(groupname[1]);gfilelist[1]=nullptr;gfileoffs[1]=nullptr;groupname[1]=nullptr;check(allocations==0);}
static void noPublication(bool nested,int expectedReads){check(numgroupfiles==1&&gnumfiles[1]==-99&&!gfilelist[1]&&!gfileoffs[1]&&!groupname[1]&&allocations==0&&closed==1&&reads==expectedReads);check(physicalCalls==!nested&&logicalCalls==nested);}
static void bad(std::vector<uint8_t> h,int n,int64_t length,std::vector<uint8_t> data,int limit,int expectedReads,bool nested){reset(nested);logicalLength=length;physicalLength=nested?INT32_MAX:length;readLimit=limit;dir=data;check(loadGrpDirectory("synthetic.grp",h.data(),n)==-1);noPublication(nested,expectedReads);}
int main(){std::mt19937 rng(0x475250);unsigned good=0,invalid=0;
    for(unsigned trial=0;trial<1024;trial++){
        int count=trial%64;auto h=header(count);dir.resize(count*16);int64_t length=16+dir.size();
        for(int i=0;i<count;i++){for(int j=0;j<12;j++)dir[i*16+j]=uint8_t(rng());uint32_t size=rng()%4096;put32(dir.data()+i*16+12,size);length+=size;}
        length+=rng()%257; // physical/logical archive trailing bytes accepted
        reset(false);logicalLength=physicalLength=length;check(refLoad("synthetic.grp",(char*)h.data())==1);check(numgroupfiles==2&&gnumfiles[1]==count);
        std::vector<char> oldNames(gfilelist[1],gfilelist[1]+count*16);std::vector<int32_t> oldOffsets(gfileoffs[1],gfileoffs[1]+count+1);release();
        for(bool nested:{false,true}){reset(nested);logicalLength=length;physicalLength=nested?INT32_MAX:length;check(loadGrpDirectory("synthetic.grp",h.data(),16)==1);
            check(numgroupfiles==2&&gnumfiles[1]==count&&closed==0&&reads==(count!=0));check(physicalCalls==!nested&&logicalCalls==nested);check(!strcmp(groupname[1],"synthetic.grp"));check(!memcmp(gfilelist[1],oldNames.data(),oldNames.size())&&!memcmp(gfileoffs[1],oldOffsets.data(),oldOffsets.size()*sizeof(int32_t)));release();++good;}
    }
    for(bool nested:{false,true}){
        for(int n=0;n<16;n++){bad(header(0),n,16,{},INT32_MAX,0,nested);++invalid;}
        for(uint32_t count:{1u,0x08000000u,0x80000000u,0xffffffffu}){bad(header(count),16,16,{},INT32_MAX,0,nested);++invalid;}
        for(int64_t len:{int64_t(-1),int64_t(0),int64_t(15)}){bad(header(0),16,len,{},INT32_MAX,0,nested);++invalid;}
        for(int limit=-1;limit<16;limit++){bad(header(1),16,32,std::vector<uint8_t>(16),limit,1,nested);++invalid;}
        for(uint32_t size:{1u,0x7fffffffu,0x80000000u,0xffffffffu}){std::vector<uint8_t> d(16);put32(d.data()+12,size);bad(header(1),16,32,d,INT32_MAX,1,nested);++invalid;}
        std::vector<uint8_t>d(32);put32(d.data()+12,100);put32(d.data()+28,101);bad(header(2),16,248,d,INT32_MAX,1,nested);++invalid;
        // Even if the containing file is huge, a nested archive is bounded by its own logical size.
        if(nested){bad(header(2),16,16,d,INT32_MAX,0,true);++invalid;}
    }
    // A huge physical file must not be narrowed to a small positive count bound.
    bad(header(0),16,INT64_C(0x100000010),{},INT32_MAX,0,false);++invalid;
    auto h=header(1);std::vector<uint8_t>d(16,0);put32(d.data()+12,0xffffffffu);auto original=d;std::vector<int32_t>off(2,0x12345678),oldOff=off;
    check(AndroidGrpDirectoryOffsets(d.data(),16,1,32,off.data())<0&&d==original&&off==oldOff);
    check(AndroidGrpDirectoryOffsets(d.data(),15,1,32,off.data())<0&&d==original&&off==oldOff);
    check(AndroidGrpDirectoryOffsets(d.data(),16,-1,32,off.data())<0&&d==original&&off==oldOff);
    h[0]='X';check(AndroidGrpDirectoryCount(h.data(),16,32)<0);
    check(AndroidGrpDirectoryCount(nullptr,16,32)<0);
    std::printf("PASS %u valid pinned directory cases (ordinary/nested), %u malformed/short-read lifetime cases; no publication or leaked staging buffers\n",good,invalid);
}
"""
with tempfile.TemporaryDirectory(prefix='grp-directory-') as tmp:
    t=Path(tmp); (t/'legacy.inc').write_text(legacy);(t/'fixture.cpp').write_text(fixture)
    for shared in (False,True):
        d=t/('shared' if shared else 'fallback');d.mkdir();exe=d/'grp.exe'
        args=[compiler,'/nologo','/std:c++20','/EHsc','/J','/O2','/I'+str(t),'/I'+str(root/'source/build/include')]
        if shared:args+=['/DEDUKE_SHARED_GRP_DIRECTORY=1']
        subprocess.run(args+[str(t/'fixture.cpp'),str(root/'android/app/jni/core_grp_directory.cpp'),'/Fe:'+str(exe)],cwd=d,check=True)
        subprocess.run([str(exe)],cwd=d,check=True)
