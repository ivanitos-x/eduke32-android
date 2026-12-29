"""Replay five Classic palette clients, no writes into the packaged build."""
import json,re,struct,subprocess,sys,tempfile,hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]).resolve()
code=sys.argv[2] if len(sys.argv)>2 else '307'
config=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a'
rows=json.loads((config/'compile_commands.json').read_text())
ninja=base/'android/build/shade-sdk/cmake/3.22.1/bin/ninja.exe'
clients={g:next(r for r in rows if r['file'].endswith('glsurface.cpp') and f'-D{g}_EXPORTS' in r['command']) for g in ('main','voidsw','nblood')}
core_row=next(r for r in rows if r['file'].endswith('core_script_preparse.cpp'))
llvm=Path(core_row['command'].split(' --target=')[0]).parent
active=base/'android/app/build/intermediates/cxx/Debug/431k4g16/obj/arm64-v8a'
old_build=Path('D:/IVAN/Programming/CODEX Projects/EDuke32-Android')
arch=old_build/'android/app/.cxx/Debug/c02qwy6a/arm64-v8a'
archive_rows=json.loads((arch/'compile_commands.json').read_text())
archive_row=next(r for r in archive_rows if r['file'].endswith('glsurface.cpp') and '-Dmain_EXPORTS' in r['command'])
api='EDukeInitializePaletteGL'
legacy_dir=base/f'android/build/core-{code}-combined-legacy'
if not legacy_dir.exists():legacy_dir=base/f'android/build/core-{code}-legacy'
watched=[active/f'lib{g}.so' for g in ('main','voidsw','nblood','eduke_core','SDL2')]+[legacy_dir/f'lib{g}.so' for g in ('redneck','exhumed')]
def fingerprint(p):return hashlib.sha256(p.read_bytes()).hexdigest()
snapshot={p:fingerprint(p) for p in watched}
print('Pinned input native hashes', {p.name:d for p,d in snapshot.items()},flush=True)
def run(tool,*args):
    return subprocess.check_output([str(llvm/tool),*map(str,args)],text=True)
def symbols(p,kind,dyn=False):
    return {l.split()[-1].split('@')[0] for l in run('llvm-nm.exe',*(['-D'] if dyn else []),kind,'--extern-only',p).splitlines() if l.split()}
def needed(lib):
    return set(re.findall(r'NEEDED.*?\[([^]]+)\]',run('llvm-readelf.exe','--dynamic',lib)))
def sections(path):
    b=path.read_bytes();off=struct.unpack_from('<Q',b,40)[0];es,num,idx=struct.unpack_from('<HHH',b,58)
    sh=[struct.unpack_from('<IIQQQQIIQQ',b,off+i*es) for i in range(num)]
    n=sh[idx];names=b[n[4]:n[4]+n[5]]
    return {names[v[0]:names.index(b'\0',v[0])].decode():b[v[4]:v[4]+v[5]] for v in sh if v[1]!=8}
def text(path):
    return {k:v for k,v in sections(path).items() if k.startswith('.text.')}
def reloc(p,k):
    chunk=run('llvm-objdump.exe','--reloc',p)
    marker=f'RELOCATION RECORDS FOR [{k}]:'
    return chunk.split(marker,1)[1].split('RELOCATION RECORDS FOR',1)[0].strip() if marker in chunk else ''
def check_obj(before,after):
    assert symbols(before,'--defined-only')==symbols(after,'--defined-only')
    assert api in symbols(after,'--undefined-only')
    old,new=text(before),text(after)
    for k in old:
        if any(n in k for n in ('glsurface_blitBuffer','glsurface_destroy','SW_ForgetLostPaletteGL','glsurface_setPalette','BindPaletteVertices','glsurface_getBuffer','glsurface_androidReady','glsurface_refresh')):
            assert old[k]==new[k],(k,'machine code')
            assert reloc(before,k)==reloc(after,k),(k,'relocations')
    a,b=sum(map(len,old.values())),sum(map(len,new.values()))
    print('Cold setup size',a,b,'reduction',a-b,'hot blit/destroy/state exact code+relocations',flush=True)
    return a-b
def replay(rec,src,out,extra=''):
    prefix,sep,_=rec['command'].rpartition(' -o ')
    assert sep
    subprocess.run(prefix+extra+f' -o "{out}" -c "{src}"',cwd=rec['directory'],check=True)
def link_command(target):
    row,=json.loads(subprocess.check_output([str(ninja),'-t','compdb','-x',f'CXX_SHARED_LIBRARY_LINKER__{target}_Debug'],cwd=config,text=True))
    return row['command'].split(' && ')[1]
def out(cmd,path):
    cmd,n=re.subn(r'(?<= -o )[^ ]+',lambda _:f'"{path.as_posix()}"',cmd,count=1)
    assert n==1
    return cmd
def replace(cmd,pattern,path):
    cmd,n=re.subn(pattern,lambda _:f'"{path.as_posix()}"',cmd)
    assert n==1,(pattern,n)
    return cmd
def verify(g,result,old):
    assert symbols(result,'--defined-only',True)==symbols(old,'--defined-only',True),g
    assert needed(result)==needed(old),g
    assert api in symbols(result,'--undefined-only',True)
    assert api in run('llvm-readelf.exe','--relocations','--wide',result)
    print('PASS complete native ELF link',g,'same public exports/dependencies; cold init imported',flush=True)
with tempfile.TemporaryDirectory(prefix='palette-native-',dir=root/'android/build') as folder:
    stage=Path(folder)
    include=root/'source/build/include'
    extra=f' -idirafter"{include}"'
    enabled=' -DEDUKE_SHARED_PALETTE_SURFACE_INIT=1'
    changed={}
    # The compiler rows can point to this same integrated checkout. Pin the
    # original include instead of silently compiling candidate code as both sides.
    baseline_inc=stage/'original-glsurface_android.inc'
    baseline_inc.write_bytes(subprocess.check_output(['git','show','d05f83ab66733764bae2639049ed53c57674ac0d:source/build/src/glsurface_android.inc'],cwd=root))
    for g,row in clients.items():
        before,after=stage/(g+'-before.o'),stage/(g+'-after.o')
        input_inc=Path(row['file']).parent/'glsurface_android.inc'
        baseline_overlay=stage/(g+'-before.json')
        baseline_overlay.write_text(json.dumps({'version':0,'use-external-names':False,'roots':[
            {'type':'file','name':input_inc.as_posix(),'external-contents':baseline_inc.as_posix()}
        ]}))
        replay(row,Path(row['file']),before,extra+f' -ivfsoverlay "{baseline_overlay}"')
        replay(row,root/'source/build/src/glsurface.cpp',after,extra+enabled)
        print(g,flush=True);changed[g]=check_obj(before,after)
    # Pinned archived compiler input and legacy object; diff only SW-only guard
    # between archived include and current source, so baseline replay is exact.
    arch_before,arch_after=stage/'legacy-before.o',stage/'legacy-after.o'
    original=Path(archive_row['file'])
    original_inc=original.parent/'glsurface_android.inc'
    overlay=stage/'legacy-overlay.json'
    overlay.write_text(json.dumps({'version':0,'use-external-names':False,'roots':[
        {'type':'file','name':original_inc.as_posix(),'external-contents':(root/'source/build/src/glsurface_android.inc').as_posix()}
    ]}))
    replay(archive_row,original,arch_before)
    replay(archive_row,original,arch_after,extra+enabled+f' -ivfsoverlay "{overlay}"')
    print('legacy',flush=True);legacy_reduction=check_obj(arch_before,arch_after)
    provider=stage/'provider.o'
    replay(core_row,root/'android/app/jni/core_palette_surface_init.cpp',provider,extra)
    assert symbols(provider,'--defined-only')=={api}
    assert not any(v for k,v in sections(provider).items() if k.startswith(('.data','.bss')))
    undefined=symbols(provider,'--undefined-only')
    assert not any(n.startswith('glad_') or n in ('malloc','calloc','realloc','free','g_sm_heap') for n in undefined),undefined
    provider_size=sum(map(len,text(provider).values()))
    print('Provider .text',provider_size,'net 5-client text reduction',sum(changed.values())+2*legacy_reduction-provider_size,flush=True)
    new_core=stage/'libeduke_core.so'
    subprocess.run(out(link_command('eduke_core'),new_core)+f' "{provider.as_posix()}"',cwd=config,check=True)
    assert symbols(new_core,'--defined-only',True)==symbols(active/'libeduke_core.so','--defined-only',True)|{api}
    assert needed(new_core)==needed(active/'libeduke_core.so')
    for g in clients:
        cmd=replace(link_command(g),r'(?<!\S)\S*glsurface\.cpp\.o(?=\s)',stage/(g+'-after.o'))
        cmd=replace(cmd,r'(?<!\S)\S*libeduke_core\.so(?=\s)',new_core)
        result=stage/f'lib{g}.so'
        subprocess.run(out(cmd,result),cwd=config,check=True)
        verify(g,result,active/result.name)
    for g in ('redneck','exhumed'):
        tokens=(legacy_dir/f'{g}-{code}.rsp').read_text().splitlines()
        old,=[t for t in tokens if t.endswith('glsurface.cpp.o"')]
        lib,=[t for t in tokens if t.endswith('libeduke_core.so"')]
        original_obj=Path(old.strip('"'))
        assert text(arch_before)==text(original_obj),'pinned legacy replay differs'
        response=stage/f'{g}.rsp'
        response.write_text('\n'.join('"'+arch_after.as_posix()+'"' if t==old else '"'+new_core.as_posix()+'"' if t==lib else t for t in tokens)+'\n')
        result=stage/f'lib{g}.so'
        subprocess.run([str(llvm/'clang++.exe'),'--target=aarch64-none-linux-android24','@'+str(response),'-Wl,-soname,'+result.name,'-o',str(result)],cwd=stage,check=True)
        verify(g,result,legacy_dir/result.name)


assert all(fingerprint(p)==d for p,d in snapshot.items()), 'main native input changed during isolated replay'
print('PASS exact source native inputs unchanged during isolated proof')
