"""Generate the standalone old/new FBO realization regression from actual source.
Run with a C++17 compiler; the fixture models only deferred GLES backend state.
"""
from pathlib import Path
import argparse,subprocess,shutil
parser=argparse.ArgumentParser()
parser.add_argument("--output",required=True,type=Path)
parser.add_argument("--baseline",default="70a056ea492cd598bdb5b37a0a44f9c5722e116e")
a=parser.parse_args();root=Path(__file__).resolve().parents[2];a.output.mkdir(parents=True,exist_ok=True)
path="android/third_party/gl4es/src/gl/texture_params.c"
def extract(s):
    start=s.index("void realize_1texture(");end=s.index("\nvoid realize_textures(int drawing) {",start)
    return s[start:end]
old=subprocess.check_output(["git","show",a.baseline+":"+path],cwd=root,text=True)
(a.output/"realize_old.inc").write_text(extract(old),encoding="utf-8")
(a.output/"realize_new.inc").write_text(extract((root/path).read_text()),encoding="utf-8")
shutil.copyfile(root/"android/tests/Gl4esFboTextureRealizeTest.cpp",a.output/"fbo_realize_test.cpp")
