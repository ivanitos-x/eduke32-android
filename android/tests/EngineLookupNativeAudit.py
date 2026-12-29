"""Replay real engine startup objects/links; no baseline build files are written."""
import ctypes,hashlib,json,re,struct,subprocess,sys,tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]);commands=Path(sys.argv[2]);cfg=commands.parent
nb=Path(sys.argv[3]);legacy=Path(sys.argv[4]);oldelf=Path(sys.argv[5])
data=json.loads(commands.read_text())
def argv(s):
 f=ctypes.windll.shell32.CommandLineToArgvW;f.restype=ctypes.POINTER(ctypes.c_wchar_p)
 n=ctypes.c_int();p=f(s,ctypes.byref(n))
 try:return [p[i] for i in range(n.value)]
 finally:ctypes.windll.kernel32.LocalFree(p)
def row(target,name):
 rows=[x for x in data if Path(x['file']).name==name and f'-D{target}_EXPORTS' in x['command']]
 assert len(rows)==1,(target,name,len(rows))
 return rows[0]
core=row('eduke_core','core_md3_geometry.cpp');llvm=Path(argv(core['command'])[0]).parent
cmake=base/'android/build/shade-sdk/cmake/3.22.1/bin/cmake.exe'
api={'AndroidInitSqrtTables','AndroidInitAngleTables','AndroidInitBrightnessTable'}
def run(tool,*args):return subprocess.check_output([str(llvm/tool),*map(str,args)],text=True)
def names(p,kind='--defined-only',dyn=False):
 return {l.split()[-1].split('@')[0] for l in run('llvm-nm.exe',*(['-D'] if dyn else []),kind,'--extern-only',p).splitlines() if l.split()}
def needed(p):return set(re.findall(r'NEEDED.*?\[([^]]+)\]',run('llvm-readelf.exe','--dynamic',p)))
def owner_arrays(p):
 wanted={'_ZL8radarang','_ZL9qradarang','_ZZL16engineLoadTablesvE12tablesloaded','britable','reciptable','shlookup','sintable','sloptable','sqrtable','sqrtable_old'}
 result={}
 for line in run('llvm-nm.exe','--defined-only','--print-size',p).splitlines():
  parts=line.split()
  if len(parts)==4 and parts[-1] in wanted:
   assert parts[2] in ('B','b');result[parts[-1]]=int(parts[1],16)
 assert result.keys()==wanted
 return result

def secs(p):
 b=p.read_bytes();assert b[:6]==b'\x7fELF\x02\x01'
 h=struct.unpack_from('<16sHHIQQQIHHHHHH',b)
 shoff,ents,num,namesidx=h[6],h[11],h[12],h[13]
 rows=[struct.unpack_from('<IIQQQQIIQQ',b,shoff+i*ents) for i in range(num)]
 names=b[rows[namesidx][4]:rows[namesidx][4]+rows[namesidx][5]]
 result={}
 for x in rows:
  name=names[x[0]:].split(b'\0',1)[0].decode()
  if x[1]==1 and name.startswith(('.text','.rodata','.data')):result[name]=b[x[4]:x[4]+x[5]]
 return result
def replay(r,src,out,extra=()):
 args=argv(r['command']);args[1:1]=list(extra)
 args[args.index('-o')+1]=str(out);args[args.index('-c')+1]=str(src)
 subprocess.run(args,cwd=r['directory'],check=True);return out
def stage(t,name,text,path):
 p=t/name;p.write_text('#line 1 "'+path.as_posix()+'"\n'+text,encoding='utf-8');return p
def gen_nb(t,src):
 dest=t/'generated-nb-engine.cpp';script=t/'generate.cmake'
 script.write_text('include("'+(root/'android/app/jni/engine_lookup_extract.cmake').as_posix()+'")\nfile(READ "'+src.as_posix()+'" source_text)\neduke_share_engine_lookups(source_text)\nfile(WRITE "'+dest.as_posix()+'" "${source_text}")\n')
 subprocess.run([str(cmake),'-P',str(script)],check=True);return dest
def unchanged(old,new,label):
 a,b=secs(old),secs(new);key='.text.engineInit'
 assert key in a and key in b
 ax={k:v for k,v in a.items() if k.startswith('.text') and k!=key}
 bx={k:v for k,v in b.items() if k.startswith('.text') and k!=key}
 diff=[k for k in ax.keys()|bx.keys() if ax.get(k)!=bx.get(k)]
 assert not diff,(label,diff)
 assert names(old)==names(new),label
 assert owner_arrays(old)==owner_arrays(new),label
 assert api <= names(new,'--undefined-only')
 print('PASS',label,len(ax),'unrelated code sections unchanged;',len(a[key]),'->',len(b[key]),flush=True)
 return len(a[key])-len(b[key])
def linkcmd(target):
 ninja=base/'android/build/shade-sdk/cmake/3.22.1/bin/ninja.exe'
 r,=json.loads(subprocess.check_output([str(ninja),'-t','compdb','-x',f'CXX_SHARED_LIBRARY_LINKER__{target}_Debug'],cwd=cfg,text=True))
 return argv(r['command'].split(' && ')[1])
def link(target,out,repl,append=()):
 args=linkcmd(target);args[args.index('-o')+1]=str(out)
 for suffix,new in repl:
  idx=[i for i,a in enumerate(args) if a.replace('\\','/').endswith(suffix)]
  assert len(idx)==1,(target,suffix,idx);args[idx[0]]=str(new)
 subprocess.run([*args,*map(str,append)],cwd=cfg,check=True)
# Stage persists only if explicitly requested for deferred link replay, never in main.
keep=next((Path(x.split('=',1)[1]) for x in sys.argv if x.startswith('--stage=')),None)
tctx=tempfile.TemporaryDirectory() if keep is None else None
try:
 t=Path(tctx.name) if tctx else keep
 if not t.exists(): t.mkdir(parents=True)
 target_objs={x:t/f'{x}-new.o' for x in ('main','voidsw','nblood')};ln=t/'legacy-new.o';obj=t/'core.o'
 if '--link-only' not in sys.argv:
  new_main=(root/'source/build/src/engine.cpp').read_text();saving=0
  for target,name in [('main','engine.cpp'),('voidsw','engine.cpp'),('nblood','nblood-engine.cpp')]:
   if '--resume-nblood' in sys.argv and target in ('main','voidsw'):
    saving+=unchanged(t/f'{target}-old.o',target_objs[target],target);continue
   r=row(target,name);source=Path(r['file'])
   old_text=source.read_text() if target=='nblood' else subprocess.check_output(['git','show','cece96b4391ded5f2e91a3a4f9f64786983e80f6:source/build/src/engine.cpp'],cwd=root).decode()
   extra=['-iquote',str(base/'source/build/src')]
   if target=='nblood':
    pin=nb/'build/src/engine.cpp';assert hashlib.sha256(pin.read_bytes()).hexdigest()=='37544478fbae11f2d0f4507dc2b0f830ec2ba64f15cc2f36573b652d980cf5ee'
    new_text=gen_nb(t,source).read_text()
    extra=['-iquote',str(nb/'build/src')]
   else:new_text=new_main
   oldsrc=stage(t,f'{target}-old.cpp',old_text,source)
   newsrc=stage(t,f'{target}-new.cpp',new_text,source)
   oldobj=t/f'{target}-old.o' if '--resume-nblood' in sys.argv and target=='nblood' else replay(r,oldsrc,t/f'{target}-old.o',extra)
   new_flags=extra if target=='nblood' else [*extra,'-DEDUKE_SHARED_ENGINE_LOOKUP=1','-idirafter'+str(root/'source/build/include')]
   newobj=replay(r,newsrc,target_objs[target],new_flags)
   saving+=unchanged(oldobj,newobj,target)
  # Legacy stage uses exact archived 308 engine, not current main engine.
  archsrc=base/'android/build/core-308-legacy-engine/engine.cpp'
  archobj=base/'android/build/core-308-legacy-engine/main-engine.cpp.o'
  assert hashlib.sha256(archsrc.read_bytes()).hexdigest()=='91bdaef2ede668ae8309ba975720d3f7de85422627693e6edcf0d670166d5202'
  gen=t/'legacy-stage.cpp'
  subprocess.run([str(cmake),'-DLEGACY_ENGINE_SOURCE='+str(archsrc),'-DLOOKUP_OUTPUT='+str(gen),'-P',str(root/'android/app/jni/engine_lookup_legacy.cmake')],check=True)
  oldtext,newtext=archsrc.read_text(),gen.read_text()
  assert oldtext.count('\n')==newtext.count('\n')
  r=row('main','engine.cpp');extra=['-iquote',str(base/'source/build/src')]
  lo=replay(r,stage(t,'legacy-old.cpp',oldtext,archsrc),t/'legacy-old.o',extra)
  replay(r,stage(t,'legacy-new.cpp',newtext,archsrc),ln,extra)
  saving+=2*unchanged(lo,ln,'legacy RR/Exhumed')
  # Actual archived ABI and enginePreInit code (division/cache setup) unchanged.
  assert secs(archobj)['.text.enginePreInit']==secs(lo)['.text.enginePreInit']==secs(ln)['.text.enginePreInit']
  assert names(archobj)==names(ln)
  print('PASS actual legacy enginePreInit bytes and ABI unchanged',flush=True)
  replay(core,root/'android/app/jni/core_engine_lookup.cpp',obj,['-I'+str(root/'source/build/include')])
  corebytes=sum(len(v) for k,v in secs(obj).items() if k.startswith('.text'))
  assert names(obj)==api
  assert names(obj,'--undefined-only') <= {'sinf','atanf','powf','__stack_chk_fail'}
  print('RAW projected engineInit text saved',saving-corebytes,'bytes; core',corebytes,flush=True)
 for target,new in {**target_objs,'legacy':ln}.items():
  assert owner_arrays(t/f'{target}-old.o')==owner_arrays(new)
 assert not any(re.search(r'\b[bBdD] ',line) for line in run('llvm-nm.exe','--defined-only',obj).splitlines())
 print('PASS all owner lookup/guard BSS sizes unchanged; core has no mutable lookup storage',flush=True)
 if '--objects-only' in sys.argv:sys.exit(0)
 corelib=t/'libeduke_core.so';link('eduke_core',corelib,[],[obj])
 assert api <= names(corelib,dyn=True)
 def verify(target,out):
  old=oldelf/f'lib{target}.so';assert names(old,dyn=True)==names(out,dyn=True),target
  assert needed(old)==needed(out)
  assert api<=names(out,'--undefined-only',True)
  rs=run('llvm-readelf.exe','--relocations','--wide',out);assert all(rs.count(x)==1 for x in api)
  print('PASS actual link',target,'ABI, NEEDED, three cold lookup relocations',flush=True)
 for target,ob in target_objs.items():
  result=t/f'lib{target}.so';suffix='/nblood-engine.cpp.o' if target=='nblood' else '/engine.cpp.o'
  link(target,result,[(suffix,ob),('/libeduke_core.so',corelib)]);verify(target,result)
 for target in ('redneck','exhumed'):
  tokens=(legacy/f'{target}-308.rsp').read_text().splitlines()
  old,=[x for x in tokens if x.endswith('/core-308-legacy-engine/main-engine.cpp.o"')]
  assert Path(old.strip('"')).resolve()==(base/'android/build/core-308-legacy-engine/main-engine.cpp.o').resolve()
  lib,=[x for x in tokens if x.endswith('libeduke_core.so"')]
  tokens[tokens.index(old)]='"'+ln.as_posix()+'"';tokens[tokens.index(lib)]='"'+corelib.as_posix()+'"'
  rsp=t/f'{target}.rsp';rsp.write_text('\n'.join(tokens)+'\n')
  result=t/f'lib{target}.so';subprocess.run([str(llvm/'clang++.exe'),'--target=aarch64-none-linux-android24','@'+str(rsp),'-Wl,-soname,'+result.name,'-o',str(result)],cwd=t,check=True);verify(target,result)
finally:
 if tctx:tctx.cleanup()
