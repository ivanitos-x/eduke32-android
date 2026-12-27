from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]
work=Path(__file__).resolve().parent
shared=root/'android/app/jni/shared_gl4es'
assert (root/'android/SDL').is_dir()
sdl=root/'android/SDL/src/video/android'
egl=(root/'android/SDL/src/video/SDL_egl.c').read_text()
start=egl.index('int SDL_EGL_SetErrorEx(')
end=egl.index('\n/* EGL implementation',start)
events=(sdl/'SDL_androidevents.c').read_text()
i=events.index('static SDL_bool android_replace_surface(')
j=events.index('\n#endif\n\n/*',events.index('static void android_egl_context_backup(SDL_Window *window)\n{',i))
with tempfile.TemporaryDirectory(dir=work) as folder:
 p=Path(folder)
 (p/'actual-egl-error.inc').write_text(egl[start:end])
 (p/'actual-restore.inc').write_text(events[i:j])
 i=events.index('#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT\nstatic void Android_PumpEvents_BlockingOnce(')
 j=events.index('\n#endif /* SDL_VIDEO_DRIVER_ANDROID */',i)
 (p/'actual-pumps.inc').write_text(events[i:j])
 layer=(root/'source/build/src/sdlayer.cpp').read_text()
 i=layer.index('int32_t handleevents_peekkeys(void)')
 j=layer.index('\n#ifdef __ANDROID__',i)
 (p/'actual-peekkeys.inc').write_text(layer[i:j])
 client=(shared/'client.h').read_text()
 stmt='static std::atomic<bool> privateInvalidatePending{false};'
 assert stmt in client
 i=client.index('static void AndroidDeferGL4ESInvalidation()')
 (p/'actual-invalidation.inc').write_text(stmt+'\n'+client[i:])

 (p/'unistd.h').write_text('// test _exit is mocked before inclusion\n')
 (p/'SDL_atomic.h').write_text('''typedef int SDL_SpinLock;
static void SDL_AtomicLock(SDL_SpinLock *p){assert(!guardLock);++guardLock;*p=1;}
static void SDL_AtomicUnlock(SDL_SpinLock *p){assert(guardLock==1);--guardLock;*p=0;}
''')
 compiler=sys.argv[1] if len(sys.argv)>1 else 'cl'
 exe=p/'test.exe'
 args=[compiler,'/nologo','/std:c++17','/EHsc','/O2','/I'+folder,'/I'+str(sdl),'/I'+str(shared),'/Fe:'+str(exe)]
 subprocess.run(args+[work/'SharedGl4esLifecycleTest.cpp'],cwd=p,check=True)
 subprocess.run([exe],cwd=p,check=True)
