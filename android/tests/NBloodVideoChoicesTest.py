"""Test actual NB native GL bind/apply and shared menu callbacks with synthetic texture/state spies."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]; generated=Path(sys.argv[1]).read_text(); common=(Path(sys.argv[2]) if len(sys.argv)>2 else root/'source/build/src/polymost.cpp').read_text()
def select(s):
 a=s.index('void bind_2d_texture(');b=s.index('void gltexapplyprops(',a);c=s.index('\n}\n',b)+2;return s[a:c]
assert select(generated)==select(common), 'NB generated bind/apply differs from current common Build Android policy'
with tempfile.TemporaryDirectory(dir=Path.cwd(),prefix='nb-video-') as d:
 p=Path(d);(p/'apply.inc').write_text(select(generated));s=(root/'android/app/jni/nblood_video_choices.inc').read_text();s=s.replace('#include "../../../source/build/include/android_menu_video_settings.h"','').replace('#include "../../../source/build/include/android_nblood_video_choices.h"','#include "android_nblood_video_choices.h"');(p/'choices.inc').write_text(s)
 exe=p/'test.exe';subprocess.run(['cl','/nologo','/std:c++17','/EHsc','/O2','/I'+str(root/'source/build/include'),'/I'+d,str(Path(__file__).with_suffix('.cpp')),'/Fe:'+str(exe)],cwd=p,check=True);subprocess.run([str(exe)],check=True)
