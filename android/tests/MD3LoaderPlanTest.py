"""Actual MD3 loader parity, VFS traces, and bounded malformed-input cleanup."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import tempfile

root=Path(__file__).resolve().parents[2]
baseline=subprocess.check_output(["git","show","ac826a8d3:source/build/src/mdsprite.cpp"],cwd=root).decode()
start=baseline.index("static md3model_t *md3load(buildvfs_kfd fil)")
old=baseline[start:baseline.index("\n}\n",start)+3]
assert sha256(old.encode()).hexdigest()=="ec0b8a0a9b24b72dfacc64b715ec15f335e9be72014928c48b2958519915576f"
fixture=r"""
#include "android_md3_geometry.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <vector>
namespace loguru { void log_and_abort(int,char const*,char const*,unsigned,char const*,...){std::abort();} }
static void require(bool x){if(!x){std::fputs("MD3 loader plan assertion failed\n",stderr);std::abort();}}
struct Cursor { const std::vector<unsigned char>* bytes; int64_t size, pos=0; bool known=true,zip=false; int seekFail=-1,readFail=-1,seeks=0,reads=0; };
static std::vector<int64_t> trace;
static std::map<void*,size_t> live;
static int maxmodelverts,maxmodeltris,allocations,frees;
static void *alloc(size_t n){require(n<=65536);void*p=std::malloc(n?n:1);require(p&&live.emplace(p,n).second);trace.insert(trace.end(),{3,int64_t(n)});++allocations;return p;}
static void *zero(size_t n,size_t s){require(!s||n<=65536/s);auto*p=alloc(n*s);std::memset(p,0,n*s);return p;}
static void release(void*p){if(!p)return;auto i=live.find(p);require(i!=live.end());trace.insert(trace.end(),{4,int64_t(i->second)});live.erase(i);++frees;std::free(p);}
#undef Xmalloc
#undef Xcalloc
#undef Xfree
#define Xmalloc alloc
#define Xcalloc zero
#define Xfree release
static int32_t klseek(Cursor*c,int32_t p,int w){require(w==SEEK_SET);trace.insert(trace.end(),{1,p});if(c->seekFail==c->seeks++)return -1;if(c->zip){c->pos=(std::max)(int64_t(0),(std::min)(int64_t(p),c->size));return int32_t(c->pos);}if(p<0)return -1;c->pos=p;return p;}
static int32_t kread(Cursor*c,void*out,int32_t n){require(n>=0);trace.insert(trace.end(),{2,c->pos,n});if(c->readFail==c->reads++)return -1;size_t avail=c->pos<0||c->pos>c->size?0:size_t(c->size-c->pos);size_t read=(std::min)(avail,size_t(n));if(read)std::memcpy(out,c->bytes->data()+c->pos,read);c->pos+=read;return int32_t(read);}
#undef kread_and_test
#define kread_and_test(handle,buffer,n) (kread(handle,buffer,n)!=int32_t(n))
static int64_t kfilelength(Cursor*c){return c->known?c->size:-1;}
static void md3free(md3model_t*m){if(!m)return;if(m->head.surfs)for(int i=m->head.numsurfs-1;i>=0;--i){release(m->head.surfs[i].tris);release(m->head.surfs[i].geometry);}release(m->head.surfs);release(m->head.frames);release(m->head.tags);release(m->indexes);release(m->vindexes);release(m->maxdepths);release(m);}
#define buildvfs_kfd Cursor *
@LEGACY@
#include "android_md3_loader_client.inc"
#undef buildvfs_kfd
#undef Xmalloc
#undef Xcalloc
#undef Xfree
struct Fixture {
    std::vector<unsigned char> bytes;
    md3head_t h{};
    std::vector<md3surf_t> surfaces;
    std::vector<int32_t> surfOffsets;
    static constexpr int32_t slot=1024;
    Fixture(int frames,int surfacesCount,int tags,int variant){
        h.id=IDP3_MAGIC;h.vers=15;h.numframes=frames;h.numsurfs=surfacesCount;h.numtags=tags;
        h.ofsframes=SIZEOF_MD3HEAD_T+variant%8;h.ofstags=h.ofsframes+frames*sizeof(md3frame_t)+5;
        h.ofssurfs=h.ofstags+tags*sizeof(md3tag_t)+17;
        if(!tags&&variant%3==0)h.ofstags=-17;
        if(h.ofssurfs<0)h.ofssurfs=h.ofsframes+frames*sizeof(md3frame_t)+17;
        bytes.assign(h.ofssurfs+slot*surfacesCount,0);
        std::mt19937 rng(0x1138+variant*761);
        for(int i=0;i<frames;++i){md3frame_t f{};f.min={float(i),float(variant),-1};f.r=float(i+variant);std::snprintf(f.nam,sizeof(f.nam),"frame%04d",i);std::memcpy(bytes.data()+h.ofsframes+i*sizeof(f),&f,sizeof(f));}
        for(int i=0;i<tags;++i){md3tag_t t{};t.p={float(i),4,5};std::snprintf(t.nam,sizeof(t.nam),"tag%04d",i);std::memcpy(bytes.data()+h.ofstags+i*sizeof(t),&t,sizeof(t));}
        for(int i=0;i<surfacesCount;++i){
            int o=h.ofssurfs+i*slot;surfOffsets.push_back(o);
            md3surf_t s{};s.id=IDP3_MAGIC;s.numframes=frames+((variant+i)%3==0);s.numverts=3+(variant+i)%4;s.numtris=1+(variant+i)%5;s.numshaders=(variant+i)%3;
            if(i==0&&variant%5==0){s.numverts=s.numtris=0;s.numframes=0;}
            s.ofstris=128;s.ofsshaders=224;s.ofsuv=388;s.ofsxyzn=480;s.ofsend=slot;
            if(variant%2==0){s.ofstris=388;s.ofsuv=128;}
            if(!s.numshaders&&variant%3==0)s.ofsshaders=-o-5;
            if(!s.numverts&&variant%2==0)s.ofsuv=s.ofsxyzn=-o-7;
            if(i==surfacesCount-1&&variant%4==0)s.ofsend=-o-19;
            if(variant%13==0&&s.numverts&&s.numshaders)s.ofsshaders=s.ofsuv; // legacy overlapping sections
            for(int j=0;j<s.numtris;++j){md3tri_t t{{int(rng()%s.numverts),int(rng()%s.numverts),int(rng()%s.numverts)}};std::memcpy(bytes.data()+o+s.ofstris+j*sizeof(t),&t,sizeof(t));}
            for(int j=0;j<s.numshaders;++j){md3shader_t t{};t.i=j;std::snprintf(t.nam,sizeof(t.nam),"shader%04d",j);std::memcpy(bytes.data()+o+s.ofsshaders+j*sizeof(t),&t,sizeof(t));}
            for(int j=0;j<s.numverts;++j){md3uv_t uv{float(j)*.12f,float(j)*.06f};std::memcpy(bytes.data()+o+s.ofsuv+j*sizeof(uv),&uv,sizeof(uv));}
            for(int j=0;j<s.numverts*s.numframes;++j){md3xyzn_t v{int16_t(rng()),int16_t(rng()),int16_t(rng()),uint8_t(rng()),uint8_t(rng())};std::memcpy(bytes.data()+o+s.ofsxyzn+j*sizeof(v),&v,sizeof(v));}
            surfaces.push_back(s);writeSurface(i);
        }
        h.eof=variant%3?int32_t(bytes.size()):0;writeHeader();
    }
    void writeHeader(){std::memcpy(bytes.data(),&h,SIZEOF_MD3HEAD_T);}
    void writeSurface(int i){std::memcpy(bytes.data()+surfOffsets[i],&surfaces[i],SIZEOF_MD3SURF_T);}
};
static void reset(){require(live.empty());trace.clear();allocations=frees=maxmodeltris=maxmodelverts=0;}
static void append(std::vector<unsigned char>&out,const void*p,size_t n){if(n){auto*q=static_cast<const unsigned char*>(p);out.insert(out.end(),q,q+n);}}
static std::vector<unsigned char> snapshot(md3model_t*m){
    std::vector<unsigned char> r;append(r,&m->head,SIZEOF_MD3HEAD_T);append(r,m->head.frames,m->head.numframes*sizeof(md3frame_t));append(r,m->head.tags,m->head.numtags*sizeof(md3tag_t));
    for(int i=0;i<m->head.numsurfs;++i){auto&s=m->head.surfs[i];append(r,&s,SIZEOF_MD3SURF_T);append(r,s.tris,live.at(s.tris));}
    append(r,&maxmodelverts,sizeof(maxmodelverts));append(r,&maxmodeltris,sizeof(maxmodeltris));return r;
}
static int valids,invalids;
static void valid(Fixture const&f,bool known,bool zip){
    reset();Cursor a{&f.bytes,int64_t(f.bytes.size()),0,known,zip};auto*m=legacy(&a);require(m);auto before=snapshot(m);md3free(m);require(live.empty()&&allocations==frees);auto orig=trace;
    reset();Cursor b{&f.bytes,int64_t(f.bytes.size()),0,known,zip};m=md3load(&b);require(m&&snapshot(m)==before&&a.pos==b.pos);md3free(m);
    require(trace==orig&&live.empty()&&allocations==frees);++valids;
}
static void invalid(Fixture const&f,int64_t n=-1,bool known=true,int seek=-1,int read=-1){
    reset();Cursor c{&f.bytes,n<0?int64_t(f.bytes.size()):n,0,known,false,seek,read};
    require(!md3load(&c)&&allocations==frees&&live.empty());++invalids;
}
int main(){
    for(int i=1;i<=256;++i){Fixture f(1+i%4,1+i%3,i%2,i);for(bool known:{false,true})for(bool zip:{false,true})valid(f,known,zip);}
    // Legacy repeated surface header is bounded by the declared loop count.
    Fixture repeated(2,2,1,2);repeated.surfaces[0].ofsend=0;repeated.writeSurface(0);
    valid(repeated,true,false);valid(repeated,false,true);
    // Individually representable sections whose combined allocation overflows.
    md3head_t ph{};ph.numframes=1;
    md3surf_t ps{};ps.numframes=1;ps.numverts=10000000;ps.numtris=60000000;ps.numshaders=20000000;
    AndroidMD3SurfacePlan pp{};require(!EDukeMD3PlanSurface(&ph,&ps,0,false,-1,&pp));
    ps.numverts=150000000;ps.numtris=ps.numshaders=0;require(!EDukeMD3PlanSurface(&ph,&ps,0,false,-1,&pp));
    Fixture f(2,2,1,1);auto header=f.h;auto surf=f.surfaces[0];
    for(int i=0;i<9;++i){f.h=header;switch(i){case 0:f.h.numsurfs=0;break;case 1:f.h.numsurfs=-1;break;case 2:f.h.numsurfs=INT32_MAX;break;case 3:f.h.numframes=0;break;case 4:f.h.numframes=INT32_MAX;break;case 5:f.h.numtags=-1;break;case 6:f.h.numtags=INT32_MAX;break;case 7:f.h.ofsframes=-1;break;case 8:f.h.ofstags=INT32_MAX;break;}f.writeHeader();invalid(f);invalid(f,-1,false);}
    f.h=header;f.writeHeader();
    for(int i=0;i<13;++i){f.surfaces[0]=surf;auto&s=f.surfaces[0];switch(i){case 0:s.numframes=-1;break;case 1:s.numframes=1;break;case 2:s.numverts=-1;break;case 3:s.numverts=INT32_MAX;break;case 4:s.numtris=-1;break;case 5:s.numtris=INT32_MAX;break;case 6:s.numshaders=-1;break;case 7:s.numshaders=INT32_MAX;break;case 8:s.ofstris=INT32_MAX;break;case 9:s.ofsuv=-f.surfOffsets[0]-1;break;case 10:s.ofsend=INT32_MAX;break;case 11:s.ofsend=-f.surfOffsets[0]-1;break;case 12:s.numframes=INT32_MAX;break;}f.writeSurface(0);invalid(f);invalid(f,-1,false);}
    f.surfaces[0]=surf;f.writeSurface(0);
    int p=f.surfOffsets[0]+surf.ofstris;
    md3tri_t t;std::memcpy(&t,f.bytes.data()+p,sizeof(t));
    for(int i=0;i<3;++i)for(int idx:{-1,surf.numverts}){auto q=t;q.i[i]=idx;std::memcpy(f.bytes.data()+p,&q,sizeof(q));invalid(f);}
    std::memcpy(f.bytes.data()+p,&t,sizeof(t));
    reset();Cursor full{&f.bytes,int64_t(f.bytes.size())};auto*m=md3load(&full);require(m);int end=int(full.pos),reads=full.reads;md3free(m);
    // Last nonempty read marks the actual consumed end; ignore unused tail.
    int64_t maxRead=0;for(size_t i=0;i<trace.size();){int64_t code=trace[i++];if(code==2){auto pos=trace[i++],n=trace[i++];if(n>0)maxRead=(std::max)(maxRead,pos+n);}else ++i;}
    for(int n=0;n<maxRead;++n){invalid(f,n,true);invalid(f,n,false);}
    for(int i=0;i<reads;++i)invalid(f,-1,true,-1,i);
    for(int i=0;i<full.seeks;++i){ // All nonempty seeks in this fixture.
        invalid(f,-1,true,i,-1);
    }
    require(end>0);
    std::printf("PASS MD3 actual loader byte/allocator/seek/read parity: %d valid and %d malformed/truncated/failure cases\n",valids,invalids);
}
"""
with tempfile.TemporaryDirectory(prefix="md3-plan-") as d:
    work=Path(d); harness=work/"md3-plan.cpp"
    harness.write_text(fixture.replace("@LEGACY@",old.replace("static md3model_t *md3load(","static md3model_t *legacy(")))
    build=root/"source/build"
    support=[str(build/"src"/x) for x in ("smmalloc.cpp","smmalloc_generic.cpp","smmalloc_tls.cpp")]
    subprocess.run([sys.argv[1] if len(sys.argv)>1 else "cl","/nologo","/O2","/EHsc","/std:c++17","/DUSE_OPENGL=1","/DNOASM=1","/I"+str(build/"include"),"/I"+str(root/"source/glad/include"),str(harness),str(root/"android/app/jni/core_md3_geometry.cpp"),*support,"/Fe:md3-plan.exe"],cwd=work,check=True)
    subprocess.run([str(work/"md3-plan.exe")],cwd=work,check=True,timeout=30)
