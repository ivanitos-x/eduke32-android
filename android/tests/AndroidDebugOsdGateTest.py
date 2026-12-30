"""Source/preprocessor contract for Android-only debug OSD registration."""
from pathlib import Path
import subprocess, sys, tempfile

root = Path(__file__).resolve().parents[2]
nb = Path(sys.argv[1]).resolve()  # pinned NBlood source/build/src/baselayer.cpp
cmake = sys.argv[2]
clang = sys.argv[3]
gate = root / "android/app/jni/nblood_debug_osd.cmake"
main = (root / "source/build/src/baselayer.cpp").read_text(encoding="utf-8")
original = nb.read_text(encoding="utf-8")

with tempfile.TemporaryDirectory() as temp:
    folder = Path(temp)
    script = folder / "gate.cmake"
    generated = folder / "nblood-baselayer.cpp"
    script.write_text(
        'file(READ "${NB_SOURCE}" layer_contents)\n'
        'include("${GATE}")\n'
        'nblood_gate_debug_osd(layer_contents)\n'
        'file(WRITE "${OUTPUT}" "${layer_contents}")\n', encoding="utf-8")
    subprocess.run([cmake, "-DNB_SOURCE="+nb.as_posix(), "-DGATE="+gate.as_posix(),
                    "-DOUTPUT="+generated.as_posix(), "-P", script], check=True)
    candidate = generated.read_text(encoding="utf-8")

# NBlood transformation is intentionally only three directive lines; no code,
# symbols, call arguments or normal OSD registrations can change here.
before, after = original.splitlines(), candidate.splitlines()
assert len(before) == len(after)
changes = [(a,b) for a,b in zip(before,after) if a != b]
assert len(changes) == 3, changes
assert all(x.startswith(("#ifdef DEBUGGINGAIDS","#ifdef DEBUG_MASK_DRAWING",
                         "# ifdef DEBUGGINGAIDS")) and "DIAGNOSTICS" in y
           for x,y in changes)

markers = ('"debug1","debug counter"', '"debug2","debug counter"',
           '"debug_maskdrawmode", "Show mask draw orders"',
           'OSD_RegisterFunction("hicsetpalettetint"')

def snippets(text):
    lines = text.splitlines()
    result = []
    for marker in (markers[0],markers[2],markers[3]):
        indices = [i for i,line in enumerate(lines) if marker in line]
        assert len(indices) == 1
        start = indices[0]-1
        assert lines[start].startswith(("#if ", "# if "))
        end = next(i for i in range(indices[0], len(lines))
                   if lines[i] in ("#endif","# endif"))
        result.append("\n".join(lines[start:end+1]))
    assert 'OSD_RegisterFunction("glinfo"' in text
    return "\n".join(result)

legacy = ["-DDEBUGGINGAIDS=0", "-DDEBUG_MASK_DRAWING=1"]
android = "-D__ANDROID__=1"
tests = [
    ("Android Release", [android,"-DDIAGNOSTICS=0",*legacy], False),
    ("Android Debug", [android,"-DDIAGNOSTICS=1",*legacy], True),
    ("Android unset diagnostics", [android,*legacy], False),
    ("Desktop developer", legacy, True),
    ("Desktop developer with DIAGNOSTICS=0", ["-DDIAGNOSTICS=0",*legacy], True),
    ("Android Debug without legacy debugging aids", [android,"-DDIAGNOSTICS=1"],False),
]
for label,text in [("main/SW/legacy RR+Ex source",main), ("generated pinned NBlood",candidate)]:
    source = snippets(text)
    for name,flags,active in tests:
        result = subprocess.run([clang,"-x","c++","-E","-P",*flags,"-"],
                                input=source,text=True,check=True,capture_output=True).stdout
        for marker in markers:
            assert (marker in result) == active, (label,name,marker,result)
        print("PASS",label,name, "developer registrations", "ON" if active else "OFF")
print("PASS 12 preprocessing configurations; exact three NBlood guard edits; glinfo retained")
