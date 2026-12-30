"""Prove RR and Exhumed can use the exact same current Duke SDL TU.

Reproduce both old 310 ELFs before changing a single input object. Use a
linker-local list for the extra AndroidDrawableFrame internal function, keeping
the legacy public ABI unchanged. Never edit or replace the active outputs.
"""
from pathlib import Path
import hashlib, json, re, subprocess, sys, zipfile
root=Path(sys.argv[1])
stage=Path(sys.argv[2])
stage.mkdir(parents=True,exist_ok=False)
build=root/"android/build"
legacy=build/"core-310-combined-legacy"
config=root/"android/app/.cxx/Debug/431k4g16/arm64-v8a"
record,=[r for r in json.loads((config/"compile_commands.json").read_text()) if Path(r["file"]).name=="sdlayer.cpp" and "-Dmain_EXPORTS" in r["command"]]
assert "-DEDUKE_ANDROID_DUKE_FRAME_GATE=1" in record["command"]
match=re.search(r" -o (.+?) -c ",record["command"])
original=config/match[1].strip('"')
llvm=Path(record["command"].split(" --target=")[0].strip('"')).parent
# Capture this already built TU once. The caller can continue producing 310.
obj=stage/"main-current-sdlayer.cpp.o"
if len(sys.argv)>3:
    patched=Path(sys.argv[3]).resolve()
    prefix,_,_=record['command'].rpartition(' -o ')
    with (stage/'native-compile.log').open('w') as log:
        subprocess.run(prefix+f' -iquote "{Path(record["file"]).parent}" -o "{obj}" -c "{patched}"',cwd=record['directory'],stdout=log,stderr=subprocess.STDOUT,check=True)
else:
    obj.write_bytes(original.read_bytes())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def run(tool,*args):
    return subprocess.check_output([str(llvm/tool),*map(str,args)],cwd=stage,text=True,stderr=subprocess.STDOUT)
def syms(p,flag,dyn=False):
    return {line.split()[-1].split("@")[0] for line in run("llvm-nm.exe",*(["-D"] if dyn else []),flag,"--extern-only",p).splitlines() if line.split()}
def needed(p):
    return set(re.findall(r'NEEDED.*?\[([^]]+)\]',run("llvm-readelf.exe","--dynamic",p)))
def datasyms(p):
    return {m[3]:(m[1],m[2]) for m in re.finditer(r"^\w+\s+([\da-f]+)\s+([BDRSCVW])\s+(\S+)$",
            run("llvm-nm.exe","-S","--extern-only","--defined-only",p),re.M)}
def link(game,rsp,stem,extra=()):
    full=stage/(stem+"-full.so")
    out=stage/(stem+".so")
    run("clang++.exe","--target=aarch64-none-linux-android24","@"+str(rsp),"-Wl,-soname,lib"+game+".so",*extra,"-o",full)
    run("llvm-strip.exe","--strip-unneeded","-o",out,full)
    return out
mapfile=stage/"hide-new-private.map"
mapfile.write_text("{ local: AndroidDrawableFrame; };\n")
# Compare baseline reproduction with immutable packaged 310 references.
# Keep original RSP library paths to avoid changing linker inputs.
with zipfile.ZipFile(build/"EDuke32-0.18.32-debug-310.apk") as apk:
    for game in ("redneck","exhumed"):
        tokens=(legacy/(game+"-310.rsp")).read_text().splitlines()
        old,=[x for x in tokens if x.strip('"').endswith("/main-sdlayer.cpp.o")]
        previous=Path(old.strip('"'))
        assert syms(obj,"--defined-only")==syms(previous,"--defined-only")|{"AndroidDrawableFrame"}
        assert datasyms(previous)==datasyms(obj)
        prev=syms(previous,"--undefined-only")
        new=syms(obj,"--undefined-only")
        print(game,"object import additions:", sorted(new-prev),flush=True)
        # The old objects/libraries retained by this replay must match exact
        # output; otherwise a concurrent mutable input changed, so stop.
        base_tokens=tokens
        baseline_rsp=stage/(game+"-baseline.rsp")
        baseline_rsp.write_text("\n".join(base_tokens)+"\n")
        baseline=link(game,baseline_rsp,game+"-before")
        expected=apk.read("lib/arm64-v8a/lib"+game+".so")
        assert baseline.read_bytes()==expected,("baseline differs; stop changing archived inputs",game,sha(baseline),hashlib.sha256(expected).hexdigest())
        print("PASS exact APK310 baseline",game,sha(baseline),flush=True)
        result_rsp=stage/(game+"-current-sdlayer.rsp")
        result_rsp.write_text("\n".join('"'+obj.as_posix()+'"' if x==old else x for x in base_tokens)+"\n")
        out=link(game,result_rsp,game+"-after",("-Wl,--version-script="+str(mapfile),))
        assert syms(out,"--defined-only",True)==syms(baseline,"--defined-only",True)
        assert needed(out)==needed(baseline)
        prev=syms(baseline,"--undefined-only",True)
        new=syms(out,"--undefined-only",True)
        assert prev<=new, sorted(prev-new)
        assert "SDL_AndroidDrawableToken" in new and "SDL_AndroidDrawableToken" in run("llvm-readelf.exe","--relocations","--wide",out)
        print("PASS current shared SDL object",game,"public ABI/NEEDED identical; new dynamic imports",sorted(new-prev),"bytes",out.stat().st_size-baseline.stat().st_size,"hash",sha(out),flush=True)
print("CURRENT OBJECT SHA256",sha(obj),flush=True)
