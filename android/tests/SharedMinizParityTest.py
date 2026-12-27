"""Compile the unchanged miniz C sources twice and test the actual adapter.

Use a Visual Studio x64 developer prompt: python SharedMinizParityTest.py cl
No Android SDK, game data or other engine C++ objects required.
"""
from pathlib import Path
import re, subprocess, sys, tempfile

root=Path(__file__).resolve().parents[2]
jni=root/'android/app/jni'
includes=root/'source/build/include'
compiler=sys.argv[1] if len(sys.argv)>1 else 'cl'
if Path(compiler).name.lower() not in ('cl','cl.exe'):
    raise SystemExit('This fixture expects MSVC in an x64 developer prompt.')

with tempfile.TemporaryDirectory(prefix='miniz-parity-') as directory:
    work=Path(directory)
    aliases=(jni/'core_miniz_prefix.h').read_text().split('/* Include the original configuration')[0]
    (work/'baseline_prefix.h').write_text(aliases.replace('eduke_core_', 'baseline_'))
    units=[]
    def compile(src,obj,prefix=None):
        args=[compiler,'/nologo','/O2','/TC','/std:c11','/I'+str(includes),'/I'+str(jni)]
        if prefix:args+=['/FI'+str(prefix)]
        subprocess.run(args+['/c',str(src),'/Fo'+str(work/obj)],cwd=work,check=True)
        units.append(str(work/obj))
    for name in ('miniz','miniz_tdef','miniz_tinfl'):
        src=root/'source/build/src'/(name+'.c')
        compile(src,'base-'+name+'.obj',work/'baseline_prefix.h')
        compile(src,'core-'+name+'.obj',jni/'core_miniz_prefix.h')
    compile(jni/'core_miniz_allocator.c','allocator.obj')
    compile(jni/'core_miniz_adapter.c','adapter.obj')
    compile(root/'android/tests/SharedMinizHeapFixture.c','heap.obj')
    binary=work/'test.exe'
    subprocess.run([compiler,'/nologo','/O2','/EHsc','/DNOASM=1','/std:c++17','/I'+str(includes),'/I'+str(jni),str(root/'android/tests/SharedMinizParityTest.cpp'),*units,'/Fe:'+str(binary)],cwd=work,check=True)
    subprocess.run([str(binary)],cwd=work,check=True)
