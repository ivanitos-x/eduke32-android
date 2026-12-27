"""python SpriteLayoutParityTest.py [cl|c++] [generated nblood-engine.cpp]"""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
inc = root/'source/build/include'
compiler = sys.argv[1] if len(sys.argv)>1 else 'c++'
engine = (root/'source/build/src/engine.cpp').read_text(encoding='utf8')
android = Path(sys.argv[2]).read_text(encoding='utf8') if len(sys.argv)>2 else engine
pragmas = (inc/'pragmas.h').read_text()
def function(text, signature):
    i=text.index(signature)
    return text[i:text.index('\n}',i)+2]+'\n'


def layout(s):
    return function(s,'void dorotspr_handle_bit2(')


build=(inc/'build.h').read_text()
legacy=build[build.index('enum {',build.index("// rotatesprite 'orientation'")):]
legacy=legacy[:legacy.index('};')+2]+'\n'
legacy+=pragmas[pragmas.index('#define qw('):pragmas.index('#define DIVTABLESIZE')]
legacy+="""
constexpr int DIVTABLESIZE=16384;
static libdivide::libdivide_s64_t divtable64[DIVTABLESIZE];
static int64_t lastd_s64;
"""
legacy+=function(pragmas,'static inline int64_t tabledivide64(')
legacy+=function(pragmas,'static inline int32_t scale(')
legacy+=next(line for line in pragmas.splitlines() if ' divscale(' in line and 'qw(eax)' in line)+'\n'
legacy+=next(line for line in pragmas.splitlines() if ' mulscale(' in line and 'qw(eax)' in line)+'\n'
legacy+="""
#define divscale16(x,y) divscale(x,y,16)
#define mulscale16(x,y) mulscale(x,y,16)
"""
compat=(inc/'compat.h').read_text()
negate=function(compat,'NEGATE_ON_CONDITION(T value, T2 condition)')
legacy+='template<class T,class T2> T '+negate
legacy+=layout(engine[engine.index('#else\nvoid dorotspr_handle_bit2('):])
wrapper=layout(android)
assert 'AndroidSprite_layout(' in wrapper
with tempfile.TemporaryDirectory() as tmp:
    folder=Path(tmp)
    (folder/'legacy.inc').write_text(legacy)
    (folder/'candidate.inc').write_text(wrapper)
    exe = folder/('mapclip.exe' if sys.platform=='win32' else 'mapclip')
    if compiler in ('cl','cl.exe'):
        flags = ['/nologo','/std:c++17','/O2','/EHsc','/I'+str(inc),'/I'+tmp,'/Fe:'+str(exe)]
    else:
        flags = ['-std=c++17','-O2','-I',inc,'-I',tmp,'-o',exe]
    subprocess.run([compiler,*flags,root/'android/tests/CommonSpriteLayoutParityTest.cpp',
                    root/'android/app/jni/core_sprite_layout.cpp'],cwd=folder,check=True)
    subprocess.run([exe],cwd=folder,check=True)
