"""Compare exact original Classic providers/remap behavior to the shared bounded adapters."""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile

here=Path(__file__).resolve().parent
repo=here.parents[1]
engine=Path(sys.argv[1]).read_text(encoding="utf-8")
tile=Path(sys.argv[2]).read_text(encoding="utf-8")
compiler=sys.argv[3]
roots=sys.argv[4:]
a=engine.index("void getVoxelColorMap(")
b=engine.index("int32_t qloadkvx(",a)
c=engine.index("void vox_clearid(",b)
remap=engine[a:b]
old=engine[b:c]
a=tile.index("void qloadvoxel(")
b=tile.index("void CalcPicsiz(",a)
nb=tile[a:b]
sha=lambda x:hashlib.sha256(x.encode()).hexdigest()
assert sha(remap)=="e94c6b84a0d5983dc4bf49be492b5d76c20451ffe2ba99565a9398161b9e765a"
assert sha(old)=="554596742f9b7c035fb4e2d1abfdd85f7777bdbfcad6821430eb3edb96b5329b"
assert sha(nb)=="85886f289b079290c913566e2004f702311fc9a7998e3074677b21eb1ff1148a"
old=old.replace("qloadkvx(", "qloadkvxLegacy(",1)
nb=nb.replace("qloadvoxel(", "qloadvoxelLegacy(",1)
with tempfile.TemporaryDirectory(dir=repo) as tmp:
    work=Path(tmp)
    (work/"kvx-classic-oracle.inc").write_text(remap+old+nb,encoding="utf-8")
    exe=work/"kvx-classic-parity.exe"
    subprocess.run([compiler,"/nologo","/std:c++17","/O2","/EHsc","/J","/I"+str(repo/"source/build/include"),
                    "/I"+str(work),str(here/"CommonKVXClassicAdapterFixture.cpp"),
                    str(repo/"android/app/jni/core_kvx_decoder.cpp"),"/Fe:"+str(exe)],cwd=work,check=True)
    subprocess.run([str(exe)]+roots,cwd=work,check=True)
