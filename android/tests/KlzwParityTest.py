"""Compare pinned KLZW streams, callback traces and interleaved independent state."""
from pathlib import Path
import os, subprocess, tempfile, sys
root = Path(__file__).resolve().parents[2]
compiler = sys.argv[1] if len(sys.argv) > 1 else 'cl'
reference = subprocess.check_output(['git','show','4f048820e:source/build/src/klzw.cpp'], cwd=root).decode('utf-8')
fixture = r"""
#include "android_klzw.h"
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdlib>
namespace loguru { void log_and_abort(int, char const *, char const *, unsigned, char const *, ...) { std::abort(); } }
extern "C" int32_t RefRead(void *,int,int,intptr_t,klzw_readfunc);
extern "C" void RefWrite(void const *,int,int,intptr_t,klzw_writefunc);
struct Stream { std::vector<unsigned char> bytes; std::vector<int> sizes; size_t at=0; size_t limit=~size_t(0); };
static void wr(intptr_t f, void const *p, int32_t n) { auto &s=*reinterpret_cast<Stream *>(f); s.sizes.push_back(n); auto q=static_cast<unsigned char const *>(p); s.bytes.insert(s.bytes.end(),q,q+n); }
static int32_t rd(intptr_t f, void *p, int32_t n) { auto &s=*reinterpret_cast<Stream *>(f); s.sizes.push_back(n); size_t max=(std::min)(s.bytes.size(),s.limit); size_t a=(std::min)(size_t(n),max-s.at); std::memcpy(p,s.bytes.data()+s.at,a); s.at+=a; return int(a); }
static intptr_t h(Stream &s) {return reinterpret_cast<intptr_t>(&s);}
static void check(bool b) {if(!b){std::fprintf(stderr,"KLZW parity failure\n");std::abort();}}
int main(int argc, char **argv) { static AndroidKlzwState states[2]; unsigned seed=12345; int cases=0, trunc=0; for(int width:{1,3,4,7,16,257,1024,16384,16385}) for(int count:{1,2,5,37}) for(int mode=0;mode<4;mode++) {
 size_t size=size_t(width)*count; std::vector<unsigned char> input(size),r(size),a(size); for(size_t i=0;i<size;i++){seed=1664525*seed+1013904223;input[i]= mode==0?0:mode==1?i%2:mode==2?i%251:seed>>24;}
 Stream b,c; RefWrite(input.data(),width,count,h(b),wr); auto &s=states[cases%2]; AndroidKlzw_Write(&s,input.data(),width,count,h(c),wr); check(b.bytes==c.bytes && b.sizes==c.sizes); Stream d=c; d.sizes.clear(); Stream e=b;e.sizes.clear(); int ra=RefRead(r.data(),width,count,h(e),rd), rb=AndroidKlzw_Read(&s,a.data(),width,count,h(d),rd); check(ra==rb && r==a && r==input && d.sizes==e.sizes && d.at==e.at);
 Stream pub;klzw_write_compressed(input.data(),width,count,h(pub),wr);check(pub.bytes==b.bytes && pub.sizes==b.sizes);pub.sizes.clear();std::fill(a.begin(),a.end(),0);check(klzw_read_compressed(a.data(),width,count,h(pub),rd)==ra && a==r);
 for(size_t limit:{size_t(0),size_t(1),size_t(2),b.bytes.size()-1}) {Stream x=b,y=b;x.sizes.clear();y.sizes.clear();x.limit=y.limit=limit;std::fill(a.begin(),a.end(),9);std::fill(r.begin(),r.end(),9);check(RefRead(r.data(),width,count,h(x),rd)==AndroidKlzw_Read(&s,a.data(),width,count,h(y),rd) && x.at==y.at && x.sizes==y.sizes && a==r);trunc++;} cases++;
 }
 // SW writes GameVersion (int32=20) as a separate MWRITE block, then
 // description and game payload. Use the real shared public KLZW wrapper
 // to build a synthetic stream, never any real game/save data.
 if(argc != 2) return 1;
 int32_t version=20; unsigned char description[80]={}, payload[256];
 for(size_t i=0;i<sizeof payload;i++) payload[i]=static_cast<unsigned char>(i);
 Stream baseline, shared;
 auto pair=[&](const void *bytes,int width){RefWrite(bytes,width,1,h(baseline),wr);klzw_write_compressed(bytes,width,1,h(shared),wr);};
 pair(&version,sizeof version); pair(description,sizeof description); pair(payload,sizeof payload);
 check(baseline.bytes==shared.bytes && shared.bytes.size()>110);
 FILE *file=std::fopen(argv[1],"wb"); check(file!=nullptr);
 check(std::fwrite(shared.bytes.data(),1,shared.bytes.size(),file)==shared.bytes.size());check(std::fclose(file)==0);
 std::printf("PASS %d byte-exact streams and public ABI round trips, %d truncated callback traces, alternating independent contexts\n",cases,trunc);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    t=Path(tmp); (t/'reference.cpp').write_text('#define klzw_read_compressed RefRead\n#define klzw_write_compressed RefWrite\n'+reference); (t/'fixture.cpp').write_text(fixture)
    args=[compiler,'/nologo','/std:c++20','/EHsc','/J','/O2','/DNDEBUG','/DNOASM=1','/DEDUKE_SHARED_KLZW=1','/I'+str(root/'source/build/include'),'/I'+str(root/'source/voidwrap/include'),str(t/'reference.cpp'),str(t/'fixture.cpp'),str(root/'android/app/jni/core_klzw.cpp'),str(root/'source/build/src/klzw.cpp'),*[str(root/'source/build/src'/unit) for unit in ('smmalloc.cpp','smmalloc_generic.cpp','smmalloc_tls.cpp')],'/Fe:'+str(t/'parity.exe')]
    subprocess.run(args, cwd=t, check=True); save=t/'synthetic-sw.sav'
    subprocess.run([str(t/'parity.exe'), str(save)], cwd=t, check=True)
    # Exercise Java SAF validation and document publication on real shared
    # native codec bytes, including unchanged byte-for-byte provider copy.
    tests=root/'android/tests'
    java=root/'android/app/src/main/java/com/codex/eduke32'
    jdk=Path(os.environ['JAVA_HOME'])/'bin' if 'JAVA_HOME' in os.environ else None
    javac=str(jdk/'javac') if jdk else 'javac'
    runtime=str(jdk/'java') if jdk else 'java'
    java_dir=t/'saf'; java_dir.mkdir()
    subprocess.run([javac,'-encoding','UTF-8','-d',str(java_dir),str(tests/'NativeSaveSyncTest.java'),*[
        str(java/f'{name}.java') for name in ('GamePreset','NativeSaveFiles','LegacySaveArchive','SaveDocumentWriter','ScopedBackupPolicy','StorageText')
    ]],cwd=java_dir,check=True)
    subprocess.run([runtime,'-ea','-cp',str(java_dir),'com.codex.eduke32.NativeSaveSyncTest',str(save)],cwd=java_dir,check=True)
