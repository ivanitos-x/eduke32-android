"""Compile the exact SDL driver body with mock SDL and the actual PCM ring."""
from pathlib import Path
import subprocess, sys, tempfile
root=Path(__file__).resolve().parents[2]
work=Path(__file__).resolve().parent
src=root/"source/audiolib/src/driver_sdl.cpp"
compiler=sys.argv[1] if len(sys.argv)>1 else "cl"
stage=Path(sys.argv[2]) if len(sys.argv)>2 else work
with tempfile.TemporaryDirectory(dir=stage) as folder:
    p=Path(folder)
    # Only remove project headers, not conditional capture configuration or function bodies.
    lines=src.read_text().splitlines()
    (p/"actual-sdl-driver.inc").write_text("\n".join(line for line in lines if not line.lstrip().startswith("#include"))+"\n")
    for macro in ("", "EDUKE_ANDROID_LEGACY_ADAPTER=1", "EDUKE_SDL_DEFAULT_BUFFER=1", "EDUKE_ANDROID_VOIDSW=1"):
        defines=(["/D"+macro] if macro else [])
        exe=p/"test.exe"
        args=[compiler,"/nologo","/std:c++17","/EHsc","/O2",*defines,"/I"+str(p),"/I"+str(root/"source/build/include"),"/Fe:"+str(exe),str(work/"SdlAudioLifecycleTest.cpp"),str(root/"android/app/jni/core_pcm_ring.cpp")]
        subprocess.run(args,cwd=p,check=True)
        subprocess.run([exe],cwd=p,check=True)
