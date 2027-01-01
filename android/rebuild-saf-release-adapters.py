"""Build legacy SAF adapters against the current CMake compilation database.

Use --from-source for Debug or Release. The earlier --response-directory
Release workflow stays available for comparing archived plans.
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
KEYBOARD_HEADER_SHA = "4e2a4e6669314fa8694d65ffda02d8751ee6ba5d895490c9652ed95cf0e826a7"
LEGACY_KEYBOARD_PINS = {
    ("redneck","config"): "1b1ed4a9d364449bef59852d16b46162b1d1912648f8ce314a587780aaa0a1a2",
    ("redneck","osdcmds"): "7a8005e89de8f2097dda08a4f4c8d2627f6319467e932fbf3d34892fabbb3476",
    ("exhumed","config"): "e57ee3be880655a0ff470c9c6ad2d0c5e80b4cdeb589cc9cd60d4f5154368e12",
    ("exhumed","osdcmds"): "a073a7a874ef399c513fe737314a8377aab92eeec58eb954aa4fa78e554b367e",
}

LEGACY_GRPSCAN_PINS = {
    "redneck": "f489d4dba2202b95b70e65aabd68650ee908be67cf507fe19472448f9147fcbc",
    "exhumed": "d3c7518573bcb5249786207c90e4b7abeb1830c51d0276f904d55983357562e9",
}

def legacy_grpscan_source(reference, game):
    source = reference / ("rr" if game == "redneck" else "exhumed") / "src/grpscan.cpp"
    if sha(source) != LEGACY_GRPSCAN_PINS[game]:
        raise ValueError("Revalidate legacy group scanner: " + str(source))
    text = source.read_bytes()
    cache = b"    LoadGroupsCache();"
    stat = b"            if (Bfstat(fh, &st)) continue;"
    if text.count(cache) != 1 or text.count(stat) != 1:
        raise ValueError("Unexpected legacy group scanner anchors: " + game)
    return text.replace(cache, b'    if(!getenv("EDUKE32_SAF_READ_TREE"))LoadGroupsCache();').replace(
        stat, b"            if (Bfstat(fh, &st)) { close(fh); continue; }")

def legacy_keyboard_source(reference, game, source):
    if sha(reference/"mact/include/keyboard.h") != KEYBOARD_HEADER_SHA:
        raise ValueError("Revalidate legacy keyboard header")
    if sha(source) != LEGACY_KEYBOARD_PINS[(game, source.stem)]:
        raise ValueError("Revalidate legacy keyboard source: "+str(source))
    if game=="redneck" and source.stem=="config":
        from legacy_redneck_touch_source import config_source
        return config_source(reference,Path(__file__).resolve().parent).decode("utf-8")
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
    from legacy_link_plan import validate_plan, shared_build_routes, archive_build_route
    from legacy_menu_source import legacy_menu_source
    from legacy_redneck_selection_source import legacy_redneck_selection_source
    from legacy_music_source import legacy_music_source
    a=argparse.ArgumentParser()
    a.add_argument("--commands",required=True,type=Path)
    a.add_argument("--legacy-reference",required=True,type=Path)
    inputs=a.add_mutually_exclusive_group(required=True)
    inputs.add_argument("--response-directory",type=Path)
    inputs.add_argument("--from-source",action="store_true",help="Build from the pinned source tree without a previous response file or objects")
    a.add_argument("--stage",required=True,type=Path)
    a.add_argument("--jobs",type=int,default=2)
    mode=a.add_mutually_exclusive_group()
    mode.add_argument("--plan",action="store_true")
    mode.add_argument("--compile-only",action="store_true")
    mode.add_argument("--link-only",action="store_true")
    opt=a.parse_args()
    opt.commands=opt.commands.resolve()
    opt.legacy_reference=opt.legacy_reference.resolve()
    opt.stage=opt.stage.resolve()
    cfg=opt.commands.parent
    cache=(cfg/"CMakeCache.txt").read_text()
    debug=bool(re.search(r'^CMAKE_BUILD_TYPE:STRING=Debug$',cache,re.M))
    if debug:
        if not opt.from_source or not re.search(r'^DIAGNOSTICS:BOOL=ON$',cache,re.M):
            raise ValueError('Debug requires --from-source and diagnostics')
    elif not (re.search(r'^CMAKE_BUILD_TYPE:STRING=(Release|RelWithDebInfo)$',cache,re.M)
              and re.search(r'^DIAGNOSTICS:BOOL=OFF$',cache,re.M)):
        raise ValueError('Expected a diagnostics-off Release configuration')
    if not re.search(r'^EDUKE_SHARED_GL4ES:BOOL=ON$',cache,re.M):
        raise ValueError('Expected shared GL4ES')
    lib=Path(re.search(r'^CMAKE_LIBRARY_OUTPUT_DIRECTORY:[^=]+=(.+)$',cache,re.M)[1].strip())
    rows=json.loads(opt.commands.read_text())
    routes=shared_build_routes(rows)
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
    if opt.from_source and not opt.plan:
        expected=Path(__file__).resolve().parents[1]/'source/duke3d/src/menus.cpp'
        if Path(menu['file']).resolve()!=expected:
            raise ValueError("Configure the native targets in this checkout before compiling adapters")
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
        if not debug:
            args=[v for v in args if v!="-DEDUKE_TEST_SHADE_RESUME_60=1"]
        if debug and source.name=='tiles.cpp':
            args[1:1]=['-iquote',str(Path(r["file"]).parent)]
        if include:
            args=[v for v in args if not (v.startswith("-I") and norm(v).endswith("/source/duke3d/src"))]
            args[1:1]=["-iquote",str(include),"-I"+str(include)]
        if legacy:args[1:1]=["-DEDUKE_ANDROID_LEGACY_ADAPTER=1"]
        if palette:
            compat=include/"android_palette_compat.h"
            if not compat.is_file():raise FileNotFoundError(compat)
            args[1:1]=["-include",str(compat)]
        # Follow the selected CMake configuration for generated sources.
        args=[v for v in args if not v.startswith("-DDIAGNOSTICS=")]
        args[1:1]=["-DDIAGNOSTICS="+str(int(debug))]
        if ("-DNDEBUG" in args)==debug:raise ValueError("Unexpected adapter build flags")
        args[args.index("-o")+1]=str(target)
        args[args.index("-c")+1]=str(source)
        for flag in ("-MF","-MT"):
            if flag in args:args[args.index(flag)+1]=str(target)+(".d" if flag=="-MF" else "")
        if target in jobs:
            assert jobs[target][0]==args
        jobs[target]=(args,Path(r["directory"]),log,source)
        return target
    special={"fixed-baselayer.cpp-main.o":"baselayer.cpp","main-engine.cpp.o":"engine.cpp","legacy-multivoc.cpp.o":"multivoc.cpp",
        "hash-main.o":"core_hash_adapter.cpp","main-core_md4_adapter.cpp.o":"core_md4_adapter.cpp","new-main.o":"mdsprite.cpp",
        "fixed-osd.cpp-main.o":"osd.cpp","candidate-main.o":"polymer.cpp","main-sdlayer.cpp.o":"sdlayer.cpp",
        "main-vorbis.cpp.o":"vorbis.cpp","main-xa.cpp.o":"xa.cpp","main-imgui.cpp.o":"imgui.cpp",
        "main-imgui_draw.cpp.o":"imgui_draw.cpp","legacy-imgui_impl_opengl3.o":"imgui_impl_opengl3.cpp",
        "main-imgui_widgets.cpp.o":"imgui_widgets.cpp"}
    gamepath={"redneck":"rr","exhumed":"exhumed"}
    for game,folder in gamepath.items():
        ref=opt.legacy_reference/folder/"src"
        if opt.from_source:
            from legacy_source_plan import engine_plan,adapter_units,finish_plan,patched_source,PATCHED
            result=engine_plan(row_for,obj,compile_job,routes,stage,debug,opt.plan)
            tokens=[str(Path(folder)/label) for folder,label in adapter_units(game)]
        else:
            response=opt.response_directory/(game+"-fixed.rsp")
            tokens=[x.strip('"') for x in re.findall(r'"[^"]*"|[^\s]+',response.read_text())]
            result=[]
            routed=set()
        for tok in tokens:
            unit=None if opt.from_source else archive_build_route(tok,routes)
            if unit is not None:
                if unit in routed:
                    raise ValueError((game,"Duplicate archived shared Build object",unit))
                routed.add(unit)
                if routes[unit] is not None:
                    result.append(Path(routes[unit]))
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
            if "cmakefiles/eduke_core.dir/" in oldnorm.casefold():
                assert name=="pcm_adapter.cpp.o"
                result.append(obj(row_for("pcm_adapter.cpp","core")));continue
            if "cmakefiles/main.dir/" in oldnorm.casefold():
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
            if old.parent.name == "defs-cleanup" and name == game + "-defs.o":
                # Release already uses the current direct-main DEF parser; retain
                # its existing compile policy even when fed a staged Debug RSP.
                result.append(obj(row_for("defs.cpp",suffix="/source/build/src/defs.cpp")));continue
            if old.parent.name == "legacy-art-metadata" and name == "tiles.cpp.o":
                # Release already compiles current-main tiles (including ART metadata);
                # never link the specialized historical Debug object here.
                result.append(obj(row_for("tiles.cpp",suffix="/source/build/src/tiles.cpp")));continue
            if name in special:
                result.append(obj(row_for(special[name])));continue
            stem=name[:-2]
            if old.parent.name==game+"-android-objects":
                source=ref/(stem if stem.endswith(".cpp") else stem+".cpp")
                if opt.from_source and source.stem in PATCHED[game]:
                    contents=patched_source(game,source)
                    if not opt.plan:
                        source=stage/'patched'/game/source.name
                        source.parent.mkdir(parents=True,exist_ok=True)
                        source.write_bytes(contents)
            elif old.parent.name=="keyboard":
                if stem not in (game+"-config",game+"-osdcmds"):
                    raise ValueError("Unrecognized staged keyboard object "+str(old))
                source=ref/(stem[len(game)+1:]+".cpp")
            elif game=="exhumed" and old.parent.name=="exhumed-map" and stem in ("map","gun","android-input"):
                source=ref/(stem+".cpp")
            elif old.parent.name in ("shared-menus","exhumed-menu","saf-adapters","menu-music","tile-inspector","redneck-input"):
                source=old.parent/(stem if stem.endswith(".cpp") else stem+".cpp")
            else:raise ValueError("Unmapped legacy object "+str(old))
            if old.parent.name == "saf-adapters" and stem == game + "-grpscan":
                contents = legacy_grpscan_source(opt.legacy_reference, game)
                if opt.plan:
                    source = ref / "grpscan.cpp"
                else:
                    source = stage / "grpscan" / (game + "-grpscan.cpp")
                    source.parent.mkdir(parents=True, exist_ok=True)
                    source.write_bytes(contents)
            # Regenerate the actual menu unit from pinned source and the same
            # patch sequence used by the canonical full-access scripts.
            menu_dir,menu_name=(("shared-menus","menus.cpp") if game=="redneck" else ("exhumed-menu","menu.cpp"))
            if old.parent.name==menu_dir and name==("menus.o" if game=="redneck" else "menu.cpp.o"):
                contents=legacy_menu_source(opt.legacy_reference,game)
                if opt.plan:
                    source=ref/menu_name
                else:
                    source=stage/menu_dir/menu_name
                    source.parent.mkdir(parents=True,exist_ok=True)
                    source.write_bytes(contents)
            # Regenerate Redneck's sector from the same pinned source/patch
            # chain as Debug, so Release cannot silently retain the old scan.
            if game=="redneck" and name=="sector.o" and old.parent.name=="shared-menus":
                contents=legacy_redneck_selection_source(opt.legacy_reference)
                if opt.plan:
                    source=ref/"sector.cpp"
                else:
                    source=stage/"shared-menus"/"sector.cpp"
                    source.parent.mkdir(parents=True,exist_ok=True)
                    source.write_bytes(contents)
            # Regenerate exactly the previously linked music source so the
            # new common header is compiled without inheriting stale archives.
            music_dir,music_name,music_obj=(("menu-music","sounds.cpp","sounds.o") if game=="redneck"
                                            else ("exhumed-menu","cd.cpp","cd.cpp.o"))
            if old.parent.name==music_dir and name==music_obj:
                contents=legacy_music_source(opt.legacy_reference,game)
                if opt.plan:
                    source=ref/music_name
                else:
                    source=stage/music_dir/music_name
                    source.parent.mkdir(parents=True,exist_ok=True)
                    source.write_bytes(contents)
            # Rebuild Redneck's shared input from the current canonical source,
            # retaining only the same death-screen hunks applied in shared-menus.
            if game=="redneck" and source.stem=="in_android":
                from legacy_redneck_touch_source import current_input
                root=Path(__file__).resolve().parents[1]
                source=root/"android/migration-0.12/redneck-shared-input.cpp"
                contents=current_input(source.parent.parent)
                if not opt.plan:
                    generated=stage/"redneck-input"/"in_android.cpp"
                    generated.parent.mkdir(parents=True,exist_ok=True)
                    generated.write_bytes(contents)
                    (generated.parent/"in_android.h").write_bytes((source.parent/"in_android.h").read_bytes())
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
        if opt.from_source:
            finish_plan(result,lib,row_for,obj,stage,opt.plan)
        else:
            if routed!=routes.keys():
                raise ValueError((game,"Missing archived shared Build objects",routes.keys()-routed))
            assert len(result)+sum(value is None for value in routes.values())==len(tokens)
        assert sum(Path(x).name=="libeduke_core.so" for x in result)==1
        # Read-only provenance/ownership guard shared with incremental Debug
        # RSP audits. It does not change the planned object list or link flags.
        provenance={target: job[3] for target,job in jobs.items()}
        checked=validate_plan(game,result,rows,lib,sources=provenance,planned=opt.plan,
                              session_stage=stage,legacy_reference=opt.legacy_reference,
                              menu_stage=stage,selection_stage=stage,music_stage=stage,input_stage=stage)
        print("Validated legacy link plan:",json.dumps(checked,sort_keys=True),flush=True)
        plans[game]=result
    print("Mapped legacy units; compile jobs",len(jobs),"link objects", {g:sum(str(x).endswith('.o') for x in v) for g,v in plans.items()},flush=True)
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
        if json.loads(manifest_path.read_text(encoding="utf-8"))!=manifest or not all(x.is_file() for x in jobs):
            raise ValueError("Rebuild adapters before linking: missing object or changed source/flags")
    if opt.compile_only:return
    outdir=(stage if opt.from_source else stage.parent)/"saf-adapters"/"arm64-v8a";outdir.mkdir(parents=True,exist_ok=True)
    for game,plan in plans.items():
        missing=[str(x) for x in plan if isinstance(x,Path) and not x.is_file()]
        if missing:raise FileNotFoundError(f"{game} missing native link inputs: {missing}")
        rsp=stage/(game+("-debug.rsp" if debug else "-release.rsp"));rsp.write_text("\n".join(q(x) if isinstance(x,Path) or " " in str(x) else x for x in plan),encoding="utf-8")
        full=stage/("lib"+game+"-full.so");output=outdir/("lib"+game+".so")
        run([compiler,"--target=aarch64-none-linux-android24","@"+str(rsp),"-Wl,-soname,lib"+game+".so","-o",full],cfg,stage/"logs"/(game+"-link.log"))
        run([compiler.with_name("llvm-strip.exe"),"--strip-unneeded","-o",output,full],cfg,stage/"logs"/(game+"-strip.log"))
        print(game,output.stat().st_size,sha(output),flush=True)

if __name__=="__main__":main()
