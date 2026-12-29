"""Validate immutable shader streams against the five linked Debug 307 ELF oracles."""
from pathlib import Path
import hashlib, subprocess, tempfile
root=Path(__file__).resolve().parents[2]
src=(root/'source/build/src/polymer.cpp').read_text()
compile_body=src.split('static _prprograminfo *polymer_compileprogram(int32_t programbits)\n{',1)[1]
loops=[]
for typ in ('vert','frag'):
    start=compile_body.index('    enabledbits = i = 0;',compile_body.index(f'{typ} = glCreateShader'))
    end=compile_body.index(f'    glShaderSource({typ},',start)
    loops.append(compile_body[start:end])
fixture=r'''
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <initializer_list>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#include "polymer_shader_bits.h"
static bool check(const _prprogrambit *prprogrambits, int PR_BIT_COUNT, uint32_t programbits)
{
    int i, enabledbits;
    const char *source[48];
    auto verify=[&](bool fragment) {
        int n=0;
        for(int phase=0;phase<2;++phase)
            for(int slot=0;slot<PR_BIT_COUNT;++slot)
                if(programbits & (1u << slot)) {
                    const auto &p=prprogrambits[slot];
                    const char *expected=fragment?(phase?p.frag_prog:p.frag_def):(phase?p.vert_prog:p.vert_def);
                    if(n>=enabledbits || strcmp(source[n++],expected)) return false;
                }
        return n==enabledbits;
    };
''' + loops[0] + '''
    if(!verify(false)) return false;
''' + loops[1] + '''
    return verify(true);
}
int main(int argc,char**) {
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    bool blood=argc>1;
    auto bits=EDukePolymerShaderBits(blood);
    const int count=blood?24:23;
    uint32_t state=0x1243f790;
    for(int i=0;i<count;++i)
        if(!check(bits,count,1u<<i)) return 1;
    if(!check(bits,count,0) || !check(bits,count,(1u<<count)-1)) return 2;
    for(int i=0;i<65536;++i) {
        state=state*1664525u+1013904223u;
        if(!check(bits,count,state&((1u<<count)-1))) return 3;
    }
    if(EDukePolymerShaderBits(!blood)==bits || EDukePolymerShaderBits(blood)!=bits) return 4;
    for(int i=0;i<count;++i) {
        auto &p=bits[i];
        for(auto str:{p.vert_def,p.vert_prog,p.frag_def,p.frag_prog})
            fwrite(str,1,strlen(str)+1,stdout);
    }
}
'''
oracles=('9ebbdd2b74b0c7b6e0046077bd63c5d4ffde2203fedec0df3b33cc46a08cded1',
         '47bce3f8b71625466ad20c246203f77032b06ebe59baf8d0f96b01707aabb811')
with tempfile.TemporaryDirectory() as folder:
    d=Path(folder); cpp=d/'fixture.cpp'; cpp.write_text(fixture)
    exe=d/'fixture.exe'
    subprocess.run(['cl','/nologo','/std:c++17','/EHsc','/D__ANDROID__',f'/I{root}/source/build/include',
                    str(cpp),str(root/'android/app/jni/core_polymer_shader_bits.cpp'),f'/Fe{exe}'],cwd=d,check=True)
    for blood in (False,True):
        output=subprocess.check_output([exe,*(['blood'] if blood else [])])
        assert hashlib.sha256(output).hexdigest()==oracles[blood],blood
        print('PASS', 'NBlood' if blood else 'normal',len(output),'literal NUL bytes; 65,536 mask selections plus singleton/zero/all')
