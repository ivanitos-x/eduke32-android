"""Replay five Polymer immutable shader table clients, no writes into the packaged build."""
import json,re,struct,subprocess,sys,tempfile,hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]).resolve()
code=sys.argv[2] if len(sys.argv)>2 else '307'
config=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a'
rows=json.loads((config/'compile_commands.json').read_text())
ninja=base/'android/build/shade-sdk/cmake/3.22.1/bin/ninja.exe'
clients={g:next(r for r in rows if r['file'].endswith('polymer.cpp') and f'-D{g}_EXPORTS' in r['command']) for g in ('main','voidsw','nblood')}
core_row=next(r for r in rows if r['file'].endswith('core_script_preparse.cpp'))
llvm=Path(core_row['command'].split(' --target=')[0].strip('"')).parent
active=base/'android/app/build/intermediates/cxx/Debug/431k4g16/obj/arm64-v8a'
api='EDukePolymerShaderBits'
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
def check_obj(before,after,original,modified):
    from difflib import SequenceMatcher
    assert symbols(before,'--defined-only')==symbols(after,'--defined-only')
    assert api in symbols(after,'--undefined-only')
    old,new=text(before),text(after)
    assert set(old)==set(new)
    lines={a+i+1:b+i+1 for a,b,n in SequenceMatcher(None,original.splitlines(),modified.splitlines(),autojunk=False).get_matching_blocks() for i in range(n)}
    diagnostics=0
    for k,v in old.items():
        if 'polymer_compileprogram' in k: continue
        w=new[k]
        assert len(v)==len(w),(k,'length')
        for i in range(0,len(v),4):
            x,y=struct.unpack_from('<I',v,i)[0],struct.unpack_from('<I',w,i)[0]
            if x==y:continue
            a,b=(x>>5)&0xffff,(y>>5)&0xffff
            assert not ((x^y)&~0x1fffe0) and x&0x7f800000==0x52800000 and lines.get(a)==b,(k,i,hex(x),hex(y),a,b,lines.get(a))
            diagnostics+=1
    print('PASS non-compile code identical except',diagnostics,'exact source-line MOV immediates',flush=True)
    for section in ('.rodata','.data.rel.ro','.text'):
        size=lambda p:sum(len(v) for k,v in sections(p).items() if k.startswith(section))
        print(section,size(before),size(after),'delta',size(after)-size(before),flush=True)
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
    print('PASS complete native ELF link',g,'same public exports/dependencies; immutable shader fragments imported',flush=True)

def slots(path,suffix):
    b=path.read_bytes();off=struct.unpack_from('<Q',b,40)[0];es,n=struct.unpack_from('<HH',b,58)
    ss=[struct.unpack_from('<IIQQQQIIQQ',b,off+i*es) for i in range(n)]
    def locate(v,z=1):
        s=next(s for s in ss if s[2]&2 and s[1]!=8 and s[3]<=v and v+z<=s[3]+s[5])
        return s[4]+v-s[3]
    row,=[l.split() for l in run('llvm-nm.exe','--print-size','--defined-only',path).splitlines() if l.endswith(suffix)]
    v,z=int(row[0],16),int(row[1],16)
    rel={}
    for s in ss:
        if s[1]!=4:continue
        for i in range(s[4],s[4]+s[5],s[9] or 24):
            o,info,a=struct.unpack_from('<QQq',b,i)
            if v<=o<v+z:rel[o]=a
    strings=[]
    for o in range(v,v+z,8):
        ptr=rel.get(o,struct.unpack_from('<Q',b,locate(o,8))[0]);pos=locate(ptr)
        strings.append(b[pos:b.index(b'\0',pos)+1])
    return strings
def section_size(p,k):
    return sum(len(v) for name,v in sections(p).items() if name.startswith(k))
with tempfile.TemporaryDirectory(prefix='polymer-shader-native-',dir=root/'android/build') as folder:
    stage=Path(folder)
    include=root/'source/build/include'
    extra=f' -idirafter"{include}"'
    enabled=' -DEDUKE_SHARED_POLYMER_SHADER_BITS=1'
    old_src=(base/'source/build/src/polymer.cpp').read_text()
    new_src=(root/'source/build/src/polymer.cpp').read_text()
    # Apply precisely the same edits to the actual generated NBlood source, not its upstream renderer.
    generated=Path(clients['nblood']['file']).read_text()
    # Use stable whole regions instead of line-level empty insertions.
    a=old_src.index('// GLES2 has no rectangle samplers.')
    b=old_src.index('\n#ifdef __ANDROID__\n#include "libtess2.h"',a)
    na=new_src.index('// GLES2 has no rectangle samplers.')
    nb=new_src.index('\n#ifdef __ANDROID__\n#include "libtess2.h"',na)
    needle='static const _prprogrambit   prprogrambits[PR_BIT_COUNT] = {'
    x=old_src.index(needle);y=old_src.index('\n};',x)+3
    nx=new_src.index('#if defined(__ANDROID__) && defined(EDUKE_SHARED_POLYMER_SHADER_BITS)',new_src.index('static _prmaterial const *bloodSpriteMaterial'))
    ny=new_src.index('\n#endif\n',new_src.index('#include "polymer_shader_fragments.inc"',nx))+len('\n#endif')
    c=old_src.index('    // --------- VERTEX\n    vert = glCreateShader(GL_VERTEX_SHADER);')
    nc=new_src.index('    // --------- VERTEX\n    vert = glCreateShader(GL_VERTEX_SHADER);')
    begin=new_src.rindex('#if defined(__ANDROID__) && defined(EDUKE_SHARED_POLYMER_SHADER_BITS)',0,nc)
    pairs=((old_src[a:b],new_src[na:nb]),(old_src[x:y],new_src[nx:ny]),(old_src[c:c+65],new_src[begin:nc]+old_src[c:c+65]))
    generated_original=generated
    for original,replacement in pairs:
        assert generated.count(original)==1
        generated=generated.replace(original,replacement)
    gen=stage/'nblood-polymer.cpp';gen.write_text(generated)
    overlay=stage/'headers.json'
    roots=[{'type':'file','name':(base/'source/build/include/polymer.h').as_posix(),'external-contents':(include/'polymer.h').as_posix(),'use-external-name':False}]
    roots+=json.loads((config/'nblood-polymer-headers.json').read_text())['roots']
    roots[-1]['external-contents']=(include/'polymer.h').as_posix()
    changed={}
    baseline_objects={}
    for g,row in clients.items():
        after=stage/(g+'-after.o')
        src=Path(row['file'])
        old_obj=re.search(r' -o (.*?) -c ',row['command']).group(1).strip('"')
        before=Path(row['directory'])/old_obj
        assert before.is_file()
        baseline_objects[g]=before
        source=gen if g=='nblood' else root/'source/build/src/polymer.cpp'
        source_roots=roots+[{'type':'file','name':src.as_posix(),'external-contents':source.as_posix(),'use-external-name':False}]
        overlay.write_text(json.dumps({'version':0,'roots':source_roots}))
        replay(row,src,after,extra+enabled+f' -ivfsoverlay "{overlay}"')
        print(g,flush=True);check_obj(before,after,generated_original if g=='nblood' else old_src,generated if g=='nblood' else new_src);changed[g]=after
    provider=stage/'provider.o'
    replay(core_row,root/'android/app/jni/core_polymer_shader_bits.cpp',provider,extra)
    assert symbols(provider,'--defined-only')=={api}
    assert not symbols(provider,'--undefined-only')
    new_core=stage/'libeduke_core.so'
    subprocess.run(out(link_command('eduke_core'),new_core)+f' "{provider.as_posix()}"',cwd=config,check=True)
    assert symbols(new_core,'--defined-only',True)==symbols(active/'libeduke_core.so','--defined-only',True)|{api}
    assert needed(new_core)==needed(active/'libeduke_core.so')
    core_tables={g:slots(new_core,'_ZN12_GLOBAL__N_110shaderBitsE' if g!='nblood' else '_ZN12_GLOBAL__N_115bloodShaderBitsE') for g in ('main','nblood')}
    baseline={g:active/f'lib{g}.so' for g in clients}
    baseline.update({g:legacy_dir/f'lib{g}-full.so' for g in ('redneck','exhumed')})
    for g,p in baseline.items():
        original=slots(p,' _ZL13prprogrambits')
        assert original==core_tables['nblood' if g=='nblood' else 'main'],g
        print('PASS exact',len(original),'relocated shader slots',g,flush=True)
    results={}
    for g in clients:
        cmd=replace(link_command(g),r'(?<!\S)\S*polymer\.cpp\.o(?=\s)',changed[g])
        cmd=replace(cmd,r'(?<!\S)\S*libeduke_core\.so(?=\s)',new_core)
        result=stage/f'lib{g}.so'
        subprocess.run(out(cmd,result),cwd=config,check=True)
        verify(g,result,baseline[g]);results[g]=result
    for g in ('redneck','exhumed'):
        tokens=(legacy_dir/f'{g}-{code}.rsp').read_text().splitlines()
        old,=[t for t in tokens if t.endswith('polymer.cpp.o"')]
        lib,=[t for t in tokens if t.endswith('libeduke_core.so"')]
        assert baseline_objects['main'].resolve()==Path(old.strip('"')).resolve(),'pinned legacy replay differs'
        response=stage/f'{g}.rsp'
        response.write_text('\n'.join('"'+changed['main'].as_posix()+'"' if t==old else '"'+new_core.as_posix()+'"' if t==lib else t for t in tokens)+'\n')
        result=stage/f'lib{g}.so'
        subprocess.run([str(llvm/'clang++.exe'),'--target=aarch64-none-linux-android24','@'+str(response),'-Wl,-soname,'+result.name,'-o',str(result)],cwd=stage,check=True)
        verify(g,result,baseline[g]);results[g]=result
    for k in ('.rodata','.data.rel.ro','.text'):
        core_delta=section_size(new_core,k)-section_size(active/'libeduke_core.so',k)
        delta={g:section_size(results[g],k)-section_size(baseline[g],k) for g in results}
        print('Native linked delta',k,delta,'core',core_delta,'net',sum(delta.values())+core_delta,flush=True)
assert all(fingerprint(p)==d for p,d in snapshot.items()),'active native inputs changed'
print('PASS all five native inputs unchanged')
