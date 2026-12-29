"""Isolated Android lexer compile/relink audit against existing pinned build inputs."""
from pathlib import Path
import json,re,subprocess,sys,tempfile,hashlib
root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]).resolve()
config=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a'
rows=json.loads((config/'compile_commands.json').read_text())
client_rows={g:next(r for r in rows if r['file'].endswith('scriptfile.cpp') and f'-D{g}_EXPORTS' in r['command']) for g in ('main','voidsw','nblood')}
core_row=next(r for r in rows if r['file'].endswith('core_script_preparse.cpp'))
llvm=Path(core_row['command'].split(' --target=')[0]).parent
ninja=base/'android/build/shade-sdk/cmake/3.22.1/bin/ninja.exe'
api={'EDukeScriptGetToken','EDukeScriptEof','EDukeScriptGetLine','EDukeScriptGetString','EDukeScriptGetNumber','EDukeScriptGetDouble','EDukeScriptGetSymbol','EDukeScriptGetBraces'}
def run(tool,*args):
    return subprocess.check_output([str(llvm/tool),*map(str,args)],text=True)
def symbols(p,kind,dyn=False):
    return {l.split()[-1].split('@')[0] for l in run('llvm-nm.exe',*(['-D'] if dyn else []),kind,'--extern-only',p).splitlines() if l.split()}
def needed(lib):
    return set(re.findall(r'NEEDED.*?\[([^]]+)\]',run('llvm-readelf.exe','--dynamic',lib)))
def textsize(obj):
    return sum(int(m[1],16) for m in re.finditer(r'^[0-9a-f]+ ([0-9a-f]+) [Tt] ',run('llvm-nm.exe','--defined-only','--print-size',obj),re.M))
def replay(rec,src,out,extra):
    prefix,sep,_=rec['command'].rpartition(' -o ')
    assert sep
    subprocess.run(prefix+extra+f' -o "{out}" -c "{src}"',cwd=rec['directory'],check=True)
def link_command(target):
    row,=json.loads(subprocess.check_output([str(ninja),'-t','compdb','-x',f'CXX_SHARED_LIBRARY_LINKER__{target}_Debug'],cwd=config,text=True))
    return row['command'].split(' && ')[1]
def output(cmd,path):
    cmd,n=re.subn(r'(?<= -o )[^ ]+',lambda _:f'"{path.as_posix()}"',cmd,count=1)
    assert n==1
    return cmd
def replace(cmd,pattern,path):
    cmd,n=re.subn(pattern,lambda _:f'"{path.as_posix()}"',cmd)
    assert n==1,(pattern,n)
    return cmd
def execute(cmd):
    subprocess.run(cmd,cwd=config,check=True)
def verify(target,new,baseline):
    assert symbols(new,'--defined-only',True)==symbols(baseline,'--defined-only',True),target
    assert needed(new)==needed(baseline),target
    assert api<=symbols(new,'--undefined-only',True),target
    rel=run('llvm-readelf.exe','--relocations','--wide',new)
    assert all(x in rel for x in api),target
    print('PASS full ELF link',target,'all eight imports/relocations, same ABI and dependencies',flush=True)
with tempfile.TemporaryDirectory(prefix='lexer-native-',dir=root/'android/build') as tmp:
    stage=Path(tmp)
    source=root/'source/build/src/scriptfile.cpp'; include=root/'source/build/include'
    old_src=stage/'reference.cpp'
    old_src.write_bytes(subprocess.check_output(['git','show','5b55da437:source/build/src/scriptfile.cpp'],cwd=root))
    extra=f' -idirafter"{include}"'
    reductions={}
    for g,row in client_rows.items():
        before,after=stage/(g+'-before.o'),stage/(g+'-after.o')
        # NBlood pinned implementation differs solely in preparse; source uses existing shared preparse on both.
        replay(row,old_src,before,extra)
        replay(row,source,after,extra)
        assert symbols(before,'--defined-only')==symbols(after,'--defined-only'),g
        assert api<=symbols(after,'--undefined-only'),g
        reductions[g]=textsize(before)-textsize(after)
        print('PASS',g,'text',textsize(before),'->',textsize(after),'exports preserved',flush=True)
    provider=stage/'provider.o'
    replay(core_row,root/'android/app/jni/core_script_lexer.cpp',provider,extra)
    assert api==symbols(provider,'--defined-only')
    assert not re.search(r'^[0-9a-f]+ [bBdD] ',run('llvm-nm.exe','--defined-only',provider),re.M)
    assert not any(n.startswith(('scriptfile_','_ZN6loguru')) for n in symbols(provider,'--undefined-only'))
    print('Core owner-free text',textsize(provider),'five-engine estimate reduction',3*reductions['main']+reductions['voidsw']+reductions['nblood']-textsize(provider),flush=True)
    # Capture exact link commands before relinking; no main output paths are modified.
    links={g:link_command(g) for g in ('eduke_core','main','voidsw','nblood')}
    new_core=stage/'libeduke_core.so'
    execute(output(links['eduke_core'],new_core)+f' "{provider.as_posix()}"')
    assert api<=symbols(new_core,'--defined-only',True)
    active=base/'android/app/build/intermediates/cxx/Debug/431k4g16/obj/arm64-v8a'
    assert symbols(new_core,'--defined-only',True)==symbols(active/'libeduke_core.so','--defined-only',True)|api
    assert needed(new_core)==needed(active/'libeduke_core.so')
    for g in ('main','voidsw','nblood'):
        cmd=replace(links[g],r'(?<!\S)\S*scriptfile\.cpp\.o(?=\s)',stage/(g+'-after.o'))
        cmd=replace(cmd,r'(?<!\S)\S*libeduke_core\.so(?=\s)',new_core)
        result=stage/f'lib{g}.so'
        execute(output(cmd,result))
        verify(g,result,active/f'lib{g}.so')
    for g in ('redneck','exhumed'):
        tokens=(base/'android/build/core-306-legacy'/f'{g}-306.rsp').read_text().splitlines()
        old,=[t for t in tokens if t.endswith('scriptfile.cpp.o"')]
        lib,=[t for t in tokens if t.endswith('libeduke_core.so"')]
        assert symbols(Path(old.strip('"')),'--defined-only')==symbols(stage/'main-after.o','--defined-only')
        response=stage/f'{g}.rsp';response.write_text('\n'.join('"'+(stage/'main-after.o').as_posix()+'"' if t==old else '"'+new_core.as_posix()+'"' if t==lib else t for t in tokens)+'\n')
        result=stage/f'lib{g}.so'
        subprocess.run([str(llvm/'clang++.exe'),'--target=aarch64-none-linux-android24','@'+str(response),'-Wl,-soname,'+result.name,'-o',str(result)],cwd=stage,check=True)
        verify(g,result,base/'android/build/core-306-elf'/result.name)

