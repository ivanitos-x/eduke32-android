"""Replay existing Android compile commands without editing the baseline build."""
import json,re,subprocess,sys,tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]); commands=Path(sys.argv[2]); data=json.loads(commands.read_text())
source=root/'source/build/src/pngwrite.cpp'; core=root/'android/app/jni/core_png_writer.cpp'
clients={target:next(x for x in data if x['file'].endswith('pngwrite.cpp') and f'-D{target}_EXPORTS' in x['command']) for target in ('main','voidsw','nblood')}
core_template=next(x for x in data if x['file'].endswith('core_md3_geometry.cpp') and '-Deduke_core_EXPORTS' in x['command'])
llvm=Path(core_template['command'].split(' --target=')[0]).parent
assert llvm.is_dir()

def replay(rec,src,out,extra=''):
    prefix,sep,_=rec['command'].rpartition(' -o ');assert sep
    subprocess.run(prefix+extra+f' -o "{out}" -c "{src}"', cwd=rec['directory'],check=True)

def run(tool,*args):return subprocess.check_output([str(llvm/tool),*map(str,args)],text=True)

def text_bytes(p):return sum(int(m.group(1)) for line in run('llvm-size.exe','-A',p).splitlines() if (m:=re.match(r'^\.text\S*\s+(\d+)\s+',line)))
with tempfile.TemporaryDirectory() as td:
    t=Path(td); sz={}; api={'AndroidPngWriter_SetPal','AndroidPngWriter_SetText','AndroidPngWriter_Write'}
    for target,c in clients.items():
        old=t/(target+'-old.o');new=t/(target+'-new.o'); replay(c,c['file'],old);replay(c,source,new,' -DEDUKE_SHARED_PNG_WRITER=1 -idirafter"'+str(root/'source/build/include')+'"')
        defined=run('llvm-nm.exe','--defined-only','--print-size',new);undefined=run('llvm-nm.exe','--undefined-only',new)
        assert all(x in undefined for x in api) and all(x in defined for x in ('png_set_pal','png_set_text','png_write')) and re.search(r'\b[Bb] png$',defined,re.M)
        olddefs={l.split()[-1] for l in run('llvm-nm.exe','--defined-only','--extern-only',old).splitlines() if l.split()};newdefs={l.split()[-1] for l in run('llvm-nm.exe','--defined-only','--extern-only',new).splitlines() if l.split()};assert olddefs==newdefs,target;sz[target]=(text_bytes(old),text_bytes(new));print('PASS',target,'object text',sz[target])
    o=t/'core.o';replay(core_template,core,o,' -I"'+str(root/'source/build/include')+'"'); defined=run('llvm-nm.exe','--defined-only',o); assert all(x in defined for x in api) and not re.search(r'\b[BbDd] png$',defined,re.M)
    assert not re.search(r'^[0-9a-f]+ [bBdD] ',defined,re.M),defined
    assert not re.search(r'\b(?:_xmalloc|_xcalloc|_xrealloc|_xfree|fwrite|Bcrc32|mz_compress)\b',run('llvm-nm.exe','--undefined-only',o));size=text_bytes(o);print('PASS core owner-free text',size)
    for target in ('redneck','exhumed'):
        rsp=(base/'android/build/core-306-legacy'/f'{target}-306.rsp').read_text();assert rsp.count('pngwrite.cpp.o')==1;print('PASS legacy provenance',target,'requires one main pngwrite.cpp.o substitution')
    print('Object text estimate saved',3*(sz['main'][0]-sz['main'][1])+(sz['voidsw'][0]-sz['voidsw'][1])+(sz['nblood'][0]-sz['nblood'][1])-size,'bytes; not APK savings')

    # Real CMake link and both archived adapter response files; all outputs temporary.
    ninja=base/'android/build/shade-sdk/cmake/3.22.1/bin/ninja.exe'
    cfg=commands.parent
    def link_command(target):
        row,=json.loads(subprocess.check_output([str(ninja),'-t','compdb','-x',f'CXX_SHARED_LIBRARY_LINKER__{target}_Debug'],cwd=cfg,text=True));line=row['command']
        assert ' && ' in line
        return line.split(' && ')[1]
    def out_replace(cmd,out):
        cmd,n=re.subn(r'(?<= -o )[^ ]+', '"'+str(out).replace('\\','/')+'"',cmd,count=1);assert n==1;return cmd
    def execute(cmd):subprocess.run(cmd,cwd=cfg,check=True)
    def symbols(lib,kind):return {l.split()[-1].split('@')[0] for l in run('llvm-nm.exe','-D',kind,'--extern-only',lib).splitlines() if l.split()}
    def needed(lib):return set(re.findall(r'NEEDED.*?\[([^]]+)\]',run('llvm-readelf.exe','--dynamic',lib)))
    new_core=t/'libeduke_core.so'
    cmd=out_replace(link_command('eduke_core'),new_core)+' "'+str(o)+'"';execute(cmd)
    before_core=base/'android/build/core-306-elf/libeduke_core.so'
    assert api <= symbols(new_core,'--defined-only') and needed(new_core)==needed(before_core)
    # Check all client ABI surfaces against their 306 baseline; link new core path.
    def verify(target,new):
        old=base/'android/build/core-306-elf'/f'lib{target}.so'
        assert symbols(new,'--defined-only')==symbols(old,'--defined-only'),target
        assert needed(new)==needed(old),target
        assert api <= symbols(new,'--undefined-only'),target
        rel=run('llvm-readelf.exe','--relocations','--wide',new);assert all(x in rel for x in api),target
        print('PASS actual link',target,'public ABI and three shared PNG writer relocations')
    for target in ('main','voidsw','nblood'):
        cmd=link_command(target)
        cmd,n=re.subn(r'(?<!\S)\S*pngwrite\.cpp\.o(?=\s)',lambda m:'"'+str(t/(target+'-new.o'))+'"',cmd);assert n==1,(target,n)
        cmd,n=re.subn(r'(?<!\S)\S*libeduke_core\.so(?=\s)',lambda m:'"'+str(new_core)+'"',cmd);assert n==1,(target,n)
        result=t/f'lib{target}.so';execute(out_replace(cmd,result));verify(target,result)
    for target in ('redneck','exhumed'):
        tokens=(base/'android/build/core-306-legacy'/f'{target}-306.rsp').read_text().splitlines()
        pngunit,=[x for x in tokens if x.endswith('pngwrite.cpp.o"')];lib,=[x for x in tokens if x.endswith('libeduke_core.so"')]
        old=Path(pngunit.strip('"')); assert 'png_write' in run('llvm-nm.exe','--defined-only',old),target
        response=t/f'{target}.rsp';response.write_text('\n'.join('"'+(t/'main-new.o').as_posix()+'"' if x==pngunit else '"'+new_core.as_posix()+'"' if x==lib else x for x in tokens)+'\n')
        result=t/f'lib{target}.so';subprocess.run([str(llvm/'clang++.exe'),'--target=aarch64-none-linux-android24','@'+str(response),'-Wl,-soname,'+result.name,'-o',str(result)],cwd=t,check=True);verify(target,result)
