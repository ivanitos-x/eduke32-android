"""Bit-exact all-entry pan table parity from actual pinned source."""
from pathlib import Path
import subprocess, sys, tempfile
root=Path(__file__).resolve().parents[2]
nb=Path(sys.argv[1]); stage=Path(sys.argv[2]); compiler=sys.argv[3] if len(sys.argv)>3 else "cl"
def body(path):
    text=path.read_text()
    i=text.index("static void MV_CalcPanTable(void)")
    j=text.index("\nvoid MV_SetVolume(int volume)",i)
    return text[i:j]
old=body(nb)
main=body(root/"source/audiolib/src/multivoc.cpp")
assert main.replace("#if defined(__ANDROID__)\n    AndroidMvBuildPanTableChecked(MV_PanTable);\n#else\n","").replace("\n#endif\n}","\n}")==old
with tempfile.TemporaryDirectory(dir=stage) as tmp:
    p=Path(tmp)
    (p/"old-pan.inc").write_text(old)
    exe=p/"test.exe"
    subprocess.run([compiler,"/nologo","/std:c++17","/EHsc","/O2","/I"+str(p),"/I"+str(root/"source/build/include"),"/Fe:"+str(exe),str(root/"android/tests/CommonPanTableParityTest.cpp"),str(root/"android/app/jni/core_pan_table.cpp")],cwd=p,check=True)
    subprocess.run([exe],cwd=p,check=True)
