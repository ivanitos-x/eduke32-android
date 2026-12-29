"""Replay all actual scan consumers into isolated temporary links."""
import ctypes,json,re,subprocess,sys,tempfile,hashlib,importlib.util
from pathlib import Path
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]); commands=Path(sys.argv[2]); cfg=commands.parent
nb=Path(sys.argv[3]); legacy=Path(sys.argv[4])
data=json.loads(commands.read_text())
def argv(s):
 f=ctypes.windll.shell32.CommandLineToArgvW
 f.restype=ctypes.POINTER(ctypes.c_wchar_p);n=ctypes.c_int();p=f(s,ctypes.byref(n))
 try:return [p[i] for i in range(n.value)]
 finally:ctypes.windll.kernel32.LocalFree(p)
def row(target,name):
 found=[x for x in data if Path(x['file']).name==name and f'-D{target}_EXPORTS' in x['command']]
 assert len(found)==1,(target,name,len(found))
 return found[0]
core_template=row('eduke_core','core_md3_geometry.cpp')
llvm=Path(argv(core_template['command'])[0]).parent
def run(tool,*args):return subprocess.check_output([str(llvm/tool),*map(str,args)],text=True)
def nm(p,kind='--defined-only',dyn=False):
 return run('llvm-nm.exe',*(['-D'] if dyn else []),kind,'--print-size',p)
def symbols(p,kind):return {l.split()[-1].split('@')[0] for l in nm(p,kind,True).splitlines() if l.split()}
def needed(p):return set(re.findall(r'NEEDED.*?\[([^]]+)\]',run('llvm-readelf.exe','--dynamic',p)))
def data_table(p):return sum(int(l.split()[1],16) for l in nm(p).splitlines() if l.endswith(' sctokeylut') or l.endswith(' _ZL10sctokeylut') or l.endswith(' AndroidScanCodeTable'))
def table_relocs(p):
 ranges=[(int(l.split()[0],16),int(l.split()[0],16)+int(l.split()[1],16)) for l in nm(p).splitlines() if l.endswith(' _ZL10sctokeylut') or l.endswith(' AndroidScanCodeTable')]
 return sum(any(a<=int(x.split()[0],16)<b for a,b in ranges) for x in run('llvm-readelf.exe','--relocations','--wide',p).splitlines() if re.search(r'^\s*[0-9a-f]+\s+.*R_AARCH64_RELATIVE',x))
def replay(rec,src,out,extra=(),gameinc=None):
 args=argv(rec['command'])
 if '--legacy-release-flags' in sys.argv:
  args=[a for a in args if a!='-DEDUKE_TEST_SHADE_RESUME_60=1' and not a.startswith('-DDIAGNOSTICS=')]
  args[1:1]=['-DDIAGNOSTICS=0']; assert '-DNDEBUG' in args
 if gameinc:
  args=[a for a in args if not(a.startswith('-I') and a.replace('\\','/').endswith('/source/duke3d/src'))]
  if '--legacy-debug-flags' in sys.argv:
   args[1:1]=['-iquote',str(gameinc)] if gameinc.parent.name=='exhumed' else ['-I'+str(gameinc)]
  else: args[1:1]=['-iquote',str(gameinc),'-I'+str(gameinc)]
 if '-Dnblood_EXPORTS' not in args:
  args=[('-I'+str(root/'source/mact/include')) if a.startswith('-I') and a.replace('\\','/').endswith('/source/mact/include') else a for a in args]
 args[1:1]=list(extra)
 args[args.index('-o')+1]=str(out);args[args.index('-c')+1]=str(src)
 subprocess.run(args,cwd=rec['directory'],check=True)
 return out
def replace_compile(rec,out):
 return argv(rec['command'])[argv(rec['command']).index('-o')+1].replace('\\','/'),out
def link_command(target):
 ninja=base/'android/build/shade-sdk/cmake/3.22.1/bin/ninja.exe'
 rec,=json.loads(subprocess.check_output([str(ninja),'-t','compdb','-x',f'CXX_SHARED_LIBRARY_LINKER__{target}_Debug'],cwd=cfg,text=True))
 return argv(rec['command'].split(' && ')[1])
def execute_link(target,out,replacements,append=()):
 args=link_command(target);args[args.index('-o')+1]=str(out)
 for old,new in replacements:
  hits=[i for i,a in enumerate(args) if a.replace('\\','/')==old or a.replace('\\','/').endswith('/'+old)]
  assert len(hits)==1,(target,old,hits)
  args[hits[0]]=str(new)
 subprocess.run([*args,*map(str,append)],cwd=cfg,check=True)
def load_py():
 spec=importlib.util.spec_from_file_location('legacy_overlay',root/'android/rebuild-saf-release-adapters.py')
 m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);return m
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
with tempfile.TemporaryDirectory() as td:
 t=Path(td); overlay=t/'overlay';overlay.mkdir()
 for name in ('keyboard.h','android_scancode_table.h'):(overlay/name).write_bytes((root/'source/mact/include'/name).read_bytes())
 assert sha(nb/'mact/include/keyboard.h')=='4e2a4e6669314fa8694d65ffda02d8751ee6ba5d895490c9652ed95cf0e826a7'
 assert sha(nb/'blood/src/config.cpp')=='656c3f3a14be1f1d8794e21019380b86f8380e807a7f0f9dae672df943fc2b07'
 gen=t/'nblood-config.cpp'
 s=Path(row('nblood','nblood-config.cpp')['file']).read_text()
 assert s.count('for (; sctokeylut[match].key; match++)')==1 and s.count('sctokeylut[match].key ?')==1
 gen.write_text(s.replace('for (; sctokeylut[match].key; match++)','for (; match < ARRAY_SSIZE(sctokeylut); ++match)').replace('sctokeylut[match].key ? sctokeylut[match].key : "<?>"','match < ARRAY_SSIZE(sctokeylut) ? sctokeylut[match].key : "<?>"'))
 vfs=t/'nblood-keyboard-header.json';vfs.write_text(json.dumps({'version':0,'roots':[{'type':'file','name':(nb/'mact/include/keyboard.h').as_posix(),'external-contents':(overlay/'keyboard.h').as_posix(),'use-external-name':False}]}))
 m=load_py()
 old_full=base/'android/build/core-306-legacy'
 if '--legacy-compile-only' not in sys.argv:
  # No user bindings/state in the core.
  core_obj=replay(core_template,root/'android/app/jni/core_scancode_table.cpp',t/'core.o',['-I'+str(root/'source/mact/include')])
  assert data_table(core_obj)==1632 and not re.search(r'\b[Bb] ',nm(core_obj))
  core_lib=t/'libeduke_core.so';execute_link('eduke_core',core_lib,[],[core_obj])
  assert 'AndroidScanCodeTable' in symbols(core_lib,'--defined-only')
  assert data_table(core_lib)==1632 and table_relocs(core_lib)==102
  old_native=base/'android/build/core-306-elf'
  old_full=base/'android/build/core-306-legacy'
  mainkey=None
  def verify(target,out,expected):
   old=old_native/f'lib{target}.so'
   assert symbols(out,'--defined-only')==symbols(old,'--defined-only'),target
   assert needed(out)==needed(old),target
   assert 'AndroidScanCodeTable' in symbols(out,'--undefined-only'),target
   assert data_table(out)==0,target
   assert run('llvm-readelf.exe','--relocations','--wide',out).count('AndroidScanCodeTable')==1
   assert table_relocs(out)==0
   print('PASS',target,'baseline table',expected,'-> 0; ABI, NEEDED, core table relocation',flush=True)
  for target,units in {
   'main': [('config.cpp',root/'source/duke3d/src/config.cpp'),('osdcmds.cpp',root/'source/duke3d/src/osdcmds.cpp'),('keyboard.cpp',root/'source/mact/src/keyboard.cpp')],
   'nblood':[('nblood-config.cpp',gen),('osdcmd.cpp',nb/'blood/src/osdcmd.cpp'),('keyboard.cpp',nb/'mact/src/keyboard.cpp')],
   'voidsw':[('keyboard.cpp',root/'source/mact/src/keyboard.cpp')]
  }.items():
   repl=[];old_size=0
   for name,src in units:
    rec=row(target,name);old_size+=data_table(Path(rec['directory'])/argv(rec['command'])[argv(rec['command']).index('-o')+1])
    out=replay(rec,src,t/f'{target}-{name}.o',['-I'+str(overlay)]+(['-ivfsoverlay',str(vfs)] if target=='nblood' else []))
    assert 'AndroidScanCodeTable' in nm(out,'--undefined-only') and data_table(out)==0,(target,name)
    repl.append(replace_compile(rec,out))
    if target=='main' and name=='keyboard.cpp':mainkey=out
   out=t/f'lib{target}.so';execute_link(target,out,[*repl,('libeduke_core.so',core_lib)]);verify(target,out,old_size)
 for game,folder in [('redneck','rr'),('exhumed','exhumed')]:
  ref=legacy/folder/'src'
  tokens=(old_full/f'{game}-306.rsp').read_text().splitlines()
  for unit in ('config','osdcmds'):
   source=ref/(unit+'.cpp'); content=m.legacy_keyboard_source(legacy,game,source)
   stage=t/f'{game}-{unit}.cpp';stage.write_text(content)
   ps=subprocess.check_output(['powershell','-NoProfile','-Command',f"$ErrorActionPreference='Stop'; . '{root/'android/legacy-keyboard-overlay.ps1'}'; Get-LegacyKeyboardSource -Reference '{legacy}' -Game {game} -Unit {unit}"],text=True)
   assert ps.strip()==content.strip(),(game,unit)
   obj=replay(row('main','menus.cpp' if '--legacy-release-flags' in sys.argv else unit+'.cpp'),stage,t/f'{game}-{unit}.o',[],ref)
   assert 'AndroidScanCodeTable' in nm(obj,'--undefined-only') and data_table(obj)==0,(game,unit,nm(obj,'--undefined-only'),data_table(obj))
   prev,=[x for x in tokens if re.search(rf'{game}-android-objects/{unit}(?:\.cpp)?\.o"$',x)]
   tokens[tokens.index(prev)]='"'+obj.as_posix()+'"'
  if '--legacy-compile-only' in sys.argv: print('PASS legacy source compile and PS/Python overlay parity',game,flush=True); continue
  for suffix,new in [('keyboard.cpp.o"',mainkey),('libeduke_core.so"',core_lib)]:
   prior,=[x for x in tokens if x.endswith(suffix)];tokens[tokens.index(prior)]='"'+new.as_posix()+'"'
  rsp=t/f'{game}.rsp';rsp.write_text('\n'.join(tokens)+'\n')
  out=t/f'lib{game}.so';subprocess.run([str(llvm/'clang++.exe'),'--target=aarch64-none-linux-android24','@'+str(rsp),'-Wl,-soname,'+out.name,'-o',str(out)],cwd=t,check=True)
  verify(game,out,data_table(old_full/f'lib{game}-full.so'));assert table_relocs(old_full/f'lib{game}-full.so')==306
 if '--legacy-compile-only' not in sys.argv: print('PASS all 13 duplicate tables removed, one shared immutable table of 1632 bytes; estimate raw table savings 19584 B (not APK).')
