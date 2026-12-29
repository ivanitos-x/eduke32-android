"""Replay five CPU texture preparation clients, no writes into the packaged build."""
import json,re,struct,subprocess,sys,tempfile,hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]).resolve()
code=sys.argv[2] if len(sys.argv)>2 else '307'
config=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a'
rows=json.loads((config/'compile_commands.json').read_text())
ninja=base/'android/build/shade-sdk/cmake/3.22.1/bin/ninja.exe'
clients={(g,u):next(r for r in rows if r['file'].endswith(u) and f'-D{g}_EXPORTS' in r['command'])
         for g in ('main','voidsw','nblood') for u in ('polymost.cpp','tiles.cpp')}
core_row=next(r for r in rows if r['file'].endswith('core_script_preparse.cpp'))
llvm=Path(core_row['command'].split(' --target=')[0].strip('"')).parent
active=base/'android/app/build/intermediates/cxx/Debug/431k4g16/obj/arm64-v8a'
apis={'EDukeTextureFixTransparency','EDukeTextureConvertArtRGB','EDukeTexturePrepareReplacement'}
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
def check_obj(before,after,original,modified,unit):
    from difflib import SequenceMatcher
    assert symbols(before,'--defined-only')==symbols(after,'--defined-only')
    expected={'EDukeTextureConvertArtRGB'} if unit=='tiles.cpp' else apis-{'EDukeTextureConvertArtRGB'}
    assert expected <= symbols(after,'--undefined-only')
    old,new=text(before),text(after)
    cold=('fixtransparency','gloadtile_hi','gloadtile_art','uploadtexture') if unit=='polymost.cpp' else ('artConvertRGB',)
    old_hot={k:v for k,v in old.items() if not any(n in k for n in cold)}
    new_hot={k:v for k,v in new.items() if not any(n in k for n in cold)}
    assert set(old_hot)==set(new_hot),(set(old_hot)^set(new_hot))
    lines={a+i+1:b+i+1 for a,b,n in SequenceMatcher(None,original.splitlines(),modified.splitlines(),autojunk=False).get_matching_blocks() for i in range(n)}
    diagnostics=0
    for k,v in old_hot.items():
        w=new_hot[k]
        assert len(v)==len(w),(k,'length')
        for i in range(0,len(v),4):
            x,y=struct.unpack_from('<I',v,i)[0],struct.unpack_from('<I',w,i)[0]
            if x==y:continue
            a,b=(x>>5)&0xffff,(y>>5)&0xffff
            assert not ((x^y)&~0x1fffe0) and x&0x7f800000==0x52800000 and lines.get(a)==b,(k,i,hex(x),hex(y),a,b,lines.get(a))
            diagnostics+=1
    oldsize=sum(map(len,old.values()));newsize=sum(map(len,new.values()))
    print('PASS non-CPU-prep code identical except',diagnostics,'source-line MOV; text',oldsize,newsize,'delta',newsize-oldsize,flush=True)
    return newsize-oldsize
def replay(rec,src,out,extra='',lead=''):
    prefix,sep,_=rec['command'].rpartition(' -o ')
    assert sep
    if lead: prefix=prefix.replace(' --target=',lead+' --target=',1)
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
    assert apis <= symbols(result,'--undefined-only',True)
    assert all(api in run('llvm-readelf.exe','--relocations','--wide',result) for api in apis)
    print('PASS complete native ELF link',g,'same public exports/dependencies; bulk CPU texture preparation imported',flush=True)


from TexturePrepNBloodGeneratorTest import generate
def section_size(p,k):
    return sum(len(v) for name,v in sections(p).items() if name.startswith(k))
legacy_root=Path('D:/IVAN/Programming/CODEX Projects/EDuke32-Android')
archive242=legacy_root/'android/build/art-expand-242-final'
archive3bca=Path(r'C:\Users\RYZEN-PC\.codex\worktrees\3bca\EDuke32-Android')
archive_config=archive3bca/'android/app/.cxx/Debug/c02qwy6a/arm64-v8a'
legacy_config=legacy_root/'android/app/.cxx/Debug/c02qwy6a/arm64-v8a'
nblood_root=legacy_root/'android/build/repro168/nblood/source'
def archived_row(cfg,unit):
    return next(r for r in json.loads((cfg/'compile_commands.json').read_text()) if r['file'].endswith(unit) and '-Dmain_EXPORTS' in r['command'])
def original_object(row):
    return Path(row['directory'])/re.search(r' -o (.*?) -c ',row['command']).group(1).strip('"')
# Reuse exact original caller blocks, not the rest of a newer renderer.
from difflib import SequenceMatcher
def patch_archive(orig,unit):
    current=subprocess.check_output(['git','show','cece96b4391ded5f2e91a3a4f9f64786983e80f6:source/build/src/'+unit],cwd=root).decode()
    changed=(root/'source/build/src'/unit).read_text()
    if unit=='tiles.cpp':
        start='void artConvertRGB('
        a=current.index(start);b=current.index('\n}',a)+2
        old=current[a:b]
        a=changed.index(start,changed.index('#if defined(__ANDROID__) && defined(EDUKE_SHARED_TEXTURE_PREP)'))
        b=changed.index('\n}',a)+2
        new=changed[a:b]
    else:
        a=current.index('static void fixtransparency(');b=current.index('\n}',a)+2
        old=current[a:b]
        a=changed.index('static void fixtransparency(');b=changed.index('\n}',a)+2
        new=changed[a:b]
    assert orig.count(old)==1
    orig=orig.replace(old,new)
    if unit=='polymost.cpp':
        start='            if ((!(dameth & DAMETH_CLAMPED)) || facen) //Duplicate texture pixels'
        a=current.index(start);b=current.index('            // end CODEDUP',a)
        old=current[a:b].rstrip()
        a=changed.index('            EDukeTexturePrepareReplacement(');b=changed.index('\n#else',a)
        new=changed[a:b]
        assert orig.count(old)==1
        orig=orig.replace(old,new)
    return '#include "'+(root/'source/build/include/android_texture_prep.h').as_posix()+'"\n'+orig
with tempfile.TemporaryDirectory(prefix='texture-prep-native-',dir=root/'android/build') as folder:
    stage=Path(folder)
    include=root/'source/build/include'
    extra=f' -idirafter"{include}"'
    enabled=' -DEDUKE_SHARED_TEXTURE_PREP=1'
    generated=generate(base,nblood_root,stage)
    changed={}; baseline_objects={}
    for (g,unit),row in clients.items():
        after=stage/(g+'-'+unit+'.o')
        src=Path(row['file']);before=original_object(row)
        assert before.is_file()
        baseline_objects[g,unit]=before
        source=generated[unit] if g=='nblood' else root/'source/build/src'/unit
        if g=='nblood' and unit=='tiles.cpp':
            # Match production generated NBlood tiles TU's quote search order.
            replay(row,source,after,extra+f' -iquote"{nblood_root/"build/src"}"')
        else:
            overlay=stage/'source-overlay.json'
            overlay.write_text(json.dumps({'version':0,'roots':[{'type':'file','name':src.as_posix(),'external-contents':source.as_posix(),'use-external-name':False}]}))
            replay(row,src,after,extra+enabled+f' -ivfsoverlay "{overlay}"')
        original=src.read_text() if g=='nblood' else subprocess.check_output(['git','show','cece96b4391ded5f2e91a3a4f9f64786983e80f6:source/build/src/'+unit],cwd=root).decode()
        print(g,unit,flush=True);check_obj(before,after,original,source.read_text(),unit)
        changed[g,unit]=after
    legacy_changed={}
    for unit,src,row,prior,lead in (
            ('polymost.cpp',archive242/'source/build/src/polymost.cpp',archived_row(archive_config,'polymost.cpp'),
             archive242/'android/build/runtime-242/main.o',f' -I"{archive242/"source/build/include"}"'),
            ('tiles.cpp',Path(archived_row(legacy_config,'tiles.cpp')['file']),archived_row(legacy_config,'tiles.cpp'),
             original_object(archived_row(legacy_config,'tiles.cpp')),'')):
        baseline=stage/('legacy-'+unit+'-before.o')
        replay(row,src,baseline,lead=lead)
        assert text(baseline)==text(prior),(unit,'legacy pin baseline differs')
        patch=stage/('legacy-'+unit);patch.write_text(patch_archive(src.read_text(),unit))
        overlay=stage/'legacy-overlay.json'
        overlay.write_text(json.dumps({'version':0,'roots':[{'type':'file','name':src.as_posix(),'external-contents':patch.as_posix(),'use-external-name':False}]}))
        after=stage/('legacy-'+unit+'.o')
        replay(row,src,after,extra+f' -ivfsoverlay "{overlay}"',lead=lead)
        print('legacy',unit,flush=True);check_obj(baseline,after,src.read_text(),patch.read_text(),unit)
        legacy_changed[unit]=(prior,after)
    provider=stage/'provider.o'
    replay(core_row,root/'android/app/jni/core_texture_prep.cpp',provider,extra)
    assert symbols(provider,'--defined-only')==apis
    undefined=symbols(provider,'--undefined-only')
    assert not any('glad' in n or 'glinfo' in n or 'palette' in n for n in undefined),undefined
    new_core=stage/'libeduke_core.so'
    subprocess.run(out(link_command('eduke_core'),new_core)+f' "{provider.as_posix()}"',cwd=config,check=True)
    assert symbols(new_core,'--defined-only',True)==symbols(active/'libeduke_core.so','--defined-only',True)|apis
    assert needed(new_core)==needed(active/'libeduke_core.so')
    baseline={g:active/f'lib{g}.so' for g in ('main','voidsw','nblood')}
    baseline.update({g:legacy_dir/f'lib{g}-full.so' for g in ('redneck','exhumed')})
    results={}
    for g in ('main','voidsw','nblood'):
        cmd=link_command(g)
        for unit in ('polymost.cpp','tiles.cpp'):
            cmd=replace(cmd,rf'(?<!\S)\S*{re.escape(unit)}\.o(?=\s)',changed[g,unit])
        cmd=replace(cmd,r'(?<!\S)\S*libeduke_core\.so(?=\s)',new_core)
        result=stage/f'lib{g}.so'
        subprocess.run(out(cmd,result),cwd=config,check=True)
        verify(g,result,baseline[g]);results[g]=result
    for g in ('redneck','exhumed'):
        tokens=(legacy_dir/f'{g}-{code}.rsp').read_text().splitlines()
        for unit,(prior,after) in legacy_changed.items():
            old,=[t for t in tokens if Path(t.strip('"')).resolve()==prior.resolve()]
            tokens=[f'"{after.as_posix()}"' if t==old else t for t in tokens]
        lib,=[t for t in tokens if t.endswith('libeduke_core.so"')]
        response=stage/f'{g}.rsp'
        response.write_text('\n'.join('"'+new_core.as_posix()+'"' if t==lib else t for t in tokens)+'\n')
        result=stage/f'lib{g}.so'
        subprocess.run([str(llvm/'clang++.exe'),'--target=aarch64-none-linux-android24','@'+str(response),'-Wl,-soname,'+result.name,'-o',str(result)],cwd=stage,check=True)
        verify(g,result,baseline[g]);results[g]=result
    net=0
    for k in ('.rodata','.data.rel.ro','.text'):
        core_delta=section_size(new_core,k)-section_size(active/'libeduke_core.so',k)
        delta={g:section_size(results[g],k)-section_size(baseline[g],k) for g in results}
        amount=sum(delta.values())+core_delta;net+=amount
        print('Native linked delta',k,delta,'core',core_delta,'net',amount,flush=True)
    assert net <= -2048,('negligible net native reduction',net)
    keep=next((Path(x.split('=',1)[1]) for x in sys.argv if x.startswith('--stage-legacy=')),None)
    if keep is not None:
        assert all(fingerprint(p)==d for p,d in snapshot.items()),'active native inputs changed'
        keep.mkdir(parents=True,exist_ok=False)
        for unit,(_,after) in legacy_changed.items():
            dest=keep/(unit+'.o');dest.write_bytes(after.read_bytes())
            print('Pinned legacy object',unit,fingerprint(dest),flush=True)
assert all(fingerprint(p)==d for p,d in snapshot.items()),'active native inputs changed'
print('PASS all five actual native inputs unchanged')
