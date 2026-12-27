"""python MapClipParityTest.py [cl|c++] [generated nblood-engine.cpp]"""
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
division = pragmas[pragmas.index('static inline int64_t tabledivide64('):]
division = division[:division.index('\n}')+2]
legacy = engine[engine.index('static inline int32_t addscaleclamp('):]
legacy = legacy[:legacy.index('\n#endif')]
wrapper = android[android.index('static int32_t clippoly('):]
wrapper = wrapper[:wrapper.index('\n}')+2]
assert 'AndroidMap_clipPolygon' in wrapper
with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    (folder/'baseline.inc').write_text(division+'\n'+legacy)
    (folder/'android.inc').write_text(wrapper)
    exe = folder/('mapclip.exe' if sys.platform=='win32' else 'mapclip')
    if compiler in ('cl','cl.exe'):
        flags = ['/nologo','/std:c++17','/O2','/EHsc','/I'+str(inc),'/I'+tmp,'/Fe:'+str(exe)]
    else:
        flags = ['-std=c++17','-O2','-I',inc,'-I',tmp,'-o',exe]
    subprocess.run([compiler,*flags,root/'android/tests/CommonMapClipParityTest.cpp',
                    root/'android/app/jni/core_map_clip.cpp'],cwd=folder,check=True)
    subprocess.run([exe],cwd=folder,check=True)
