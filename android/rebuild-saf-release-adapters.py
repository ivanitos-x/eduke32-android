"""Recompile 268-proven legacy SAF adapter inputs against clean Release CMake outputs.

The old RSPs are provenance, not build inputs: every object is rebuilt or mapped
to the current release compilation database. Only current shared libraries link.
"""
import argparse, ctypes, hashlib, json, os, re, subprocess
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor

def argv(s):
    f=ctypes.windll.shell32.CommandLineToArgvW
    f.restype=ctypes.POINTER(ctypes.c_wchar_p)
    n=ctypes.c_int(); p=f(s,ctypes.byref(n))
    try:return [p[i] for i in range(n.value)]
    finally:ctypes.windll.kernel32.LocalFree(p)

def norm(s):return str(s).replace("\\","/")
def q(s):return '"'+norm(s)+'"'
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
# Omit only known old main objects whose implementation already lives in
# libeduke_core. Keep all other legacy-local objects (including PCM).
LEGACY_SHARED_BUILD_UNITS = ("crc32.cpp", "fix16.cpp", "textfont.cpp", "smalltextfont.cpp")

def legacy_shared_build_unit(token):
    path=norm(token)
    if "CMakeFiles/main.dir/" not in path:
        return None
    for unit in LEGACY_SHARED_BUILD_UNITS:
        if path.endswith("/source/build/src/"+unit+".o"):
            return unit
    return None

KEYBOARD_HEADER_SHA = "4e2a4e6669314fa8694d65ffda02d8751ee6ba5d895490c9652ed95cf0e826a7"
LEGACY_KEYBOARD_PINS = {
    ("redneck","config"): "1b1ed4a9d364449bef59852d16b46162b1d1912648f8ce314a587780aaa0a1a2",
    ("redneck","osdcmds"): "7a8005e89de8f2097dda08a4f4c8d2627f6319467e932fbf3d34892fabbb3476",
    ("exhumed","config"): "e57ee3be880655a0ff470c9c6ad2d0c5e80b4cdeb589cc9cd60d4f5154368e12",
    ("exhumed","osdcmds"): "a073a7a874ef399c513fe737314a8377aab92eeec58eb954aa4fa78e554b367e",
}

def legacy_keyboard_source(reference, game, source):
    if sha(reference/"mact/include/keyboard.h") != KEYBOARD_HEADER_SHA:
        raise ValueError("Revalidate legacy keyboard header")
    if sha(source) != LEGACY_KEYBOARD_PINS[(game, source.stem)]:
        raise ValueError("Revalidate legacy keyboard source: "+str(source))
    contents=source.read_text(encoding="utf-8")
    if source.stem=="config":
        contents=contents.replace("for (; sctokeylut[match].key; match++)",
                                  "for (; match < ARRAY_SSIZE(sctokeylut); ++match)")
        contents=contents.replace('sctokeylut[match].key ? sctokeylut[match].key : "<?>"',
                                  'match < ARRAY_SSIZE(sctokeylut) ? sctokeylut[match].key : "<?>"')
    elif game=="redneck":
        contents=contents.replace("for (int i=0; sctokeylut[i].key; i++)",
                                  "for (int i=0; i < ARRAY_SSIZE(sctokeylut); i++)")
    return contents

def run(args,cwd,log):
    res=subprocess.run([str(x) for x in args],cwd=cwd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    log.write_bytes(res.stdout)
    if res.returncode:
        lines=res.stdout.decode("utf-8",errors="replace").splitlines()
        print(log.name,"failed", "\n".join([x for x in lines if "error:" in x][-8:] or lines[-10:]),flush=True)
        raise RuntimeError(str(log))

def main():
    from legacy_link_plan import validate_plan, verify_shared_font_compile_graph
    a=argparse.ArgumentParser()
    a.add_argument("--commands",required=True,type=Path)
    a.add_argument("--legacy-reference",required=True,type=Path)
    a.add_argument("--response-directory",required=True,type=Path)
    a.add_argument("--stage",required=True,type=Path)
    a.add_argument("--jobs",type=int,default=2)
    a.add_argument("--plan",action="store_true")
    a.add_argument("--compile-only",action="store_true")
    a.add_argument("--link-only",action="store_true")
    opt=a.parse_args()
    cfg=opt.commands.parent
    cache=(cfg/"CMakeCache.txt").read_text()
    assert re.search(r'^DIAGNOSTICS:BOOL=OFF$',cache,re.M) and re.search(r'^EDUKE_SHARED_GL4ES:BOOL=ON$',cache,re.M)
    assert re.search(r'^CMAKE_BUILD_TYPE:STRING=(Release|RelWithDebInfo)$',cache,re.M)
    lib=Path(re.search(r'^CMAKE_LIBRARY_OUTPUT_DIRECTORY:[^=]+=(.+)$',cache,re.M)[1].strip())
    rows=json.loads(opt.commands.read_text())
    verify_shared_font_compile_graph(rows)
    mainrows=[r for r in rows if "CMakeFiles/main.dir/" in norm(r["command"])]
    corerows=[r for r in rows if "CMakeFiles/eduke_core.dir/" in norm(r["command"])]
    def row_for(name,group="main",suffix=None):
        candidates=[r for r in (mainrows if group=="main" else corerows) if Path(r["file"]).name==name and (not suffix or norm(r["file"]).endswith(suffix))]
        if len(candidates)!=1:raise ValueError((name,group,suffix,[r["file"] for r in candidates]))
        return candidates[0]
    def obj(r):
        v=argv(r["command"]);return Path(r["directory"])/v[v.index("-o")+1]
    menu=row_for("menus.cpp",suffix="/source/duke3d/src/menus.cpp")
    compiler=Path(argv(menu["command"])[0])
    stage=opt.stage
    jobs={}
    plans={}
    def compile_job(game,source,legacy=False,row=None,include=None,palette=False,label=None):
        source=Path(source)
        if not source.is_file():raise FileNotFoundError(source)
        r=row or menu
        target=stage/"objects"/game/(label or (source.name+".o"))
        log=stage/"logs"/(game+"-"+target.name+".log")
        args=argv(r["command"])
        args=[v for v in args if v!="-DEDUKE_TEST_SHADE_RESUME_60=1"]
        if include:
            args=[v for v in args if not (v.startswith("-I") and norm(v).endswith("/source/duke3d/src"))]
            args[1:1]=["-iquote",str(include),"-I"+str(include)]
        if legacy:args[1:1]=["-DEDUKE_ANDROID_LEGACY_ADAPTER=1"]
        if palette:
            compat=include/"android_palette_compat.h"
            if not compat.is_file():raise FileNotFoundError(compat)
            args[1:1]=["-include",str(compat)]
        # Exact current source-specific diagnostics-off flag, not a Debug object.
        args=[v for v in args if not v.startswith("-DDIAGNOSTICS=")]
        args[1:1]=["-DDIAGNOSTICS=0"]
        assert "-DNDEBUG" in args
        args[args.index("-o")+1]=str(target)
        args[args.index("-c")+1]=str(source)
        for flag in ("-MF","-MT"):
            if flag in args:args[args.index(flag)+1]=str(target)+(".d" if flag=="-MF" else "")
        if target in jobs:
            assert jobs[target][0]==args
        jobs[target]=(args,Path(r["directory"]),log,source)
        return target
    special={"fixed-baselayer.cpp-main.o":"baselayer.cpp","main-engine.cpp.o":"engine.cpp",
        "hash-main.o":"core_hash_adapter.cpp","main-core_md4_adapter.cpp.o":"core_md4_adapter.cpp","new-main.o":"mdsprite.cpp",
        "fixed-osd.cpp-main.o":"osd.cpp","candidate-main.o":"polymer.cpp","main-sdlayer.cpp.o":"sdlayer.cpp",
        "main-vorbis.cpp.o":"vorbis.cpp","main-xa.cpp.o":"xa.cpp","main-imgui.cpp.o":"imgui.cpp",
        "main-imgui_draw.cpp.o":"imgui_draw.cpp","legacy-imgui_impl_opengl3.o":"imgui_impl_opengl3.cpp",
        "main-imgui_widgets.cpp.o":"imgui_widgets.cpp"}
    gamepath={"redneck":"rr","exhumed":"exhumed"}
    state_adapters={}
    for unit in ("colmatch", "tilepacker"):
        adapter_rows=[r for r in rows if f"CMakeFiles/eduke_{unit}_adapter.dir/" in norm(r["command"])
                      and Path(r["file"]).name==f"{unit}_adapter.cpp"]
        if len(adapter_rows)!=1:
            raise ValueError(f"Build exactly one {unit} adapter")
        state_adapters[unit]=obj(adapter_rows[0])
    for game,folder in gamepath.items():
        ref=opt.legacy_reference/folder/"src"
        response=opt.response_directory/(game+"-fixed.rsp")
        tokens=[x.strip('"') for x in re.findall(r'"[^"]*"|[^\s]+',response.read_text())]
        result=[]
        shared_build_skipped=set()
        state_replaced=set()
        for tok in tokens:
            state_unit=Path(tok).name.removesuffix(".cpp.o").removesuffix("_adapter")
            if state_unit in state_adapters:
                if (state_unit in state_replaced or "CMakeFiles/main.dir/" not in norm(tok)
                        or not norm(tok).endswith(f"/source/build/src/{state_unit}.cpp.o")):
                    raise ValueError((game,"Unexpected stateful object",tok))
                result.append(state_adapters[state_unit])
                state_replaced.add(state_unit)
                continue
            shared_build=legacy_shared_build_unit(tok)
            if shared_build is not None:
                if shared_build in shared_build_skipped:
                    raise ValueError("Duplicate legacy shared build object: "+shared_build)
                # Fail closed if the current core compile database lacks this unit.
                row_for(shared_build,"core",suffix="/source/build/src/"+shared_build)
                shared_build_skipped.add(shared_build)
                continue
            if tok.endswith(".so"):
                name=Path(tok).name
                if name=="eduke_core-combined.so":name="libeduke_core.so"
                assert name in ("libSDL2.so","libeduke_core.so","libeduke_gl4es.so","libeduke_menu.so"),name
                result.append(lib/name);continue
            if not tok.endswith(".o"):
                assert tok.startswith("-"),tok
                result.append(tok);continue
            old=Path(tok);name=old.name;oldnorm=norm(old)
            if "CMakeFiles/eduke_core.dir/" in oldnorm:
                assert name=="pcm_adapter.cpp.o"
                result.append(obj(row_for("pcm_adapter.cpp","core")));continue
            if "CMakeFiles/main.dir/" in oldnorm:
                assert name.endswith(".o")
                unit=name[:-2]
                suffix=None
                if "/source/" in oldnorm:
                    suffix="/source/"+oldnorm.rsplit("/source/",1)[1][:-2]
                try: chosen=row_for(unit,suffix=suffix)
                except ValueError:
                    # Preserve direct legacy copies from the proven response, but recompile
                    # from the current Release core when main now obtains the unit there.
                    chosen=row_for(unit,"core",suffix=suffix)
                    print("Legacy direct core object:",game,unit,flush=True)
                result.append(obj(chosen));continue
            if name in ("bootstrap.o","legacy-driver_sdl.o"):
                row=row_for("main.cpp",suffix="/android/app/jni/main.cpp") if name=="bootstrap.o" else row_for("driver_sdl.cpp",suffix="/source/audiolib/src/driver_sdl.cpp")
                result.append(compile_job("shared",row["file"],legacy=True,row=row,label=name));continue
            if name=="main.o":
                unit={"runtime-243":"glbuild.cpp","runtime-242":"polymost.cpp","runtime-245":"vfs.cpp"}[old.parent.name]
                result.append(obj(row_for(unit)));continue
            if name in special:
                result.append(obj(row_for(special[name])));continue
            stem=name[:-2]
            if old.parent.name==game+"-android-objects":
                source=ref/(stem if stem.endswith(".cpp") else stem+".cpp")
            elif old.parent.name=="keyboard":
                if stem not in (game+"-config",game+"-osdcmds"):
                    raise ValueError("Unrecognized staged keyboard object "+str(old))
                source=ref/(stem[len(game)+1:]+".cpp")
            elif game=="exhumed" and old.parent.name=="exhumed-map" and stem in ("map","gun","android-input"):
                source=ref/(stem+".cpp")
            elif old.parent.name in ("shared-menus","exhumed-menu","saf-adapters","menu-music","tile-inspector","redneck-input"):
                source=old.parent/(stem if stem.endswith(".cpp") else stem+".cpp")
            else:raise ValueError("Unmapped legacy object "+str(old))
            # Rebuild Redneck's shared input from the current canonical source,
            # retaining only the same death-screen hunks applied in shared-menus.
            if game=="redneck" and source.stem=="in_android":
                root=Path(__file__).resolve().parents[1]
                source=root/"android/migration-0.12/redneck-shared-input.cpp"
                if not opt.plan:
                    generated=stage/"redneck-input"/"in_android.cpp"
                    relative=generated.parent.resolve().relative_to(root).as_posix()
                    generated.parent.mkdir(parents=True,exist_ok=True)
                    generated.write_bytes(source.read_bytes().replace(b"\r\n",b"\n"))
                    (generated.parent/"in_android.h").write_bytes((source.parent/"in_android.h").read_bytes())
                    for patch in ("rednukem-death-prompt.patch","rednukem-death-camera.patch"):
                        args=["git","apply","--ignore-space-change","-p4","--directory="+relative,"--include="+relative+"/in_android.cpp",str(root/"android"/patch)]
                        subprocess.run(args[:2]+["--check"]+args[2:],cwd=root,check=True)
                        subprocess.run(args,cwd=root,check=True)
                    source=generated
            # Reapply native patches from pinned sources even with an archived RSP.
            if game=="exhumed" and source.stem in ("map","gun"):
                unit=source.stem
                digest,patch={
                    "map":("b4c7ee4bd84b4ffcd4637e8bba3514eea82e86b525bfee8bc8de8761b5778386","exhumed-map-gestures.patch"),
                    "gun":("30ead3106fc39d1aa01b6d47ea35cd37c5c1c34d38de53f5b1eca8f7e56d953f","exhumed-selection.patch"),
                }[unit]
                pinned=opt.legacy_reference/"exhumed/src"/(unit+".cpp")
                if sha(pinned)!=digest:
                    raise ValueError("Revalidate pinned Exhumed "+unit+" source")
                source=pinned
                if not opt.plan:
                    root=Path(__file__).resolve().parents[1]
                    generated=stage/"map-gestures"/pinned.name
                    relative=generated.parent.resolve().relative_to(root).as_posix()
                    generated.parent.mkdir(parents=True,exist_ok=True)
                    generated.write_bytes(pinned.read_bytes().replace(b"\r\n",b"\n"))
                    args=["git","apply","--ignore-space-change","-p4","--directory="+relative,str(root/"android"/patch)]
                    subprocess.run(args[:2]+["--check"]+args[2:],cwd=root,check=True)
                    subprocess.run(args,cwd=root,check=True)
                    source=generated
            elif game=="exhumed" and source.stem=="android-input":
                source=Path(__file__).resolve().parent/"migration-0.12/exhumed-android-input.cpp"
            if (game,source.stem) in LEGACY_KEYBOARD_PINS:
                contents=legacy_keyboard_source(opt.legacy_reference,game,source)
                if not opt.plan:
                    generated=stage/"keyboard"/game/source.name
                    generated.parent.mkdir(parents=True,exist_ok=True)
                    generated.write_text(contents,encoding="utf-8")
                    source=generated
            pal=(game=="exhumed" and source.stem in ("light","view","exhumed-view"))
            result.append(compile_job(game,source,include=ref,palette=pal,label=name))
        if shared_build_skipped!=set(LEGACY_SHARED_BUILD_UNITS):
            raise ValueError((game,"Missing legacy shared build objects",shared_build_skipped))
        if state_replaced != state_adapters.keys():
            raise ValueError((game,"Missing legacy stateful objects",state_adapters.keys()-state_replaced))
        assert len(result)+len(shared_build_skipped)==len(tokens)
        assert sum(Path(x).name=="libeduke_core.so" for x in result)==1
        # Read-only provenance/ownership guard shared with incremental Debug
        # RSP audits. It does not change the planned object list or link flags.
        provenance={target: job[3] for target,job in jobs.items()}
        checked=validate_plan(game,result,rows,lib,sources=provenance,planned=opt.plan)
        print("Validated legacy link plan:",json.dumps(checked,sort_keys=True),flush=True)
        plans[game]=result
    print("Mapped all legacy RSP entries; compile jobs",len(jobs),"link objects", {g:sum(str(x).endswith('.o') for x in v) for g,v in plans.items()},flush=True)
    if opt.plan:return
    stage.mkdir(parents=True,exist_ok=True)
    (stage/"logs").mkdir(exist_ok=True)
    for target in jobs:target.parent.mkdir(parents=True,exist_ok=True)
    manifest={str(target.relative_to(stage)):{"source":str(source),"sha256":sha(source),"flags":args} for target,(args,cwd,log,source) in jobs.items()}
    manifest_path=stage/"compile-manifest.json"
    if not opt.link_only:
        def task(target):
            args,cwd,log,source=jobs[target]
            run(args,cwd,log)
            assert target.is_file()
            return target.name
        with ThreadPoolExecutor(max_workers=max(1,min(4,opt.jobs))) as ex:
            for i,name in enumerate(ex.map(task,jobs),1):
                if i%10==0 or i==len(jobs):print("Compiled",i,"/",len(jobs),flush=True)
        manifest_path.write_text(json.dumps(manifest,indent=2),encoding="utf-8")
    else:
        assert json.loads(manifest_path.read_text(encoding="utf-8"))==manifest
        assert all(x.is_file() for x in jobs)
    if opt.compile_only:return
    outdir=stage.parent/"saf-adapters"/"arm64-v8a";outdir.mkdir(parents=True,exist_ok=True)
    for game,plan in plans.items():
        assert all(x.is_file() for x in plan if isinstance(x,Path)),[str(x) for x in plan if isinstance(x,Path) and not x.is_file()]
        rsp=stage/(game+"-release.rsp");rsp.write_text("\n".join(q(x) if isinstance(x,Path) else x for x in plan),encoding="utf-8")
        full=stage/("lib"+game+"-full.so");output=outdir/("lib"+game+".so")
        run([compiler,"--target=aarch64-none-linux-android24","@"+str(rsp),"-Wl,-soname,lib"+game+".so","-o",full],cfg,stage/"logs"/(game+"-link.log"))
        run([compiler.with_name("llvm-strip.exe"),"--strip-unneeded","-o",output,full],cfg,stage/"logs"/(game+"-strip.log"))
        print(game,output.stat().st_size,sha(output),flush=True)

if __name__=="__main__":main()
