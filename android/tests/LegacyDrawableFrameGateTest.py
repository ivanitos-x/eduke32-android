"""Compile the exact old/new legacy presentation functions against mocked SDL/GL."""
from pathlib import Path
import subprocess, sys, tempfile
from LegacyDrawableFrameGate import frame, gate, digest, SOURCE_SHA256
source = Path(sys.argv[1])
fixture_test = Path(sys.argv[2])
compiler = sys.argv[3] if len(sys.argv)>3 else "cl"
assert digest(source) == SOURCE_SHA256
original = source.read_text(encoding="utf-8")
before = frame(original)[2]
after = frame(gate(original))[2]
# Reuse the 307 host fixture's existing stubs and assertions, but exercise the
# full archived main function (no SW macros, no generated NBlood path).
text = fixture_test.read_text(encoding="utf-8").split("fixture.write_text(r'''",1)[1].split("'''.replace",1)[0]
text = text.replace("#include <cstddef>", "#include <cstddef>\n#include <initializer_list>")
text = text.replace("softsurface_blitBuffer(void*,uint32_t,size_t)", "softsurface_blitBuffer(void*,uint32_t)")
text = text.replace("#ifdef TEST_SW\n    reset(1", "#if 1\n    reset(1")
# Force both software retry and resize/no-drawable cases.
text = text.replace("++updates;lose(9);return 0;", "++updates;lose(9);return loseAt==9 ? 1 : 0;")
text = text.replace("reset(0,regain,0,before,finish,sync);\n    videoShowFrame(0);assert(updates==1);",
                    "reset(0,regain,0,before,finish,sync);\n    videoShowFrame(0);assert(updates==1);\n"
                    "    reset(9,regain,0,before,finish,sync);videoShowFrame(0);assert(updates==1);\n"
                    "    reset(0,regain,0,before,finish,sync);token=0;videoShowFrame(0);assert(!updates);")
with tempfile.TemporaryDirectory(prefix="legacy-frame-", dir=Path(__file__).parent) as temp:
    p=Path(temp)
    (p/"blood-original.inc").write_text(before)
    (p/"blood.inc").write_text(after)
    (p/"fixture.cpp").write_text(text)
    for name, flags in (("patched", []), ("baseline", ["/DBASELINE=1"])):
        exe=p/(name+".exe")
        subprocess.run([compiler,"/nologo","/std:c++17","/EHsc","/O2",*flags,"/I"+temp,
                        str(p/"fixture.cpp"),"/Fe:"+str(exe)],cwd=p,check=True)
    subprocess.run([p/"patched.exe"],cwd=p,check=True)
    base=subprocess.check_output([p/"baseline.exe","normal"],cwd=p)
    assert subprocess.check_output([p/"patched.exe","normal"],cwd=p)==base
    print("PASS legacy Redneck: 12 exact steady-state mode/UI call traces, 2 epoch transition types, 3 pacing modes, software retry blocked")
