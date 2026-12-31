"""Read-only baseline replay: move only the two bitmap font objects into Android core.
Usage: python BitmapFontNativeAudit.py <exact322 build root> <scratch directory> [322]
Scratch must be outside build inputs. No game assets or existing ELFs are changed.
"""
from pathlib import Path
import hashlib, json, re, struct, subprocess, sys

root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]).resolve()
stage=Path(sys.argv[2]).resolve();stage.mkdir(parents=True,exist_ok=True)
code=sys.argv[3] if len(sys.argv)>3 else '322'
baseline=stage/'matched-baseline';baseline.mkdir(exist_ok=True)
config=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a'
rows=json.loads((config/'compile_commands.json').read_text())
ninja=base/'android/build/shade-sdk/cmake/3.22.1/bin/ninja.exe'
row=next(r for r in rows if r['file'].endswith('core_mhk_tokens.cpp'))
llvm=Path(row['command'].split(' --target=')[0]).parent
old=base/f'android/build/core-{code}-final-elf'
legacy=base/f'android/build/core-{code}-combined-legacy'
fonts={'textfont':'721787400ea8e778bdad838385f875a0f5ad80c0cc8f9e759ac5581b54bcadce',
       'smalltextfont':'c2dad71de85650a3e503bcf8772c76ee139afae8d70307ee80c07670222604bc'}
games=('main','voidsw','nblood','redneck','exhumed')
assert stage!=old and stage!=legacy and not stage.is_relative_to(old) and not stage.is_relative_to(legacy)

def tool(name,*args):
    return subprocess.check_output([str(llvm/name),*map(str,args)],text=True)
def symbols(p,kind):
    listing=tool('llvm-nm.exe','-D','-S','--format=posix',kind,p)
    return {x[0]:(x[1],int(x[2],16) if len(x)>2 else 0,int(x[3],16) if len(x)>3 else 0)
            for line in listing.splitlines() if (x:=line.split())}
def needed(p): return set(re.findall(r'NEEDED.*?\[([^]]+)\]',tool('llvm-readelf.exe','--dynamic',p)))
def binary(p):
    assert 'AArch64' in tool('llvm-readelf.exe','-h',p)
    return p.read_bytes()
def glyph_data(p):
    b=binary(p); off=struct.unpack_from('<Q',b,32)[0]; es,num=struct.unpack_from('<HH',b,54)
    seg=[struct.unpack_from('<IIQQQQQQ',b,off+i*es) for i in range(num)]
    sym=symbols(p,'--defined-only'); data={}
    for name,hash_expected in fonts.items():
        kind,v,s=sym[name]; assert kind=='D' and s==2048
        fileoff=next(q[2]+v-q[3] for q in seg if q[0]==1 and q[3]<=v and v+s<=q[3]+q[5])
        glyph=b[fileoff:fileoff+s];assert hashlib.sha256(glyph).hexdigest()==hash_expected,(p,name)
        data[name]=glyph
    return data

def link_command(target):
    result,=json.loads(subprocess.check_output([str(ninja),'-t','compdb','-x',f'CXX_SHARED_LIBRARY_LINKER__{target}_Debug'],cwd=config,text=True))
    return result['command'].split(' && ')[1]
def output(command,destination):
    command,n=re.subn(r'(?<= -o )[^ ]+',lambda _:f'"{destination.as_posix()}"',command,count=1);assert n==1
    return command+' -Wl,--strip-debug'
def log_run(label,args,cwd):
    with (stage/(label+'.log')).open('wb') as f:subprocess.run(args,cwd=cwd,check=True,stdout=f,stderr=subprocess.STDOUT)

def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def stamp(p):
    st=p.stat();return st.st_size,st.st_mtime_ns
# Snapshot every link input before paired replays; a concurrent source build
# must not silently introduce differences between before and after.
commands={g:link_command(g) for g in ('eduke_core',*games[:3])}
responses={g:(legacy/f'{g}-{code}.rsp').read_text() for g in games[3:]}
inputs={}
for g,spec in [*commands.items(),*responses.items()]:
    cwd=config if g in commands else legacy
    for token in re.findall(r'"[^"\n]+"|[^\s]+',spec):
        token=token.strip('"')
        if token.endswith(('.o','.a','.so')):
            p=Path(token);p=p if p.is_absolute() else cwd/p
            if p.exists():inputs[p.resolve()]=stamp(p)

watched=[old/f'lib{g}.so' for g in (*games,'eduke_core')]
snapshot={p:sha(p) for p in watched}
expected=glyph_data(old/'libmain.so')
for g in games: assert glyph_data(old/f'lib{g}.so')==expected,g
print('Exact packaged glyphs verified in all five baseline ELFs',flush=True)
objs=[]
for name in fonts:
    obj=stage/(name+'.o');objs.append(obj)
    command=row['command'].split(' -o ')[0]+f' -o "{obj}" -c "{root}/source/build/src/{name}.cpp"'
    log_run(name,command,row['directory'])
    obj_symbols=tool('llvm-nm.exe','--defined-only','--extern-only','-S','--format=posix',obj).split()
    assert len(obj_symbols)==4 and obj_symbols[0]==name and obj_symbols[1]=='D' and int(obj_symbols[3],16)==2048
basecore=baseline/'libeduke_core.so'
core=stage/'libeduke_core.so'
log_run('core-baseline',output(commands['eduke_core'],basecore),config)
cmd=output(commands['eduke_core'],core)+' '+' '.join('"'+obj.as_posix()+'"' for obj in objs)
log_run('core-link',cmd,config)
assert glyph_data(core)==expected
old_core=symbols(basecore,'--defined-only');new_core=symbols(core,'--defined-only')
assert set(fonts).isdisjoint(old_core)
assert set(new_core)==set(old_core)|set(fonts)
assert needed(core)==needed(basecore)
print('Matched graph preexisting core additions vs packaged checkpoint:',sorted(set(old_core)-set(symbols(old/'libeduke_core.so','--defined-only'))),flush=True)
print('Core owns both original D-type/font-sized symbols; exact bytes and DT_NEEDED preserved',flush=True)

def verify(g,result):
    before=baseline/result.name
    assert glyph_data(before)==expected
    own=symbols(result,'--defined-only'); imp=symbols(result,'--undefined-only')
    assert set(own)==set(symbols(before,'--defined-only'))-set(fonts),(g,'exports')
    assert set(fonts)<=set(imp),(g,'imports')
    assert set(imp)==set(symbols(before,'--undefined-only'))|set(fonts),(g,'all imports')
    assert needed(result)==needed(before),(g,'DT_NEEDED')
    assert 'AArch64' in tool('llvm-readelf.exe','-h',result)
    rel=tool('llvm-readelf.exe','--relocations','--wide',result)
    assert all(x in rel for x in fonts)
    print(g,'PASS all symbols, added imports only, matched DT_NEEDED, font relocation ownership',flush=True)
for g in games[:3]:
    cmd=commands[g]
    basecmd,n=re.subn(r'(?<!\S)\S*libeduke_core\.so(?=\s)',lambda _:'"'+basecore.as_posix()+'"',cmd);assert n==1
    log_run(g+'-baseline',output(basecmd,baseline/f'lib{g}.so'),config)
    for font in fonts:
        cmd,n=re.subn(r'(?<!\S)\S*/'+font+r'\.cpp\.o(?=\s)','',cmd);assert n==1,(g,font,n)
    cmd,n=re.subn(r'(?<!\S)\S*libeduke_core\.so(?=\s)',lambda _:'"'+core.as_posix()+'"',cmd);assert n==1
    target=stage/f'lib{g}.so';log_run(g+'-link',output(cmd,target),config);verify(g,target)
for g in games[3:]:
    rsp=responses[g]
    basersp,n=re.subn(r'"[^"\n]+/libeduke_core\.so"',lambda _:'"'+basecore.as_posix()+'"',rsp);assert n==1
    basersp_path=baseline/f'{g}.rsp';basersp_path.write_text(basersp)
    basetarget=baseline/f'lib{g}.so'
    log_run(g+'-baseline',[str(llvm/'clang++.exe'),'--target=aarch64-none-linux-android24','@'+str(basersp_path),'-Wl,-soname,'+basetarget.name,'-Wl,--strip-debug','-o',str(basetarget)],stage)
    for font in fonts:
        rsp,n=re.subn(r'"[^"\n]+/'+font+r'\.cpp\.o"','',rsp);assert n==1,(g,font,n)
    rsp,n=re.subn(r'"[^"\n]+/libeduke_core\.so"',lambda _:'"'+core.as_posix()+'"',rsp);assert n==1
    newrsp=stage/f'{g}.rsp';newrsp.write_text(rsp)
    target=stage/f'lib{g}.so'
    log_run(g+'-link',[str(llvm/'clang++.exe'),'--target=aarch64-none-linux-android24','@'+str(newrsp),'-Wl,-soname,'+target.name,'-Wl,--strip-debug','-o',str(target)],stage)
    verify(g,target)
assert all(sha(p)==v for p,v in snapshot.items())
assert all(stamp(p)==v for p,v in inputs.items()), "Concurrent link input changed; repeat matched replay"
print('PASS all five actual links; 16,384 duplicated raw glyph bytes removed; baseline inputs unchanged')
