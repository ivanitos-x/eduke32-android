"""Compile the production SW adapter against deterministic capture and geometry adapters."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[2]
src=(root/'source/sw/src/rooms.cpp').read_text()
a=src.index('static unsigned SW_LinkedSurfaceKind(')
b=src.index('#if DIAGNOSTICS',src.index('static bool SW_DrawPolymerFAF(',a))
c=src.index('#endif',b)+len('#endif')
d=src.index('\n#endif',c)
body=src[a:d]
template=Path(__file__).with_suffix('.cpp').read_text()
with tempfile.TemporaryDirectory() as tmp:
    work=Path(tmp)
    (work/'test.cpp').write_text(template.replace('// INSERT PRODUCTION SW FAF',body))
    subprocess.run(['cl','/nologo','/O2','/EHsc','/std:c++17','/D__ANDROID__=1','/I'+str(root/'source/build/include'),'test.cpp',str(root/'android/app/jni/core_polymer_shader_bits.cpp')],cwd=work,check=True)
    subprocess.run([str(work/'test.exe')],cwd=work,check=True)
