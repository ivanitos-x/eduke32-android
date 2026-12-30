"""Compile exact isolated voxel objects using the existing Android compile flags.
No CMake build, APK, or main checkout writes.
"""
from pathlib import Path
import json
import re
import subprocess
import sys

repo=Path(__file__).resolve().parents[2]
cmake=Path(sys.argv[1])
db=Path(sys.argv[2])
scratch=repo/"kvx-native-proof"
scratch.mkdir(exist_ok=True)
generated=db.parent/"nblood-voxmodel.cpp"
before=generated.read_text(encoding="utf-8")
cfg=(repo/"android/app/jni/nblood.cmake").read_text(encoding="utf-8")
a=cfg.index("    # NBlood has the same packed first-mip GL consumer")
b=cfg.index('    set(voxel_generated "', a)
block=cfg[a:b]
out=scratch/"nblood-voxmodel.cpp"
script=scratch/"apply-pinned-kvx.cmake"
script.write_text('set(EDUKE_ROOT "'+repo.as_posix()+'")\n'
        'file(READ "'+generated.as_posix()+'" voxel_contents)\n'
        'string(REPLACE "\\r\\n" "\\n" voxel_contents "${voxel_contents}")\n'
        +block+'\nfile(WRITE "'+out.as_posix()+'" "${voxel_contents}")\n',encoding="utf-8")
def run(cmd,cwd,name):
    proc=subprocess.run(cmd,cwd=cwd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
        encoding="utf-8",errors="replace")
    log=scratch/(name+".log")
    log.write_text(proc.stdout,encoding="utf-8")
    if proc.returncode:
        print("FAIL",name,"exit",proc.returncode,"log",log)
        sys.exit(proc.returncode)
    print("PASS",name)

run([str(cmake),"-P",str(script)],scratch,"nblood-generator")
after=out.read_text(encoding="utf-8")
assert after.count('kvx_gl_client.inc')==1
assert after.count("loadKVXMemoryForGL(reinterpret_cast<uint8_t const *>(kvxbuffer), length)") == 1
assert "static int32_t loadkvx(" not in after # include now owns it
assert before==generated.read_text(encoding="utf-8")
prefix_start=before.index("voxmodel_t *loadkvxfrombuf(")
cleanup_start=before.index("    voxmodel_t *const vm = vox2poly();",prefix_start)
cleanup_end=before.index("    return vm;",cleanup_start)+len("    return vm;")
cleanup=before[cleanup_start:cleanup_end].replace("    Xfree(buffer);\n","")
assert cleanup in after
records=json.loads(db.read_text(encoding="utf-8"))
voxel=[r for r in records if Path(r["file"]).name in ("voxmodel.cpp","nblood-voxmodel.cpp")]
assert len(voxel)==3
for r in voxel:
    cmd=r["command"]
    match=re.search(r" -o (.*?) -c .*$",cmd)
    assert match,cmd[-300:]
    name="nblood" if Path(r["file"]).name=="nblood-voxmodel.cpp" else "voidsw" if "voidsw.dir" in match[1] else "main"
    input_=out if name=="nblood" else repo/"source/build/src/voxmodel.cpp"
    obj=scratch/(name+"-voxmodel.o")
    extra='' if name=="nblood" else ' -DEDUKE_SHARED_KVX_DECODER=1 -I"'+str(repo/"source/build/include")+'"'
    command=cmd[:match.start()]+extra+' -o "'+str(obj)+'" -c "'+str(input_)+'"'
    run(command,Path(r["directory"]),name)
    assert obj.exists() and obj.stat().st_size>0
    print(name,"ARM64 object bytes",obj.stat().st_size)
