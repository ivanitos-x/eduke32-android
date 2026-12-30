"""Replay the actual three Android KPLIB TUs; RR/Ex use main object from 310 RSP."""
from pathlib import Path
import subprocess,sys,json,re,hashlib,shlex
root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]); cfg=Path(sys.argv[2]); out=Path(sys.argv[3])
out.mkdir(parents=True,exist_ok=True)
rows=json.loads(cfg.read_text())
targets={t:next(r for r in rows if r['file'].endswith('kplib.cpp') and f'-D{t}_EXPORTS' in r['command']) for t in ('main','voidsw','nblood')}
llvm=Path(targets['main']['command'].split(' --target=')[0]).parent
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def replay(rec,source,dest,overlay=False):
    prefix,sep,tail=rec['command'].rpartition(' -o '); assert sep
    old=tail.split(' -c ',1)[0].strip('"')
    old=Path(old); old=old if old.is_absolute() else Path(rec['directory'])/old
    assert old.is_file(),old
    if overlay: prefix=prefix.replace(' -I',f' -I"{root/"source/build/include"}" -I',1)
    subprocess.run(prefix+f' -o "{dest}" -c "{source}"',cwd=rec['directory'],check=True)
    return old
def defs(path):
    text=subprocess.check_output([str(llvm/'llvm-nm.exe'),'--extern-only','--defined-only',str(path)],text=True)
    return {line.split()[-1] for line in text.splitlines() if line.split()}
for key,row in targets.items():
    original=Path(row['file']); candidate=root/'source/build/src/kplib.cpp'
    if key=='nblood':
        s=original.read_text(); a=s.index('int32_t kzaddstack(');b=s.index('//this allows the use of kplib.c',a)
        old='if (wildmatch(&kzhashbuf[srchzoff+21],newildst))'
        assert s.count(old)==1
        new='if (strlen(&kzhashbuf[srchzoff+21]) <= BMAX_PATH-2 && wildmatch(&kzhashbuf[srchzoff+21],newildst))'
        candidate=out/'nblood-saf-kplib.cpp'
        candidate.write_text((s[:a]+f'#include "{(root/"source/build/include/android_kplib_zip_stack_client.inc").as_posix()}"\n\n'+s[b:]).replace(old,new))
    dest=out/f'{key}-kplib.cpp.o'
    old=replay(row,candidate,dest,key!='nblood')
    assert defs(old)==defs(dest),key
    print("PASS",key,"defined object ABI parity",sha(dest),flush=True)
for key in ('redneck','exhumed'):
    rsp=base/'android/build/core-310-combined-legacy'/f'{key}-310.rsp'
    s=rsp.read_text()
    assert s.count('kplib.cpp.o')==1,key
    p=re.search(r'"([^"]*source/build/src/kplib.cpp.o)"',s)
    assert p and Path(p.group(1)).is_file(),key
    print('PASS legacy 310 exact main object route',key,p.group(1),flush=True)
