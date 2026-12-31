"""Synthetic failure injection into actual DEF resource-open/read branches."""
from pathlib import Path
import subprocess, tempfile, sys

root=Path(__file__).resolve().parents[2]
compiler=sys.argv[1] if len(sys.argv)>1 else "cl"
nb=Path(sys.argv[2]) if len(sys.argv)>2 else None
old=subprocess.check_output(["git","show","ac826a8d3cec65476a450a3d7a8d3b03973cac36:source/build/src/defs.cpp"],cwd=root).decode()
new=(root/"source/build/src/defs.cpp").read_text()
def extract(src):
    src=src.replace("\r\n","\n")
    a=src.index("case T_PALOOKUP:")
    r=src.index("case T_RAW:",a)
    p=src.index("buildvfs_kfd const fil = kopen4load(fn, 0);",r)
    q=src.index("\n                }\n                case T_COPY:",p)
    h=src.index("case T_HIGHPALOOKUP:")
    x=src.index("fd = kopen4load(fn, 0);",h)
    y=src.index("\n#endif",x)
    return src[p:q],src[x:y]
stub=r"""
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <set>
using buildvfs_kfd=int;
constexpr int buildvfs_kfd_invalid=-1,BSEEK_SET=0,PALETTE_SHADE=2;
constexpr int PR_HIGHPALOOKUP_DIM=4, PR_HIGHPALOOKUP_DATA_SIZE=4*4*4*4;
using coltype=uint32_t;
#define EDUKE32_PREDICT_FALSE(x) (x)
#define LOG_F(...)
static int paletteloaded,numshades,didLoadShade,palCalls,makes,defines,renders,fdMode,seekMode,readCount,dimMode,renderMode;
static int nextfd;
static std::set<int> fds;static std::set<void*> heap;
static char g_noFloorPal[4];
static void *Xmalloc(size_t n){void *p=malloc(n?n:1);assert(p);heap.insert(p);return p;}
static void Xfree(void *p){assert(heap.erase(p)==1);free(p);}
static buildvfs_kfd kopen4load(const char*,int){if(fdMode)return -1;assert(fds.size()<64);fds.insert(++nextfd);return nextfd;}
static void kclose(int fd){assert(fds.erase(fd)==1);}
static int klseek_and_test(int fd,int,int){assert(fds.count(fd));return seekMode;}
static void klseek(int fd,int,int){assert(fds.count(fd));}
static int kfilelength(int fd){assert(fds.count(fd));return 100;}
static int kread(int fd,void*,int length){assert(fds.count(fd));return readCount<=length?readCount:length;}
static bool kread_and_test(int fd,void* p,int length){return kread(fd,p,length)!=length;}
static void paletteSetLookupTable(int,uint8_t*){++palCalls;}
static void paletteMakeLookupTable(int,char*,int,int,int,char){++makes;}
static void kpgetdim(char*,int,int *x,int *y){*x=dimMode?0:16;*y=4;}
static int kprender(char*,int,intptr_t,int,int,int){++renders;return renderMode;}
static void polymer_definehighpalookup(int,int,char*){++defines;}
"""
driver=r"""
static void reset(bool shade,int bytes,int fdFail=0,int seekFail=0,int dimFail=0,int renderFail=0){
 assert(fds.empty()&&heap.empty());paletteloaded=shade?PALETTE_SHADE:0;
 readCount=bytes;fdMode=fdFail;seekMode=seekFail;dimMode=dimFail;renderMode=renderFail;
 didLoadShade=palCalls=makes=defines=renders=0;
}
static void cleanupFixture(){for(auto p:heap)free(p);heap.clear();fds.clear();}
int main(){
 reset(false,256); raw(256); assert(!palCalls&&!makes);
#ifdef FIXED
 assert(fds.empty()&&heap.empty());
 for(int i=0;i<80;++i){raw(256);assert(fds.empty()&&heap.empty());}
#else
 assert(fds.size()==1&&heap.size()==1);cleanupFixture();
 for(int i=0;i<64;++i)raw(256);assert(fds.size()==64&&heap.size()==64);cleanupFixture();
#endif
 reset(true,256);raw(256);assert(fds.empty()&&heap.empty()&&makes==1&&!palCalls);
 reset(false,8192);raw(8192);assert(fds.empty()&&heap.empty()&&palCalls==1&&didLoadShade==1&&numshades==32&&!makes);
 reset(true,255);raw(256);assert(fds.empty()&&heap.empty()&&!palCalls&&!makes);
 reset(false,-1);raw(256);assert(fds.empty()&&heap.empty());
 reset(false,256,1);raw(256);assert(fds.empty()&&heap.empty());
 reset(false,256,0,1);raw(256);assert(fds.empty()&&heap.empty());
 reset(false,99); high();
#ifdef FIXED
 assert(fds.empty()&&heap.empty()&&!renders&&!defines);
 for(int i=0;i<80;++i){high();assert(fds.empty()&&heap.empty());}
#else
 assert(fds.empty()&&heap.size()==1&&!renders&&!defines);cleanupFixture();
#endif
 reset(false,100,0,0,1);high();assert(fds.empty()&&heap.empty()&&!renders&&!defines);
 reset(false,100,0,0,0,1);high();assert(fds.empty()&&heap.empty()&&renders==1&&!defines);
 reset(false,100);high();assert(fds.empty()&&heap.empty()&&renders==1&&defines==1);
 puts("DEF raw/highpal resource ownership and successful calls verified");
}
"""
cases=[("main-old",old,False),("main-new",new,True)]
if nb:
    pinned=nb.read_text()
    # Generated NB file was produced by actual guarded CMake, not a hand patch.
    generated=Path(sys.argv[3]).read_text()
    cases.extend((("blood-old",pinned,False),("blood-new",generated,True)))
if len(sys.argv)>5:
    cases.extend((("legacy-old",Path(sys.argv[4]).read_text(),False),("legacy-new",Path(sys.argv[5]).read_text(),True)))
# Verify exact narrow edits as well as the actual extracted ownership branches.
for i in range(0,len(cases),2):
    original=cases[i][1].replace("\r\n","\n")
    fixed=cases[i+1][1].replace("\r\n","\n")
    pal='                            LOG_F(ERROR, "%s:%d: palookup: shade tables must be loaded before creating additional lookups", script->filename, scriptfile_getlinum(script,cmdtokptr));'
    high='                    kclose(fd); Xfree(highpaldata);'
    assert original.count(pal)==1 and original.count(high)==1
    assert fixed==original.replace(pal,pal+"\n                            Xfree(palookupbuf);\n                            kclose(fil);").replace(high,high+" Xfree(filebuf);")
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    for name,source,fixed in cases:
        raw,high=extract(source)
        prog=stub+'\nstatic void raw(int length){const char *fn="synthetic.raw";int offset=0,id=1;do {\n'+raw+'\n}while(false);}\n'
        prog+='static void high(){const char *fn="synthetic.high";int basepal=0,pal=1;buildvfs_kfd fd;char *highpaldata;do {\n'+high+'\n}while(false);}\n'+driver
        src=d/(name+".cpp"); src.write_text(prog)
        exe=d/(name+".exe")
        if Path(compiler).stem.lower()=="cl":
            cmd=[compiler,"/nologo","/std:c++17","/EHsc",*(["/DFIXED"] if fixed else []),str(src),"/Fe:"+str(exe)]
        else:
            cmd=[compiler,"-std=c++17",*(["-DFIXED"] if fixed else []),str(src),"-o",str(exe)]
        subprocess.run(cmd,cwd=d,check=True)
        subprocess.run([str(exe)],check=True)
        print(name,"passed")
