"""Extract exact native GL loader oracles; compile and compare the production adapter."""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
repo = here.parents[1]
main_source = Path(sys.argv[1]).read_text(encoding="utf-8")
nb_source = Path(sys.argv[2]).read_text(encoding="utf-8")
compiler = sys.argv[3] if len(sys.argv)>3 else "cl"
def digest(s):
    return hashlib.sha256(s.encode()).hexdigest()

def file_loader(s):
    a=s.index("static int32_t loadkvx(")
    b=s.index("static int32_t loadkv6(", a)
    return s[a:b]

old=file_loader(main_source)
assert digest(old)=="cbf004a1f5e8d6bf95840c260cfe172255bae0b4b27ecf3afcd970dafe8ec501"
assert file_loader(nb_source)==old
a=nb_source.index("voxmodel_t *loadkvxfrombuf(")
b=nb_source.index("    voxmodel_t *const vm = vox2poly();", a)
nb=nb_source[a:b]
assert digest(nb)=="495efe17169911ff0dc2ae637896cb7fe5bd3a18723ca8677e9c56895c14a8eb"
old=old.replace("loadkvx(", "loadKVXVFSLegacy(", 1)
nb=nb.replace("voxmodel_t *loadkvxfrombuf(", "static int32_t loadKVXNBMemoryLegacy(",1).replace("return NULL;", "return -1;")
nb += "    Xfree(buffer);\n    return 0;\n}\n"
# Use the caller-selected checkout as scratch, not the system drive.
with tempfile.TemporaryDirectory(dir=repo) as tmp:
    work=Path(tmp)
    (work/"kvx-gl-oracle.inc").write_text(old+nb, encoding="utf-8")
    exe=work/"kvx-gl-parity.exe"
    command=[compiler,"/nologo","/std:c++17","/O2","/EHsc","/J",
             "/I"+str(repo/"source/build/include"),"/I"+str(work),
             str(here/"CommonKVXGLAdapterFixture.cpp"),
             str(repo/"android/app/jni/core_kvx_decoder.cpp"),"/Fe:"+str(exe)]
    subprocess.run(command, cwd=work,check=True)
    subprocess.run([str(exe)], cwd=work,check=True)
