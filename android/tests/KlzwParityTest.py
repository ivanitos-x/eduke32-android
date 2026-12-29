"""Compare pinned KLZW streams, callback traces and interleaved independent state."""
from pathlib import Path
import subprocess, tempfile, sys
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
int main() { static AndroidKlzwState states[2]; unsigned seed=12345; int cases=0, trunc=0; for(int width:{1,3,4,7,16,257,1024,16384,16385}) for(int count:{1,2,5,37}) for(int mode=0;mode<4;mode++) {
 size_t size=size_t(width)*count; std::vector<unsigned char> input(size),r(size),a(size); for(size_t i=0;i<size;i++){seed=1664525*seed+1013904223;input[i]= mode==0?0:mode==1?i%2:mode==2?i%251:seed>>24;}
 Stream b,c; RefWrite(input.data(),width,count,h(b),wr); auto &s=states[cases%2]; AndroidKlzw_Write(&s,input.data(),width,count,h(c),wr); check(b.bytes==c.bytes && b.sizes==c.sizes); Stream d=c; d.sizes.clear(); Stream e=b;e.sizes.clear(); int ra=RefRead(r.data(),width,count,h(e),rd), rb=AndroidKlzw_Read(&s,a.data(),width,count,h(d),rd); check(ra==rb && r==a && r==input && d.sizes==e.sizes && d.at==e.at);
 Stream pub;klzw_write_compressed(input.data(),width,count,h(pub),wr);check(pub.bytes==b.bytes && pub.sizes==b.sizes);pub.sizes.clear();std::fill(a.begin(),a.end(),0);check(klzw_read_compressed(a.data(),width,count,h(pub),rd)==ra && a==r);
 for(size_t limit:{size_t(0),size_t(1),size_t(2),b.bytes.size()-1}) {Stream x=b,y=b;x.sizes.clear();y.sizes.clear();x.limit=y.limit=limit;std::fill(a.begin(),a.end(),9);std::fill(r.begin(),r.end(),9);check(RefRead(r.data(),width,count,h(x),rd)==AndroidKlzw_Read(&s,a.data(),width,count,h(y),rd) && x.at==y.at && x.sizes==y.sizes && a==r);trunc++;} cases++;
 }std::printf("PASS %d byte-exact streams and public ABI round trips, %d truncated callback traces, alternating independent contexts\n",cases,trunc); }
"""
with tempfile.TemporaryDirectory() as tmp:
    t=Path(tmp); (t/'reference.cpp').write_text('#define klzw_read_compressed RefRead\n#define klzw_write_compressed RefWrite\n'+reference); (t/'fixture.cpp').write_text(fixture)
    args=[compiler,'/nologo','/std:c++20','/EHsc','/J','/O2','/DNDEBUG','/DNOASM=1','/DEDUKE_SHARED_KLZW=1','/I'+str(root/'source/build/include'),'/I'+str(root/'source/voidwrap/include'),str(t/'reference.cpp'),str(t/'fixture.cpp'),str(root/'android/app/jni/core_klzw.cpp'),str(root/'source/build/src/klzw.cpp'),*[str(root/'source/build/src'/unit) for unit in ('smmalloc.cpp','smmalloc_generic.cpp','smmalloc_tls.cpp')],'/Fe:'+str(t/'parity.exe')]
    subprocess.run(args, cwd=t, check=True); subprocess.run([str(t/'parity.exe')], cwd=t, check=True)
