"""Compare actual old/current pose call sites, bitwise GL operations and independent Build-space basis."""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile
here=Path(__file__).resolve().parent
repo=here.parents[1]
old=Path(sys.argv[1]).read_text(encoding="utf-8")
new=(repo/"source/build/include/polymer_voxel_draw.inc").read_text(encoding="utf-8")
compiler=sys.argv[2] if len(sys.argv)>2 else "cl"
helpers=old[old.index("static float swLegacyVoxelYaw"):old.index("static bool polymer_voxdraw_impl")]
old_body=old[old.index("    float const yFlip ="):old.index("    float const shade =")]
new_body=new[new.index("    bool originalWall = false;"):new.index("    float const shade =")]
sha=lambda s:hashlib.sha256(s.encode()).hexdigest()
assert sha(helpers)=="5823cd09f359b18cf5ee5655f98ea5f7aa706cc43c8affd78d42187eba9c79b0"
assert sha(old_body)=="49eba34ccf596232f14eff9ec807cbbf1fa33a2ae0729b7bed82eb2a2f06501f"
# Route and all GL material/state logic outside the five transforms must be unchanged.
assert old[old.index("    float const shade ="):]==new[new.index("    float const shade ="):]
for name in ("swLegacyVoxelYaw","swLegacyVoxelXRepeat"):
    helpers=helpers.replace(name,"old"+name)
    old_body=old_body.replace(name,"old"+name)
with tempfile.TemporaryDirectory(dir=repo) as tmp:
    work=Path(tmp)
    (work/"pose-old-helpers.inc").write_text(helpers,encoding="utf-8")
    (work/"pose-old-transform.inc").write_text(old_body,encoding="utf-8")
    (work/"pose-new-transform.inc").write_text(new_body,encoding="utf-8")
    for mode in ("TEST_STANDARD","TEST_SW","TEST_NB"):
        exe=work/(mode+".exe")
        subprocess.run([compiler,"/nologo","/std:c++17","/O2","/EHsc","/D"+mode,"/I"+str(repo/"source/build/include"),"/I"+str(work),str(here/"CommonPolymerVoxelFullPoseFixture.cpp"),"/Fe:"+str(exe)],cwd=work,check=True)
        subprocess.run([str(exe)],cwd=work,check=True)
