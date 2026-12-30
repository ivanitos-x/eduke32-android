"""Replay common current main and SW full frame code, keeping recovery local."""
from pathlib import Path
import sys, tempfile, subprocess
root=Path(__file__).resolve().parents[2]
active=Path(sys.argv[1])
compiler=sys.argv[2] if len(sys.argv)>2 else "cl"
def function(source, needle):
    start=source.index(needle+"\n{")
    return source[start:source.index("\n}\n",start)+3]
src=(root/"source/build/src/sdlayer.cpp").read_text()
old=(active/"source/build/src/sdlayer.cpp").read_text()
runtime=(active/"source/build/include/android_surface.inc").read_text()
fixture=(active/"android/tests/AndroidFrameAdmissionTest.py").read_text().split("fixture.write_text(r'''",1)[1].split("'''.replace",1)[0]
fixture=fixture.replace("#include <cstddef>", "#include <cstddef>\n#include <initializer_list>")
fixture=fixture.replace("void AndroidPublishTouchMode(){}", "unsigned androidDrawableGeneration=1;bool androidSurfacePending=false;\n"+function(runtime,"uint64_t AndroidDrawableFrame()")+"void AndroidPublishTouchMode(){}")
fixture=fixture.replace("void glFinish(){++finishes;lose(4);}", "void glFinish(){++finishes;lose(4);}\nvoid androidFinishFrame(char const*,uint64_t){glFinish();}")
fixture=fixture.replace("++updates;lose(9);return 0;", "++updates;lose(9);return loseAt==9 ? 1 : 0;")
fixture=fixture.replace("reset(0,regain,0,before,finish,sync);\n    videoShowFrame(0);assert(updates==1);",
                        "reset(0,regain,0,before,finish,sync);\n    videoShowFrame(0);assert(updates==1);\n"
                        "    reset(9,regain,0,before,finish,sync);videoShowFrame(0);assert(updates==1);")
fixture=fixture.replace("#ifdef TEST_SW\n    reset(1,regain,1,before,finish,sync);\n    videoShowFrame(0);assert(!glCalls&&!swaps&&!finishes&&!ui);\n#endif",
                        "#ifdef TEST_SW\n    reset(1,regain,1,before,finish,sync);\n    videoShowFrame(0);assert(!glCalls&&!swaps&&!finishes&&!ui);\n"
                        "#else\n    reset(0,regain,1,before,finish,sync);mobile_video_reset_pending=1;videoShowFrame(0);assert(!glCalls&&!swaps&&!finishes&&!ui);\n"
                        "    reset(0,regain,1,before,finish,sync);androidSurfacePending=true;videoShowFrame(0);assert(!glCalls&&!swaps&&!finishes&&!ui);androidSurfacePending=false;\n"
                        "    reset(0,regain,1,before,finish,sync);token=2;videoShowFrame(0);assert(!glCalls&&!swaps&&!finishes&&!ui);androidDrawableGeneration=2;videoShowFrame(0);assert(swaps==1);androidDrawableGeneration=1;\n#endif")
with tempfile.TemporaryDirectory(prefix="common-frame-",dir=Path(__file__).parent) as tmp:
    work=Path(tmp)
    for name in ("blood","sw"):
        (work/(name+".inc")).write_text(function(src,"void videoShowFrame(int32_t w)"))
        (work/(name+"-original.inc")).write_text(function(old,"void videoShowFrame(int32_t w)"))
    (work/"fixture.cpp").write_text(fixture)
    for name, flags in (("main",[]),("sw",["/DTEST_SW=1"])):
        result=[]
        for stage, extra in (("new",[]),("baseline",["/DBASELINE=1"])):
            exe=work/(name+"-"+stage+".exe")
            subprocess.run([compiler,"/nologo","/std:c++17","/EHsc","/O2","/I"+tmp,*flags,*extra,
                 str(work/"fixture.cpp"),"/Fe:"+str(exe)],cwd=work,check=True)
            result.append(subprocess.check_output([exe,"normal"],cwd=work))
            if stage=="new":
                subprocess.run([exe],cwd=work,check=True)
        assert result[0]==result[1],name
        print("PASS",name,"12 exact ordinary traces; epochs across GL/UI/software retry, native restored-generation admission")
