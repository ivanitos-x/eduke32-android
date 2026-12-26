"""Run with Python 3 and cl (Developer Prompt) or a C++17 compiler. No GL context needed."""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
compiler = sys.argv[1] if len(sys.argv)>1 else "c++"
renderer = Path(sys.argv[2]) if len(sys.argv)>2 else root/"source/build/src/polymost.cpp"
text = renderer.read_text(encoding="utf8")


def function(signature):
    i = text.index(signature)
    return text[i:text.index("\n}", i)+2] + "\n"


with tempfile.TemporaryDirectory() as folder:
    work = Path(folder)
    (work/"renderer.inc").write_text(function("static void fixtransparency(") + function("void uploadtexture("))
    fixture = root/"android/tests/CommonTextureMipParityTest.cpp"
    core = root/"android/app/jni/core_texture_mip.cpp"
    inc = root/"source/build/include"
    for android in ((True,) if renderer.name=="nblood-polymost.cpp" else (False, True)):
        exe = work/("test.exe" if sys.platform=="win32" else "test")
        if compiler in ("cl","cl.exe"):
            args = [compiler,"/nologo","/std:c++17","/EHsc","/O2","/I"+str(inc),"/I"+folder,"/Fe:"+str(exe)]
            if android: args += ["/D__ANDROID__",core]
        else:
            args = [compiler,"-std=c++17","-O2","-I",inc,"-I",work,"-o",exe]
            if android: args += ["-D__ANDROID__",core]
        subprocess.run(args+[fixture],cwd=work,check=True)
        trace = work/"trace"
        subprocess.run([exe,trace],cwd=work,check=True)
        result = trace.read_bytes()
        digest = hashlib.sha256(result).hexdigest()
        print("Android" if android else "Desktop",digest,flush=True)
        # Recorded from build 238 before extraction, including untouched padding.
        if digest != "da926bc327506be31e9433b8572221434466265f81adb5d37115959aa417b4dd":
            raise SystemExit("mip trace differs from 238")
