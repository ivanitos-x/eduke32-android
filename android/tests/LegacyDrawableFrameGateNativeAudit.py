"""Compile just the pinned legacy RR sdlayer TU and prepare a replacement RSP.

Do not overwrite the archived object, baseline ELF or active Gradle output.
Optional --link is for use only after the current build is finished.
"""
import argparse, json, re, subprocess, sys
from pathlib import Path
from LegacyDrawableFrameGate import prepare, digest, OBJECT_SHA256

ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument("archive", type=Path)
ap.add_argument("response", type=Path)
ap.add_argument("stage", type=Path)
ap.add_argument("--baseline-elf",type=Path)
ap.add_argument("--link",action="store_true")
a=ap.parse_args()
archive=a.archive.resolve()
source=archive/"source/build/src/sdlayer.cpp"
old=archive/"android/build/integrated-native-250/main-sdlayer.cpp.o"
tokens=a.response.read_text().splitlines()
target,=[x for x in tokens if x.strip('"').endswith("/main-sdlayer.cpp.o")]
assert Path(target.strip('"')).resolve()==old.resolve()
assert digest(old)==OBJECT_SHA256
sdl,=[Path(x.strip('"')) for x in tokens if x.strip('"').endswith("/libSDL2.so")]
records=json.loads((archive/"android/build/integrated-config-saf/compile_commands.json").read_text())
record,=[r for r in records if Path(r["file"]).resolve()==source.resolve() and "-Dmain_EXPORTS" in r["command"]]
prefix,sep,_=record["command"].rpartition(" -o ")
assert sep
compiler=Path(prefix.split(" --target=")[0].strip('"'))
llvm=compiler.parent
assert a.stage.is_absolute()
a.stage.mkdir(parents=True,exist_ok=False)
stage=a.stage
modified=stage/"legacy-rr-sdlayer.cpp"
after=stage/"main-sdlayer.cpp.o"
prepare(source,old,modified)
def run(tool,*args):
    return subprocess.check_output([str(llvm/tool),*map(str,args)],cwd=stage,text=True)
def syms(path, flag, dyn=False):
    return {line.split()[-1].split("@")[0] for line in
        run("llvm-nm.exe",*(["-D"] if dyn else []),flag,"--extern-only",path).splitlines() if line.split()}
assert "SDL_AndroidDrawableToken" in syms(sdl,"--defined-only",True),sdl
# The original TU's source-local quoted includes still resolve to the exact
# archive; preserve the configured include paths/options rather than using 309.
with (stage/"compile.log").open("w") as log:
    subprocess.run(prefix+f' -iquote "{source.parent}" -o "{after}" -c "{modified}"',
        cwd=record["directory"],stdout=log,stderr=subprocess.STDOUT,check=True)
assert syms(old,"--defined-only")==syms(after,"--defined-only")
prev=syms(old,"--undefined-only")
new=syms(after,"--undefined-only")
assert new-prev=={"SDL_AndroidDrawableToken"} and not prev-new,(new-prev,prev-new)
assert "SDL_AndroidDrawableToken" in run("llvm-objdump.exe","--reloc",after)
result=stage/"redneck-drawable.rsp"
result.write_text("\n".join('"'+after.as_posix()+'"' if x==target else x for x in tokens)+"\n")
print("PASS exact archived main compile options; existing SDL2 exports token; old defined ABI retained, one new imported token/relocations",flush=True)
print("OBJECT SHA256",digest(after),flush=True)
if a.link:
    assert a.baseline_elf and a.baseline_elf.is_file()
    full=stage/"libredneck-full.so"
    out=stage/"libredneck.so"
    run("clang++.exe","--target=aarch64-none-linux-android24","@"+str(result),
        "-Wl,-soname,libredneck.so","-o",full)
    run("llvm-strip.exe","--strip-unneeded","-o",out,full)
    assert syms(out,"--defined-only",True)==syms(a.baseline_elf,"--defined-only",True)
    def needed(path):
        return set(re.findall(r'NEEDED.*?\[([^]]+)\]',run("llvm-readelf.exe","--dynamic",path)))
    assert needed(out)==needed(a.baseline_elf)
    assert "SDL_AndroidDrawableToken" in syms(out,"--undefined-only",True)
    assert "SDL_AndroidDrawableToken" in run("llvm-readelf.exe","--relocations","--wide",out)
    print("PASS full RR ELF link, public ABI and dependency parity",digest(out),flush=True)
