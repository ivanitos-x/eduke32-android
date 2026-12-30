"""Replay actual Android VFS compile rows; verify all external definitions."""
from pathlib import Path
import subprocess,sys,json,re,hashlib
root=Path(__file__).resolve().parents[2]
base=Path(sys.argv[1]); cfg=Path(sys.argv[2]); out=Path(sys.argv[3])
out.mkdir(parents=True,exist_ok=True)
rows=json.loads(cfg.read_text())
targets={t:next(r for r in rows if r['file'].endswith('vfs.cpp') and f'-D{t}_EXPORTS' in r['command']) for t in ('main','voidsw','nblood')}
llvm=Path(targets['main']['command'].split(' --target=')[0]).parent
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def replay(rec,source,dest,overlay=False):
    prefix,sep,tail=rec['command'].rpartition(' -o '); assert sep
    old=Path(tail.split(' -c ',1)[0].strip('"')); old=old if old.is_absolute() else Path(rec['directory'])/old
    assert old.is_file(),old
    if overlay: prefix=prefix.replace(' -I',f' -I"{root/"source/build/include"}" -I',1)
    subprocess.run(prefix+f' -o "{dest}" -c "{source}"',cwd=rec['directory'],check=True)
    return old
def defs(path):
    text=subprocess.check_output([str(llvm/'llvm-nm.exe'),'--extern-only','--defined-only',str(path)],text=True)
    return {line.split()[-1] for line in text.splitlines() if line.split()}
for key,row in targets.items():
    candidate=root/'source/build/src/vfs.cpp'
    if key=='nblood':
        s=Path(row['file']).read_text()
        a=s.index('void uninitgroupfile(void)\n{\n    int32_t i;')
        b=s.index('#ifdef FILENAME_CASE_CHECK\n// See',a)
        header=root/'source/build/include/android_grp_unmount_client.inc'
        s=s[:a]+f'#include "{header.as_posix()}"\n\n'+s[b:]
        a=s.index('    if (EDUKE32_PREDICT_FALSE(groupfil[groupnum] == -1))')
        b=s.index('int32_t klseek_internal(',a)
        s=s[:a]+'    return readGrpMember(groupnum,filenum,arraypos[handle],buffer,leng);\n}\n\n'+s[b:]
        a=s.index('    if (groupfil[groupnum] != -1)',s.index('int32_t klseek_internal('))
        b=s.index('int32_t kfilelength_internal(',a)
        s=s[:a]+'    return seekGrpMember(groupnum,arrayhan[handle],arraypos[handle],offset,whence);\n}\n\n'+s[b:]
        a=s.index('int32_t kread_internal('); header=root/'source/build/include/android_grp_cursor_client.inc'
        s=s[:a]+f'#include "{header.as_posix()}"\n\n'+s[a:]
        candidate=out/'nblood-saf-vfs.cpp';candidate.write_text(s)
    dest=out/f'{key}-vfs.cpp.o'
    old=replay(row,candidate,dest,key!='nblood')
    assert defs(old)==defs(dest),key
    print("PASS",key,"defined object ABI parity",sha(dest),flush=True)
for key in ('redneck','exhumed'):
    rsp=base/'android/build/core-310-combined-legacy'/f'{key}-310.rsp'
    s=rsp.read_text()
    assert s.count('vfs.cpp.o')==1,key
    p=re.search(r'"([^"]*source/build/src/vfs.cpp.o)"',s)
    assert p and Path(p.group(1)).is_file(),key
    print('PASS legacy 310 exact main object route',key,flush=True)
