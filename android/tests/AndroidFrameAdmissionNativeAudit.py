"""Replay actual Android SW/Blood compiler and full link plans without main writes."""
from pathlib import Path
import json,re,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]).resolve()
config=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a'
rows=json.loads((config/'compile_commands.json').read_text())
ninja=base/'android/build/shade-sdk/cmake/3.22.1/bin/ninja.exe'
cmake=base/'android/build/shade-sdk/cmake/3.22.1/bin/cmake.exe'
clients={g:next(r for r in rows if r['file'].endswith('sdlayer.cpp') and f'-D{g}_EXPORTS' in r['command']) for g in ('voidsw','nblood')}
llvm=Path(clients['voidsw']['command'].split(' --target=')[0]).parent
active=base/'android/app/build/intermediates/cxx/Debug/431k4g16/obj/arm64-v8a'
def run(tool,*args):
    return subprocess.check_output([str(llvm/tool),*map(str,args)],text=True)
def symbols(p,kind,dyn=False):
    return {l.split()[-1].split('@')[0] for l in run('llvm-nm.exe',*(['-D'] if dyn else []),kind,'--extern-only',p).splitlines() if l.split()}
def needed(lib):
    return set(re.findall(r'NEEDED.*?\[([^]]+)\]',run('llvm-readelf.exe','--dynamic',lib)))
def replay(rec,src,out):
    prefix,sep,_=rec['command'].rpartition(' -o ')
    assert sep
    subprocess.run(prefix+f' -o "{out}" -c "{src}"',cwd=rec['directory'],check=True)
with tempfile.TemporaryDirectory(prefix='shade-native-',dir=root/'android/build') as tmp:
    stage=Path(tmp)
    generated=Path(clients['nblood']['file'])
    patched=stage/'nblood-sdlayer.cpp'
    gen=stage/'generate.cmake'
    gen.write_text('file(READ "'+generated.as_posix()+'" layer_contents)\n'
        'include("'+(root/'android/app/jni/nblood_frame_gate.cmake').as_posix()+'")\n'
        'nblood_guard_frame_admission(layer_contents)\n'
        'file(WRITE "'+patched.as_posix()+'" "${layer_contents}")\n')
    subprocess.run([cmake,'-P',gen],check=True)
    for g,row in clients.items():
        before=stage/(g+'-before.o');after=stage/(g+'-after.o')
        replay(row,Path(row['file']),before)
        replay(row,patched if g=='nblood' else root/'source/build/src/sdlayer.cpp',after)
        assert symbols(before,'--defined-only')==symbols(after,'--defined-only')
        assert 'SDL_AndroidDrawableToken' in symbols(after,'--undefined-only')
        assert 'SDL_AndroidDrawableToken' in run('llvm-objdump.exe','--reloc',after)
        print('PASS actual Android compiler',g,'same exported ABI, token call',flush=True)
        row,=json.loads(subprocess.check_output([str(ninja),'-t','compdb','-x',f'CXX_SHARED_LIBRARY_LINKER__{g}_Debug'],cwd=config,text=True))
        cmd=row['command'].split(' && ')[1]
        cmd,n=re.subn(r'(?<!\S)\S*sdlayer\.cpp\.o(?=\s)',lambda _:f'"{after.as_posix()}"',cmd)
        assert n==1
        result=stage/f'lib{g}.so'
        cmd,n=re.subn(r'(?<= -o )[^ ]+',lambda _:f'"{result.as_posix()}"',cmd,count=1)
        assert n==1
        subprocess.run(cmd,cwd=config,check=True)
        assert symbols(result,'--defined-only',True)==symbols(active/result.name,'--defined-only',True)
        assert needed(result)==needed(active/result.name)
        assert 'SDL_AndroidDrawableToken' in symbols(result,'--undefined-only',True)
        assert 'SDL_AndroidDrawableToken' in run('llvm-readelf.exe','--relocations','--wide',result)
        print('PASS full ELF link',g,'same public ABI and dependencies',flush=True)

