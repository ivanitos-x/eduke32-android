"""Exercise the production Duke ProcessGroups loop with mocked native file descriptors."""
from pathlib import Path
import subprocess, tempfile, sys

root = Path(__file__).resolve().parents[2]
source = (root / "source/duke3d/src/grpscan.cpp").read_text()
start = source.index("static void ProcessGroups(")
end = source.index("\n#endif", start)
body = source[start:end]
stub = r"""
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <vector>
using native_t = int64_t;
constexpr int BMAX_PATH=256, BO_RDONLY=1, BO_BINARY=2, BS_IREAD=4;
struct grpcache { grpcache *next; int32_t size,mtime,crcval; char name[BMAX_PATH]; };
struct BUILDVFS_FIND_REC { const char* name; BUILDVFS_FIND_REC *next; };
struct Bstat { int64_t st_size,st_mtime; };
struct grpinfo_t { int number; };
struct grpfile_t { char *filename; const grpinfo_t *type; grpfile_t *next; };
static struct grpcache *grpcache=nullptr,*usedgrpcache=nullptr;
static grpfile_t *foundgrps=nullptr;
static grpinfo_t known{1};
static int mode, opens, closes, stats, reads, lookups, crcCalls, live;
static int openfrompath(const char*,int,int){++opens;if(mode==0)return -1;++live;return 47;}
static int Bfstat(int fd,struct Bstat *st){assert(fd==47&&live==1);++stats;if(mode==1)return 1;st->st_size=mode==2?0:mode==3?100001:mode==5?65536:mode==6?65537:100; st->st_mtime=775;return 0;}
static int read(int fd,void *buf,int n){assert(fd==47&&live==1&&n==65536);++reads;if(mode==7)return -1;
 int ret=(mode==5||mode==6)&&reads==1?65536:mode==5?0:mode==6?1:100;
 memset(buf,0x42,ret);return ret;}
static void close(int fd){assert(fd==47&&live==1);++closes;--live;}
static int Bcrc32(uint8_t* buf,int b,int crc){++crcCalls;assert(b>0&&buf[0]==0x42);return crc+b;}
static const grpinfo_t *FindGrpInfo(int crc,int size){++lookups;return crc==size?&known:nullptr;}
static int findfrompath(const char*,char **){assert(false);return -1;}
static int Bstat(const char*,struct Bstat*){assert(false);return -1;}
#define Xmalloc malloc
#define Xcalloc calloc
#define Xfree free
#define Xstrdup strdup
#define Bstrcmp strcmp
#define DLOG_F(...)
#define LOG_F(...)
static void Bstrncpyz(char *out,const char *str,int n){strncpy(out,str,n-1);out[n-1]=0;}
"""
driver = r"""
int main(){
 BUILDVFS_FIND_REC entry{"synthetic.grp",nullptr};
 for (mode=0;mode<8;++mode){
   opens=closes=stats=reads=lookups=crcCalls=live=0;
   ProcessGroups(&entry,100000);
   assert(opens==1 && live==0 && closes==(mode!=0));
   assert(stats==(mode!=0));
   if(mode<4){assert(reads==0&&lookups==0&&crcCalls==0&&!usedgrpcache&&!foundgrps);}
   else {
     assert(reads==(mode==5||mode==6?2:1));
     assert(crcCalls==(mode==6?2:mode==7?0:1));
     assert(lookups==1 && usedgrpcache && !usedgrpcache->next);
     assert(strcmp(usedgrpcache->name,"synthetic.grp")==0 && usedgrpcache->mtime==775);
     int size=mode==5?65536:mode==6?65537:100;
     assert(usedgrpcache->size==size && usedgrpcache->crcval==(mode==7?0:size));
     if(mode==7)assert(!foundgrps);
     else {assert(foundgrps&&foundgrps->type==&known&&!foundgrps->next);free(foundgrps->filename);free(foundgrps);foundgrps=nullptr;}
     free(usedgrpcache);usedgrpcache=nullptr;
   }
 }
 puts("Duke ProcessGroups: 8 descriptor and CRC cases passed");
}
"""
compiler=sys.argv[1] if len(sys.argv)>1 else "cl"
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    src=d/"test.cpp"; src.write_text(stub+body+driver)
    exe=d/"test.exe"
    if Path(compiler).stem.lower()=="cl":
        cmd=[compiler,"/nologo","/std:c++17","/EHsc","/D_CRT_SECURE_NO_WARNINGS",str(src),"/Fe:"+str(exe)]
    else:
        cmd=[compiler,"-std=c++17",str(src),"-o",str(exe)]
    subprocess.run(cmd,cwd=d,check=True)
    subprocess.run([str(exe)],check=True)
