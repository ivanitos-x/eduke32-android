"""Exact MD2 loader prefix with mocked VFS, bounded allocator and cleanup proof."""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
compiler = sys.argv[1] if len(sys.argv) > 1 else 'cl'
source_path = 'source/build/src/mdsprite.cpp'
old = subprocess.check_output(['git','show','d05f83ab6:'+source_path],cwd=root).decode()
new = (root/source_path).read_text()
def prefix(source):
    start = source.index('static md2model_t *md2load(')
    return source[start:source.index('    Bstrcpy(st,filnam);',start)]
assert hashlib.sha256(prefix(old).encode()).hexdigest()=='c9d8dfd1b4a929d245375dda0b33fdfced07614e15e5985df31a962dbd245b39'
# Explicitly verify only both validation guards changed in the real loader prefix.
# main header guard is immediately after magic check rather than before ournumskins; normalize for comparison.
a = '\n#ifdef EDUKE_SHARED_MD3_GEOMETRY\n    if (!EDukeMD2ValidateHeader(&head, kfilelength(fil))) { Xfree(m); return nullptr; }\n#endif'
b = '#ifdef EDUKE_SHARED_MD3_GEOMETRY\n    if (!EDukeMD2ValidateIndices(m->tris, head.numtris, head.numverts, head.numuv)) { md2free(m); return nullptr; }\n#endif\n\n'
assert prefix(new).count(a)==1 and prefix(new).count(b)==1
assert prefix(new).replace(a,'').replace(b,'')==prefix(old)

fixture = r"""
#include "android_md3_geometry.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <vector>
namespace loguru { void log_and_abort(int, char const *, char const *, unsigned, char const *, ...) { std::abort(); } }
static void require(bool v){if(!v){std::fputs("MD2 bounds assertion failed\n",stderr);std::abort();}}
static std::map<void*,size_t> allocs;
static int allocations, frees, reads;
static std::vector<unsigned char> file;
static size_t cursor;
static bool unknownLength;
static void *testAlloc(size_t n){require(n<=4096);auto p=std::malloc(n?n:1);require(p!=nullptr);allocs[p]=n;allocations++;return p;}
static void *testZero(size_t n,size_t s){auto p=testAlloc(n*s);std::memset(p,0,n*s);return p;}
static void testFree(void *p){if(!p)return;require(allocs.erase(p)==1);std::free(p);frees++;}
#undef Xmalloc
#undef Xcalloc
#undef Xfree
#define Xmalloc testAlloc
#define Xcalloc testZero
#define Xfree testFree
#undef kread_and_test
#define kread_and_test(handle,buffer,n) mockRead(buffer,n)
#define klseek(handle,offset,mode) cursor=size_t(offset)
#define kfilelength(handle) (unknownLength?-1:int64_t(file.size()))
static bool mockRead(void *out,size_t n){reads++;if(!n)return false;if(cursor>file.size()||n>file.size()-cursor)return true;std::memcpy(out,file.data()+cursor,n);cursor+=n;return false;}
static void md2free(md2model_t *m){if(!m)return;Xfree(m->texid);Xfree(m->skinfn);Xfree(m->basepath);Xfree(m->uv);Xfree(m->tris);Xfree(m->glcmds);Xfree(m->frames);Xfree(m);}
@OLD@
    return m;
}
@NEW@
    return m;
}
static md2head_t base(){md2head_t h{};h.id=IDP2_MAGIC;h.vers=8;h.skinxsiz=64;h.skinysiz=64;h.numverts=3;h.numuv=3;h.numtris=1;h.numframes=2;h.framebytes=56;h.ofsframes=sizeof(h);h.ofstris=h.ofsframes+2*h.framebytes;h.ofsuv=h.ofstris+sizeof(md2tri_t);h.ofseof=h.ofsuv+3*sizeof(md2uv_t);return h;}
static void setup(md2head_t const&h, size_t size, md2tri_t const&t){file.assign(size,0);auto n=(std::min)(size,sizeof(h));if(n)std::memcpy(file.data(),&h,n);if(h.ofstris>=0&&size_t(h.ofstris)<=size&&sizeof(t)<=size-size_t(h.ofstris))std::memcpy(file.data()+h.ofstris,&t,sizeof(t));cursor=0;allocations=frees=reads=0;unknownLength=false;require(allocs.empty());}
static md2tri_t triangle(){return {{0,1,2},{2,0,1}};}
static void bad(md2head_t h,bool early=true){setup(h,base().ofseof,triangle());auto m=checked(0,"synthetic.md2");require(!m&&allocs.empty()&&allocations==frees);if(early)require(allocations==1);}
static void valid(md2head_t h){setup(h,h.ofseof,triangle());auto a=legacy(0,"synthetic.md2");require(a&&a->numframes==h.numframes);std::vector<unsigned char> frames(a->frames,a->frames+a->numframes*a->framebytes);md2tri_t tri=a->tris[0];md2free(a);require(allocs.empty());setup(h,h.ofseof,triangle());auto b=checked(0,"synthetic.md2");require(b&&b->numframes==h.numframes&&b->framebytes==h.framebytes&&!std::memcmp(b->frames,frames.data(),frames.size())&&!std::memcmp(b->tris,&tri,sizeof(tri)));md2free(b);require(allocs.empty()&&allocations==frees);}
int main(){
    auto h=base();valid(h);
    // Padded offsets and harmless extra bytes continue to work.
    h=base();h.ofsframes+=8;h.ofstris+=15;h.ofsuv+=20;h.ofseof+=32;valid(h);
    h=base();h.ofsskins=-1;h.ofsglcmds=-1;valid(h); // ignored empty sections
    h=base();h.numverts=-1;bad(h);h=base();h.numuv=-1;bad(h);h=base();h.numtris=-1;bad(h);h=base();h.numframes=-1;bad(h);h=base();h.numskins=-1;bad(h);h=base();h.numglcmds=-1;bad(h);h=base();h.framebytes=-1;bad(h);
    h=base();h.numframes=INT32_MAX;bad(h);h=base();h.numtris=INT32_MAX;bad(h);h=base();h.numuv=INT32_MAX;bad(h);h=base();h.numglcmds=INT32_MAX;bad(h);h=base();h.numskins=INT32_MAX;bad(h);
    h=base();h.numtris=60000000;h.numframes=20;require(!EDukeMD2ValidateHeader(&h,-1)); // converted position product overflow even with unknown length
    h=base();h.framebytes=51;bad(h);h=base();h.ofsframes=-1;bad(h);h=base();h.ofstris=INT32_MAX;bad(h);h=base();h.ofsuv=h.ofseof;bad(h);h=base();h.numskins=1;h.ofsskins=-1;bad(h);
    // Trailing short reads must preserve the existing cleanup with unknown VFS length.
    h=base();for(size_t n:{size_t(1),size_t(h.ofsframes+1),size_t(h.ofstris+1),size_t(h.ofsuv+1)}){setup(h,n,triangle());unknownLength=true;require(!checked(0,"synthetic.md2")&&allocs.empty()&&allocations==frees);}
    // All triangle corner slots and both index arrays fail safely after allocation/read.
    h=base();for(int j=0;j<3;j++)for(bool uv:{false,true}){auto t=triangle();(uv?t.u:t.v)[j]=3;setup(h,h.ofseof,t);require(!checked(0,"synthetic.md2")&&allocs.empty()&&allocations==frees&&allocations==5);}
    require(EDukeMD2ValidateIndices(nullptr,0,0,0)&&!EDukeMD2ValidateIndices(nullptr,1,3,3));
    auto t=triangle();t.v[2]=65535;t.u[2]=65535;require(EDukeMD2ValidateIndices(&t,1,65536,65536)&&!EDukeMD2ValidateIndices(&t,1,65535,65536));
    std::puts("PASS real MD2 loader prefix: valid byte parity, header products/offsets, six invalid corner indices, short-read cleanup, empty/large legal indices");
}
"""
code=fixture.replace('@OLD@',prefix(old).replace('static md2model_t *md2load(', 'static md2model_t *legacy(')).replace('@NEW@',prefix(new).replace('static md2model_t *md2load(', 'static md2model_t *checked('))
with tempfile.TemporaryDirectory() as directory:
    work=Path(directory);harness=work/'md2-bounds.cpp';harness.write_text(code,encoding='utf8');build=root/'source/build'
    includes=['/I'+str(build/'include'),'/I'+str(root/'source/glad/include')]
    support=[str(build/'src'/u) for u in ('smmalloc.cpp','smmalloc_generic.cpp','smmalloc_tls.cpp')]
    subprocess.run([compiler,'/nologo','/O2','/EHsc','/std:c++17','/DUSE_OPENGL=1','/DNOASM=1','/DEDUKE_SHARED_MD3_GEOMETRY=1',*includes,str(harness),str(root/'android/app/jni/core_md3_geometry.cpp'),*support,'/Fe:md2-bounds.exe'],cwd=work,check=True)
    subprocess.run([str(work/'md2-bounds.exe')],cwd=work,check=True,timeout=20)
