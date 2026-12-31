"""Verify actual 339 voxel-provider lifecycle oracle vs shared source, optional native route check."""
from pathlib import Path
import argparse, hashlib, json, re, subprocess, tempfile

root=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser()
parser.add_argument("generated", type=Path, help="exact baseline339 nblood-voxmodel.cpp")
parser.add_argument("--cmake", required=True)
parser.add_argument("--compiler", default="cl")
parser.add_argument("--compile-db", type=Path)
args=parser.parse_args()
digest=lambda s:hashlib.sha256(s.encode()).hexdigest()
baseline=subprocess.check_output(["git","show","1e5bff62419a2bb269bfae64d24b90c363e69611:source/build/src/voxmodel.cpp"],cwd=root).decode()
old_nb=args.generated.read_text(encoding="utf-8")
start="void voxfree(voxmodel_t *m)"
stop="//Draw voxel model as perfect cubes"
rrf="voxmodel_t *loadkvxfrombuf("
a=baseline.index(start)
b=baseline.index(stop,a)
old=baseline[a:b]
assert digest(old)=="063077317c5d542e1d79f3bfdd7bb90fd7c95809a2e8ea526b0fe26c3e1376c9"
assert old_nb[old_nb.index(start):old_nb.index(rrf)]==old
a=old_nb.index(rrf)
b=old_nb.index(stop,a)
old_rff=old_nb[a:b]
cleanup_start=old_rff.index("    voxmodel_t *const vm = vox2poly();")
cleanup_end=old_rff.index("    return vm;",cleanup_start)+len("    return vm;")
cleanup=old_rff[cleanup_start:cleanup_end]
# Prior generator pin is checked separately on the raw upstream source; here ensure
# the exact known active generation (no Xfree on borrowed RFF bytes).
assert "Xfree(buffer)" not in cleanup and "loadKVXMemoryForGL" in old_rff
assert old_rff.count("    voxmodel_t *const vm = vox2poly();")==1
new=(root/"source/build/include/voxel_model_lifecycle.inc").read_text(encoding="utf-8")
assert new[new.index(start):new.index("voxmodel_t *voxload(")]==old[:old.index("voxmodel_t *voxload(")]
source=(root/"source/build/src/voxmodel.cpp").read_text(encoding="utf-8")
assert source.count('#include "voxel_model_lifecycle.inc"')==1
assert source==baseline.replace(old,'#include "voxel_model_lifecycle.inc"\n\n',1)

cfg=(root/"android/app/jni/nblood.cmake").read_text(encoding="utf-8")
a=cfg.index("    # Share the source-identical file loader/free")
b=cfg.index('    file(CONFIGURE OUTPUT "${voxel_generated}"',a)
block=cfg[a:b]
scratch=root/"android/build/voxel-lifecycle-proof"
scratch.mkdir(parents=True,exist_ok=True)
gen=scratch/"nblood-voxmodel.cpp"
script=scratch/"lifecycle.cmake"
script.write_text('set(EDUKE_ROOT "'+root.as_posix()+'")\n'
  +'file(READ "'+args.generated.as_posix()+'" voxel_contents)\n'
  +'string(REPLACE "\\r\\n" "\\n" voxel_contents "${voxel_contents}")\n'
  +'set(kvx_cleanup_shared [=['+cleanup+']=])\n'+block
  +'file(WRITE "'+gen.as_posix()+'" "${voxel_contents}")\n',encoding="utf-8")
subprocess.run([args.cmake,"-P",str(script)],cwd=scratch,check=True)
generated=gen.read_text(encoding="utf-8")
assert generated.count("voxel_model_lifecycle.inc")==1
a=generated.index(rrf); b=generated.index(stop,a)
new_rff=generated[a:b]
assert new_rff==old_rff.replace(cleanup,"    voxmodel_t *const vm = vox2poly();\n    voxelFinalizeLoadedModel(vm, 1);\n    voxelResetLoadScratch();\n    return vm;")
assert generated==old_nb.replace(old,'#include "'+root.as_posix()+'/source/build/include/voxel_model_lifecycle.inc"\n\n').replace(old_rff,new_rff)
print("PASS actual pinned NB source generator and sole shared lifecycle include")
# Reject upstream lifecycle drift rather than silently applying a replacement.
mutated=old_nb.replace("    Xfree(m);","    Xfree(m); // mutation",1)
mutfile=scratch/"mutated-nb-voxmodel.cpp"
mutfile.write_text(mutated,encoding="utf-8")
badscript=scratch/"mutated.cmake"
badscript.write_text(script.read_text().replace(args.generated.as_posix(),mutfile.as_posix(),1).replace(gen.as_posix(),(scratch/"never-generated.cpp").as_posix(),1),encoding="utf-8")
p=subprocess.run([args.cmake,"-P",str(badscript)],cwd=scratch,capture_output=True,text=True)
assert p.returncode!=0 and "Revalidate NBlood voxel model lifecycle" in p.stderr
print("PASS mutated upstream ownership path rejected")

with tempfile.TemporaryDirectory(dir=scratch) as wd:
    work=Path(wd)
    (work/"old-lifecycle.inc").write_text(old+old_rff,encoding="utf-8")
    # The synthetic harness makes globals per-instance; only remove internal
    # static linkage from the two extracted helpers to make them members.
    fixture_new=new.replace("static inline void voxel", "inline void voxel")
    assert fixture_new!=new and new.count("static inline void voxel")==2
    (work/"new-lifecycle.inc").write_text(fixture_new+new_rff,encoding="utf-8")
    exe=work/"lifecycle.exe"
    subprocess.run([args.compiler,"/nologo","/std:c++17","/O2","/EHsc","/I"+str(work),str(root/"android/tests/VoxelModelLifecycleFixture.cpp"),"/Fe:"+str(exe)],cwd=work,check=True)
    subprocess.run([str(exe)],cwd=work,check=True)
if args.compile_db:
    records=json.loads(args.compile_db.read_text(encoding="utf-8"))
    vox=[r for r in records if Path(r["file"]).name in ("voxmodel.cpp","nblood-voxmodel.cpp")]
    assert len(vox)==3
    for r in vox:
        cmd=r["command"]
        match=re.search(r" -o (.*?) -c .*$",cmd)
        assert match
        kind="nblood" if Path(r["file"]).name=="nblood-voxmodel.cpp" else "voidsw" if "voidsw.dir" in match[1] else "main"
        original=Path(r["directory"])/match[1].strip('"')
        src=gen if kind=="nblood" else root/"source/build/src/voxmodel.cpp"
        out=scratch/(kind+"-voxmodel.o")
        # Preserve original include precedence and exact flags. NB's generated
        # source includes the new shared file by absolute path.
        extra="" if kind=="nblood" else ' -I"'+str(root/"source/build/include")+'"'
        command=cmd[:match.start()]+extra+' -o "'+str(out)+'" -c "'+str(src)+'"'
        proc=subprocess.run(command,cwd=r["directory"],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,encoding="utf-8",errors="replace")
        (scratch/(kind+".log")).write_text(proc.stdout,encoding="utf-8")
        assert proc.returncode==0,(kind,proc.stdout[-3000:])
        binpath=Path(cmd.split(" ")[0]).parent
        nm=binpath/"llvm-nm.exe"
        def abi(p):
            text=subprocess.check_output([str(nm),"--extern-only","--format=posix",str(p)],text=True)
            return sorted(tuple(line.split()[:2]) for line in text.splitlines() if line.strip())
        assert abi(original)==abi(out),(kind,"external symbol delta")
        def typed_abi(p):
            text=subprocess.check_output([str(binpath/"llvm-readelf.exe"),"--symbols","--wide",str(p)],text=True)
            ans=[]
            for row in text.splitlines():
                m=re.match(r"^\s*\d+:\s+[\da-fA-F]+\s+(\d+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(.*)$",row)
                if not m:
                    continue
                size,typ,bind,vis,ndx,name=m.groups()
                if bind in ("GLOBAL","WEAK","UNIQUE") and name:
                    ans.append((name,typ,bind,vis,ndx=="UND",int(size) if typ in ("OBJECT","TLS") and ndx!="UND" else 0))
            return sorted(ans)
        assert typed_abi(original)==typed_abi(out),(kind,"typed object ABI delta")
        print("PASS",kind,"actual ARM64 external symbols/typed ABI unchanged",len(typed_abi(out)),hashlib.sha256(out.read_bytes()).hexdigest())
