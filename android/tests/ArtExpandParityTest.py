"""Run with Python 3 and cl or a C++17 compiler, optionally passing generated nblood-polymost.cpp."""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
compiler = sys.argv[1] if len(sys.argv)>1 else "c++"
renderer = Path(sys.argv[2]) if len(sys.argv)>2 else root/"source/build/src/polymost.cpp"
inc = root/"source/build/include"
def extract_branch(renderer):
    text = renderer.read_text(encoding="utf8")
    start = text.index("const int dofullbright")
    return text[start:text.index("\n        }\n\n        if (doalloc) glGenTextures", start)]



def function(path, signature):
    source = path.read_text(encoding="utf8")
    i = source.index(signature)
    return source[i:source.index("\n}", i)+2] + "\n"


with tempfile.TemporaryDirectory() as folder:
    work = Path(folder)
    h = (inc/"hightile.h").read_text()
    (work/"colors.inc").write_text(h[h.index("enum",h.index("// hictinting[].f")):h.index("static inline int32_t hicfxid")]
        + function(inc/"palette.h","static inline void bricolor(")
        + function(root/"source/build/src/hightile.cpp","void hictinting_applypixcolor("))
    fixture = root/"android/tests/CommonArtExpandParityTest.cpp"
    core = root/"android/app/jni/core_art_expand.cpp"
    expected_extended = None
    for android in (False, True):
        # Always compile the unchanged Build desktop branch as the oracle.
        # Compare a generated NBlood Android branch to the same oracle.
        (work/"branch.inc").write_text(extract_branch(renderer if android else root/"source/build/src/polymost.cpp"))
        exe = work/("test.exe" if sys.platform=="win32" else "test")
        if Path(compiler).name.lower() in ("cl","cl.exe"):
            args = [compiler,"/nologo","/J","/std:c++17","/EHsc","/O2","/I"+str(inc),"/I"+folder,"/Fe:"+str(exe)]
            if android: args += ["/D__ANDROID__",core]
        else:
            args = [compiler,"-std=c++17","-funsigned-char","-O2","-I",inc,"-I",work,"-o",exe]
            if android: args += ["-D__ANDROID__",core]
        subprocess.run(args+[fixture],cwd=work,check=True)
        trace = work/"trace"
        subprocess.run([exe,trace],cwd=work,check=True)
        digest = hashlib.sha256(trace.read_bytes()).hexdigest()
        print("Android" if android else "Desktop",digest,flush=True)
        if digest != "2ff6cc0002aa0ed9c6533c022dd08ee92bf4e59d1b93b473467db01db54c8ef0":
            raise SystemExit("ART trace differs from 239")
        subprocess.run([exe,trace,"extended"],cwd=work,check=True)
        with trace.open("rb") as f:
            extended = hashlib.file_digest(f, "sha256").hexdigest()
        print("Android" if android else "Desktop", "extended", extended, flush=True)
        if expected_extended is None:
            expected_extended = extended
        elif extended != expected_extended:
            raise SystemExit("Extended ART trace differs from desktop reference")
