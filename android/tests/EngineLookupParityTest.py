"""Compare all 72,704 bytes of three cold table groups and caller order."""
import hashlib,re,subprocess,sys,tempfile,zlib
from pathlib import Path
root=Path(__file__).resolve().parents[2]; nb=Path(sys.argv[1]);archive=Path(sys.argv[2]);cmake=Path(sys.argv[3])
def fn(text,name):
 return re.search(r'^(?:static[^\n]*? )?\w+\s+'+name+r'\([^\n]*\)\n\{.*?\n\}',text,re.S|re.M)[0]
pins={'msqrtasm':'94d8c19ab7715e74fbf67edd0d143bd3cc2fb1ea95a5655985e5685cd89e4929',
      'initksqrt':'554e8a6bfb542587d2f1c750f1212002c8640062b9cfe9f6755d9f674610ffb0',
      'calcbritable':'eb3538bd95fbead72f10906be2b881294e5e49f8ef88fd820b9e1cdce3450c9e',
      'engineLoadTables':'c1014d0f5301eba98d75c8d4ec4be60ada43a3e02ac7f83f8bfbc843d237c6b2'}
nb_source=nb/'build/src/engine.cpp'; legacy_source=archive/'engine.cpp'
assert hashlib.sha256(nb_source.read_bytes()).hexdigest()=='37544478fbae11f2d0f4507dc2b0f830ec2ba64f15cc2f36573b652d980cf5ee'
assert hashlib.sha256(legacy_source.read_bytes()).hexdigest()=='91bdaef2ede668ae8309ba975720d3f7de85422627693e6edcf0d670166d5202'
old=nb_source.read_text();legacy=legacy_source.read_text()
for name,sha in pins.items():
 assert hashlib.sha256(fn(old,name).encode()).hexdigest()==sha and fn(old,name)==fn(legacy,name)
lookup=fn(old,'engineLoadTables')
angles=lookup[lookup.index('        for (i=0; i<=512; i++)'):lookup.index('#ifdef B_LITTLE_ENDIAN')].rstrip()
for name,body in [('engine_lookup_msqrt.inc',fn(old,'msqrtasm')+'\n'),('engine_lookup_sqrt.inc',fn(old,'initksqrt').split('\n{\n',1)[1][:-1]),('engine_lookup_brightness.inc',fn(old,'calcbritable').split('\n{\n',1)[1][:-1]),('engine_lookup_angles.inc',angles+'\n')]:
 assert (root/'source/build/include'/name).read_text()==body,name
def strip_nonempty(s):return [l.strip() for l in s.splitlines() if l.strip()]
def owner_order(text):
 f=fn(text,'engineLoadTables')
 expected=lookup.replace(angles,'        AndroidInitAngleTables(sintable, radarang, qradarang);')
 assert strip_nonempty(f)==strip_nonempty(expected)
 for marker in ('static char tablesloaded = 0;', 'initksqrt();', 'reciptable[i] = divscale30', 'sloptable[i] = krecipasm', 'AndroidInitAngleTables(', 'Bcrc32((uint8_t *)sintable', 'Bcrc32((uint8_t *)radarang', 'LOG_F(WARNING', 'calcbritable();', 'tablesloaded = 1;'):
  assert marker in f
 assert f.index('initksqrt();')<f.index('reciptable[i]')<f.index('sloptable[i]')<f.index('AndroidInitAngleTables(')<f.index('Bcrc32')<f.index('calcbritable();')<f.index('tablesloaded = 1;')
def verify_source(before,after):
 assert before.count('\n')==after.count('\n')
 owner_order(after)
 # All original text outside the exact three generator sites and one include
 # anchor must be byte-identical including all startup CRC diagnostics.
 expected=before.replace(fn(before,'initksqrt'),fn(after,'initksqrt')).replace(fn(before,'calcbritable'),fn(after,'calcbritable')).replace(angles,'        AndroidInitAngleTables(sintable, radarang, qradarang);')
 def normalized(s):return [l.strip() for l in s.splitlines() if l.strip() and 'android_engine_lookup.h' not in l]
 assert normalized(expected)==normalized(after)
with tempfile.TemporaryDirectory() as td:
 t=Path(td);generated=t/'nb.cpp';script=t/'generate.cmake'
 script.write_text('include("'+(root/'android/app/jni/engine_lookup_extract.cmake').as_posix()+'")\nfile(READ "'+nb_source.as_posix()+'" source_text)\neduke_share_engine_lookups(source_text)\nfile(WRITE "'+generated.as_posix()+'" "${source_text}")\n')
 subprocess.run([str(cmake),'-P',str(script)],check=True);verify_source(old,generated.read_text())
 lg=t/'legacy.cpp';subprocess.run([str(cmake),'-DLEGACY_ENGINE_SOURCE='+str(legacy_source),'-DLOOKUP_OUTPUT='+str(lg),'-P',str(root/'android/app/jni/engine_lookup_legacy.cmake')],check=True);verify_source(legacy,lg.read_text())
 # Desktop fallback is the original body; main Android startup order stays identical.
 main=(root/'source/build/src/engine.cpp').read_text()
 main_f=fn(main,'engineLoadTables')
 main_f=main_f.replace('#ifdef EDUKE_SHARED_ENGINE_LOOKUP\n        AndroidInitAngleTables(sintable, radarang, qradarang);\n#else\n#include "engine_lookup_angles.inc"\n#endif','        AndroidInitAngleTables(sintable, radarang, qradarang);')
 assert strip_nonempty(main_f)==strip_nonempty(lookup.replace(angles,'        AndroidInitAngleTables(sintable, radarang, qradarang);'))
 host=r"""
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
#include <cstring>
#include <cassert>
#include <cstdio>
#include <array>
#include "android_engine_lookup.h"
#define BANG2RAD (3.14159265358979323846f * (1.f/1024.f))
static inline int32_t klabs(int32_t a){return abs(a);}
static inline int32_t fix16_from_float(float a){return (int32_t)(a*0x00010000+(a>=0?0.5f:-0.5f));}
struct Tables {
 uint16_t sqrtable[4096],shlookup[4352],sqrtable_old[2048];
 int16_t sintable[2048],radarang[1280];
 int32_t qradarang[10240];
 char britable[16][256];
};
static_assert(sizeof(Tables)==72704);
struct Original:Tables {
"""+fn(old,'msqrtasm')+'\n'+fn(old,'initksqrt').replace('static inline void','void')+'\n'+fn(old,'calcbritable').replace('static inline void','void')+'\nvoid initang(){int32_t i;\n'+angles+r"""
}
};
struct Guarded {
 uint64_t before=0x1234567812345678;
 Tables data;
 uint64_t after=0xabcdef98abcdef98;
};
void fill(Tables& a){
 AndroidInitSqrtTables(a.sqrtable,a.shlookup,a.sqrtable_old);
 AndroidInitAngleTables(a.sintable,a.radarang,a.qradarang);
 AndroidInitBrightnessTable(a.britable);
}
int main(){
 Original old;memset(&old,0x19,sizeof old);old.initksqrt();old.initang();old.calcbritable();
 Guarded a,b;memset(&a.data,0x77,sizeof a.data);memset(&b.data,0xa5,sizeof b.data);
 fill(a.data);assert(!memcmp(&old,&a.data,sizeof old));
 fill(b.data);assert(!memcmp(&old,&b.data,sizeof old));
 assert(a.before==0x1234567812345678&&a.after==0xabcdef98abcdef98);
 assert(b.before==0x1234567812345678&&b.after==0xabcdef98abcdef98);
 // A later initialization cannot touch another caller's data.
 a.data.sintable[0]=123;fill(b.data);assert(a.data.sintable[0]==123);
 assert(!memcmp(&old,&b.data,sizeof old));
 FILE* f=fopen("tables.bin","wb");assert(f);fwrite(&old,1,sizeof old,f);fclose(f);
}
"""
 src=t/'test.cpp';src.write_text(host)
 vc=Path(r'D:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat')
 cmd=f'call "{vc}" >nul && cl /nologo /EHsc /J /O2 /I"{root/"source/build/include"}" "{src}" "{root/"android/app/jni/core_engine_lookup.cpp"}" /Fe:"{t/"test.exe"}" && "{t/"test.exe"}"'
 batch=t/'run.cmd';batch.write_text('@echo off\n'+cmd+'\n');subprocess.run(['cmd','/c',str(batch)],cwd=t,check=True)
 b=(t/'tables.bin').read_bytes();assert len(b)==72704
 sine=b[20992:20992+4096];radar=b[20992+4096:20992+4096+1280]
 print('PASS all 72,704 bytes x independent owners; source/order/CRC paths and legacy generator exact')
 print('Host original/new CRC sine=%08x radar-first640=%08x'%(zlib.crc32(sine),zlib.crc32(radar)))
