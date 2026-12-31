"""Replay exact pinned ART metadata generator from immutable NBlood source."""
from pathlib import Path
import sys,subprocess,tempfile
root=Path(__file__).resolve().parents[2];base=Path(sys.argv[1]).resolve();blood=Path(sys.argv[2]).resolve()
cmake=base/'android/build/shade-sdk/cmake/3.22.1/bin/cmake.exe'
s=(root/'android/app/jni/nblood.cmake').read_text();a=s.index('function(texture_prep_replace');b=s.index('set(blood_tiles_generated',a);section=s[a:b]
with tempfile.TemporaryDirectory(dir=Path.cwd(),prefix='art-meta-') as name:
 d=Path(name);script=d/'test.cmake';out=d/'tiles.cpp'
 script.write_text(f'''file(READ "{(blood/'build/src/tiles.cpp').as_posix()}" blood_tiles_text)
string(REPLACE "\\r\\n" "\\n" blood_tiles_text "${{blood_tiles_text}}")
{section}
file(WRITE "{out.as_posix()}" "${{blood_tiles_text}}")
''')
 subprocess.run([str(cmake),'-P',str(script)],check=True);v=out.read_text()
 assert v.count('AndroidArtDecodeHeader(')==v.count('AndroidArtDecodeAnimation(')==1
 assert v.count('EDukeTextureConvertArtRGB(')==1 and 'thispicanm->extra = value.extra;' in v
 print('PASS exact pristine NBlood ART generator: header/animation/previous RGB routes each once, Blood extra preserved')
