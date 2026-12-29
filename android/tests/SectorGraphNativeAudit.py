"""Compile exact live ARM64 clients and archived legacy engine, preserving object ABI."""
import ctypes, hashlib, json, pathlib, re, subprocess, sys, tempfile
root=pathlib.Path(__file__).resolve().parents[2]
base=pathlib.Path(sys.argv[1]); old254=pathlib.Path(sys.argv[2]); old256=pathlib.Path(sys.argv[3])
cfg=base/'android/app/.cxx/Debug/431k4g16/arm64-v8a'
rows=json.loads((cfg/'compile_commands.json').read_text())
oldrows=json.loads((old254/'android/build/config254/compile_commands.json').read_text())
pin='7a3dde79bd2acfe624cf4098fcba0353855493cdc4f53cf58298d089aa03a51c'
def args(s):
 f=ctypes.windll.shell32.CommandLineToArgvW;f.restype=ctypes.POINTER(ctypes.c_wchar_p)
 n=ctypes.c_int();p=f(s,ctypes.byref(n))
 try:return [p[i] for i in range(n.value)]
 finally:ctypes.windll.kernel32.LocalFree(p)
def row(rows,owner,name):
 x=[x for x in rows if pathlib.Path(x['file']).name==name and ('-D'+owner+'_EXPORTS' in x['command'])]
 assert len(x)==1,(owner,name,len(x));return x[0]
def splice(s):
 a=s.index('void calc_sector_reachability(void)');z=s.index('static int32_t engineFinishLoadBoard',a)
 assert hashlib.sha256(s[a:z].encode()).hexdigest()==pin
 k=s.index('    for (int sectnum=0; sectnum<numsectors; sectnum++)',a,z)
 h=root/'source/build/include'
 return s[:a]+f'#include "{h.as_posix()}/android_sector_graph.h"\n'+s[a:k]+f'#ifndef NEW_MAP_FORMAT\n#include "{h.as_posix()}/android_sector_graph_client.inc"\n}}\n\n#else\n'+s[k:z]+'#endif\n'+s[z:]
def compile(row,source,out,owner,legacy=False):
 a=args(row['command'])
 if legacy:
  a=[s.replace(old254.as_posix()+'/source/',old256.as_posix()+'/source/').replace(old254.as_posix()+'/android/build/config254/SDL2/',(old256.parent/'integrated-gl4es-saf-245/android/build/integrated-config-saf/SDL2').as_posix()+'/') for s in a]
 if owner=='legacy':a[1:1]=['-iquote',str(old256/'source/build/src')]
 elif owner in ('main','voidsw'):a[1:1]=['-iquote',str(root/'source/build/src')]
 if owner=='core':a[1:1]=['-I'+str(root/'source/build/include')]
 a[a.index('-o')+1]=str(out);a[a.index('-c')+1]=str(source)
 p=subprocess.run(a,cwd=row['directory'],text=True,capture_output=True)
 if p.returncode:print(p.stdout+p.stderr);p.check_returncode()
nm=pathlib.Path(args(row(rows,'main','engine.cpp')['command'])[0]).parent
def run(tool,*a):return subprocess.check_output([str(nm/tool),*map(str,a)],text=True)
def defs(p):return {l.split()[-1] for l in run('llvm-nm.exe','--defined-only','--extern-only',p).splitlines() if l.split()}
def section(p):return int(re.search(r'\.text\.calc_sector_reachability\s+(\d+)',run('llvm-size.exe','-A',p))[1])
with tempfile.TemporaryDirectory() as tmp:
 t=pathlib.Path(tmp)
 sizes={}
 for owner in ('main','voidsw','nblood','legacy'):
  rec=row(oldrows,'main','engine.cpp') if owner=='legacy' else row(rows,owner,'nblood-engine.cpp' if owner=='nblood' else 'engine.cpp')
  original=old256/'source/build/src/engine.cpp' if owner=='legacy' else pathlib.Path(rec['file'])
  # In an integrated checkout the live source already contains the candidate.
  # Pin the original engine source, and compile the exact integrated candidate.
  if owner in ('main','voidsw'):
   original=t/(owner+'-baseline-engine.cpp')
   original.write_bytes(subprocess.check_output(['git','show','d05f83ab66733764bae2639049ed53c57674ac0d:source/build/src/engine.cpp'],cwd=root))
   assert pin==hashlib.sha256(original.read_text()[original.read_text().index('void calc_sector_reachability(void)'):original.read_text().index('static int32_t engineFinishLoadBoard')].encode()).hexdigest()
   candidate=root/'source/build/src/engine.cpp'
  else:
   candidate=t/(owner+'-engine.cpp');candidate.write_text(splice(original.read_text()),encoding='utf8')
  old=t/(owner+'-old.o');new=t/(owner+'-new.o')
  compile(rec,original,old,owner,owner=='legacy')
  compile(rec,candidate,new,owner,owner=='legacy')
  assert defs(old)==defs(new),(owner,defs(old)^defs(new))
  assert 'AndroidSectorGraphBuild' in run('llvm-nm.exe','--undefined-only',new)
  sizes[owner]=section(old)-section(new)
  if owner=='legacy':
   archived=old256/'android/build/relink256/main-engine.cpp.o'
   assert defs(old)==defs(archived)
   assert section(old)==section(archived)
   for game in ('redneck','exhumed'):
    rsp=(base/f'android/build/core-307-combined-legacy/{game}-307.rsp').read_text()
    assert rsp.count(archived.as_posix())==1
  print('PASS ARM64',owner,'reachability text delta',sizes[owner],flush=True)
 rec=row(rows,'eduke_core','core_map_clip.cpp')
 core=t/'graph.o';compile(rec,root/'android/app/jni/core_sector_graph.cpp',core,'core')
 assert 'AndroidSectorGraphBuild' in defs(core)
 coretext=sum(int(m[1]) for l in run('llvm-size.exe','-A',core).splitlines() if (m:=re.match(r'^\.text\S*\s+(\d+)\s+',l)))
 print('PASS core export; estimated net code savings',sizes['main']+sizes['voidsw']+sizes['nblood']+2*sizes['legacy']-coretext,'B; shared text',coretext)
