"""Run exact CMake replacement helper against pinned NBlood source inputs."""
from pathlib import Path
import sys,subprocess,tempfile
root=Path(__file__).resolve().parents[2]
# Existing generated NBlood source contains other verified patches, including ART expansion.
def generate(base,nblood,d):
    config=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a'
    cmake=base/'android/build/shade-sdk/cmake/3.22.1/bin/cmake.exe'
    s=(root/'android/app/jni/nblood.cmake').read_text()
    a=s.index('function(texture_prep_replace')
    b=s.index('set(blood_tiles_generated',a)
    art=s[a:b]
    a=s.index('    texture_prep_replace(polymost_contents')
    b=s.index('    set(polymost_generated',a)
    poly=s[a:b]
    script=d/'test.cmake'
    script.write_text(f'''set(EDUKE_ROOT "{root.as_posix()}")
file(READ "{(nblood/'build/src/tiles.cpp').as_posix()}" blood_tiles_text)
string(REPLACE "\\r\\n" "\\n" blood_tiles_text "${{blood_tiles_text}}")
{art}
file(READ "{(config/'nblood-polymost.cpp').as_posix()}" polymost_contents)
string(REPLACE "\\r\\n" "\\n" polymost_contents "${{polymost_contents}}")
{poly}
file(WRITE "{(d/'tiles.cpp').as_posix()}" "#include \\"{(root/'source/build/include/android_texture_prep.h').as_posix()}\\"\\n#include \\"{(root/'source/build/include/android_art_metadata.h').as_posix()}\\"\\n${{blood_tiles_text}}")
file(WRITE "{(d/'polymost.cpp').as_posix()}" "${{polymost_contents}}")
''')
    subprocess.run([cmake,'-P',script],check=True)
    a=(d/'tiles.cpp').read_text()
    b=(d/'polymost.cpp').read_text()
    assert a.count('EDukeTextureConvertArtRGB(')==1
    assert a.count('AndroidArtDecodeHeader(')==1 and a.count('AndroidArtDecodeAnimation(')==1
    assert 'thispicanm->extra = value.extra;' in a
    assert b.count('EDukeTextureFixTransparency(')==1
    assert b.count('EDukeTexturePrepareReplacement(')==1
    assert 'AndroidTexture_expandArt(' in b and 'AndroidTexture_mipRGBA8(' in b
    print("PASS pinned NBlood CMake generator, three CPU paths each once; existing shared ART/mip intact")
    return {'tiles.cpp':d/'tiles.cpp','polymost.cpp':d/'polymost.cpp'}

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as folder:
        generate(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve(),Path(folder))
