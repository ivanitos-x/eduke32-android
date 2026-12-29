"""Replay actual Android compile rows, preserving original client symbols."""
from pathlib import Path
import subprocess,tempfile,sys,json,re,hashlib
root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]); cfg=Path(sys.argv[2])
rows=json.loads(cfg.read_text())
target_rows={t:next(r for r in rows if r['file'].endswith('kplib.cpp') and f'-D{t}_EXPORTS' in r['command']) for t in ('main','voidsw','nblood')}
core_row=next(r for r in rows if r['file'].endswith('core_kplib_simple.cpp'))
llvm=Path(core_row['command'].split(' --target=')[0]).parent
def replay(rec,source,out,overlay=False):
 prefix,sep,_=rec['command'].rpartition(' -o '); assert sep
 if overlay: prefix=prefix.replace(' -I',f' -I"{root/"source/build/include"}" -I',1)
 subprocess.run(prefix+f' -o "{out}" -c "{source}"',cwd=rec['directory'],check=True)
def run(tool,*a):return subprocess.check_output([str(llvm/tool),*map(str,a)],text=True)
def size(p):return sum(int(m[1]) for l in run('llvm-size.exe','-A',p).splitlines() if (m:=re.match(r'^\.text\S*\s+(\d+)\s+',l)))
with tempfile.TemporaryDirectory() as td:
 t=Path(td); sizes={}
 for key,row in target_rows.items():
  original=Path(row['file']); candidate=root/'source/build/src/kplib.cpp'
  if key=='nblood':
   s=original.read_text();a=s.index('void kpgetdim(');b=s.index('int32_t kprender(',a)
   assert hashlib.sha256(s[a:b].encode()).hexdigest()=='4948e4bc7186d8e8d72ff7e9ae61f1645350d76d87474a79a82637c8bba1b8f4'
   candidate=t/'nblood-saf-kplib.cpp';candidate.write_text((s[:a]+f'#include "{(root/"source/build/include/android_kplib_dim_client.inc").as_posix()}"\n\n'+s[b:]).replace(base.as_posix(),root.as_posix()))
  old=t/f'{key}-old.o'; new=t/f'{key}-new.o'
  replay(row,original,old);replay(row,candidate,new,True)
  def defs(o): return {l.split()[-1] for l in run('llvm-nm.exe','--defined-only','--extern-only',o).splitlines() if l.split()}
  assert defs(old)==defs(new),key
  assert 'AndroidKpGetDim' in run('llvm-nm.exe','--undefined-only',new)
  sizes[key]=(size(old),size(new));print('PASS',key,sizes[key],flush=True)
 old=t/'core-old.o';new=t/'core-new.o';replay(core_row,core_row['file'],old);replay(core_row,root/'android/app/jni/core_kplib_simple.cpp',new,True)
 assert 'AndroidKpGetDim' in run('llvm-nm.exe','--defined-only',new)
 delta=size(new)-size(old); print('PASS core export',delta,flush=True)
 for key in ('redneck','exhumed'):
  rsp=base/'android/build/core-306-legacy'/f'{key}-306.rsp';s=rsp.read_text()
  assert s.count('kplib.cpp.o')==1,key
  print('PASS legacy 306 provenance',key,flush=True)
 print('estimated net object text savings',3*(sizes['main'][0]-sizes['main'][1])+sum(sizes[k][0]-sizes[k][1] for k in ('voidsw','nblood'))-delta)
