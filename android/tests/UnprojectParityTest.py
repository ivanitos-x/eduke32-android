"""Run the actual unchanged desktop branch against the Android wrapper + core."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]
renderer=Path(sys.argv[2]) if len(sys.argv)>2 else root/'source/build/src/glbuild.cpp'
compiler=sys.argv[1] if len(sys.argv)>1 else 'c++'
text=renderer.read_text(encoding='utf8')
start=text.index('#ifdef __ANDROID__\n#include "',text.index('void buildgl_bindSamplerObject('))
mid=text.index('\n#else\nstatic inline void buildgl_multMatrix4f(',start)
end=text.index('\n#endif\n\nvoid buildgl_setPerspective(',mid)
oracle=text[mid+len('\n#else\n'):end]
# The original algorithm must remain byte-for-byte in each desktop branch.
build=(root/'source/build/src/glbuild.cpp').read_text()
old_start=build.index('static inline void buildgl_multMatrix4f(')
old_end=build.index('\n#endif\n\nvoid buildgl_setPerspective(',old_start)
assert oracle==build[old_start:old_end]
with tempfile.TemporaryDirectory() as directory:
    work=Path(directory)
    (work/'unproject-oracle.inc').write_text(oracle)
    (work/'unproject-wrapper.inc').write_text(text[text.index('\n',start)+1:mid])
    fixture=root/'android/tests/CommonUnprojectParityTest.cpp'
    core=root/'android/app/jni/core_unproject.cpp'
    includes=root/'source/build/include'
    exe=work/('test.exe' if sys.platform=='win32' else 'test')
    if Path(compiler).name.lower() in ('cl','cl.exe'):
        args=[compiler,'/nologo','/std:c++17','/EHsc','/O2','/fp:strict','/I'+directory,'/I'+str(includes),'/Fe:'+str(exe)]
    else:
        args=[compiler,'-std=c++17','-O2','-ffp-contract=off','-I',work,'-I',includes,'-o',exe]
    subprocess.run(args+[fixture,core],cwd=work,check=True)
    subprocess.run([exe],cwd=work,check=True)
