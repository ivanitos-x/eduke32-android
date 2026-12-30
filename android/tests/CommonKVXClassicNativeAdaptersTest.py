"""Validate pinned NBlood Classic generators and optionally compile exact Android objects.
Use --generate-only while an APK is building; no active checkout writes.
"""
from pathlib import Path
import json
import re
import subprocess
import sys

repo=Path(__file__).resolve().parents[2]
cmake=Path(sys.argv[1])
db=Path(sys.argv[2])
nb=Path(sys.argv[3])  # pinned NBlood source directory (contains blood/src)
generate_only="--generate-only" in sys.argv[4:]
scratch=repo/"kvx-classic-native-proof"
scratch.mkdir(exist_ok=True)
cfg=(repo/"android/app/jni/nblood.cmake").read_text(encoding="utf-8")
a=cfg.index("# Keep NBlood's resource lookup/lock")
b=cfg.index("file(GLOB blood_audio",a)
tile_block=cfg[a:b]
tile_block='\n'.join(x for x in tile_block.splitlines() if not x.startswith("set_property("))
a=cfg.index("        # NBlood DEF-file KVX path")
b=cfg.index("        # The pinned Build cold generation",a)
engine_block=cfg[a:b]
engine_before=db.parent/"nblood-engine.cpp"
tile_before=nb/"blood/src/tile.cpp"
tile_out=scratch/"nblood-classic-voxel-tile.cpp"
engine_out=scratch/"nblood-engine.cpp"
script=scratch/"apply-classic.cmake"
script.write_text(
        'set(EDUKE_ROOT "'+repo.as_posix()+'")\n'
        'set(blood_root "'+nb.as_posix()+'")\n'
        'set(CMAKE_CURRENT_BINARY_DIR "'+scratch.as_posix()+'")\n'
        'set(blood_game "'+tile_before.as_posix()+'")\n'
        +tile_block+'\n'
        'if(NOT blood_game STREQUAL "'+tile_out.as_posix()+'")\n'
        '  message(FATAL_ERROR "Expected exactly one replacement NBlood tile translation unit")\n'
        'endif()\n'
        'file(READ "'+engine_before.as_posix()+'" layer_contents)\n'
        'string(REPLACE "\\r\\n" "\\n" layer_contents "${layer_contents}")\n'
        +engine_block+'\nfile(WRITE "'+engine_out.as_posix()+'" "${layer_contents}")\n',encoding="utf-8")
def run(cmd,cwd,name):
    proc=subprocess.run(cmd,cwd=cwd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
       encoding="utf-8",errors="replace")
    log=scratch/(name+".log")
    log.write_text(proc.stdout,encoding="utf-8")
    if proc.returncode:
        print("FAIL",name,"exit",proc.returncode,"log",log)
        sys.exit(proc.returncode)
    print("PASS",name)
run([str(cmake),"-P",str(script)],scratch,"classic-generators")
tile_text=tile_out.read_text(encoding="utf-8")
engine_text=engine_out.read_text(encoding="utf-8")
for original,generated,start,end,include in (
    (tile_before,tile_text,"void qloadvoxel(","void CalcPicsiz(","kvx_nblood_classic_client.inc"),
    (engine_before,engine_text,"int32_t qloadkvx(","void vox_clearid(","kvx_classic_client.inc")):
    old=original.read_text(encoding="utf-8")
    i=old.index(start);j=old.index(end,i)
    replacement='#include "'+repo.as_posix()+'/source/build/include/'+include+'"\n\n'
    assert generated==old[:i]+replacement+old[j:]
if generate_only:
    print("PASS generator replacement exactly once; native compilation intentionally pending")
    sys.exit(0)
records=json.loads(db.read_text(encoding="utf-8"))
targets=[]
for r in records:
    file=Path(r["file"])
    if file.name=="engine.cpp" and "main.dir" in r["command"]: targets.append(("main-engine",r,repo/"source/build/src/engine.cpp"))
    elif file.name=="engine.cpp" and "voidsw.dir" in r["command"]: targets.append(("voidsw-engine",r,repo/"source/build/src/engine.cpp"))
    elif file.name=="nblood-engine.cpp": targets.append(("nblood-engine",r,engine_out))
    elif file.name=="tile.cpp" and "/blood/src/" in file.as_posix(): targets.append(("nblood-tile",r,tile_out))
assert len(targets)==4
for name,r,input_ in targets:
    cmd=r["command"]
    match=re.search(r" -o (.*?) -c .*$",cmd)
    assert match
    obj=scratch/(name+".o")
    extra='' if name.startswith("nblood") else ' -DEDUKE_SHARED_KVX_DECODER=1 -I"'+str(repo/"source/build/include")+'"'
    cmd=cmd[:match.start()]+extra+' -o "'+str(obj)+'" -c "'+str(input_)+'"'
    run(cmd,Path(r["directory"]),name)
    assert obj.stat().st_size>0
    print(name,"ARM64 object bytes",obj.stat().st_size)
