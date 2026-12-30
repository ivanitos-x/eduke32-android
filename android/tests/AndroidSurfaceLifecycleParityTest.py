"""Exhaustive replay of pre-extraction and shared-host surface event reducers."""
from pathlib import Path
import subprocess, sys, tempfile
root=Path(__file__).resolve().parents[2]
reference=Path(sys.argv[1])
compiler=sys.argv[2] if len(sys.argv)>2 else "cl"
def extract(path, signature):
    text=path.read_text(encoding="utf-8") if isinstance(path,Path) else path
    start=text.index(signature+"\n{")
    return text[start:text.index("\n}\n",start)+3]

def baseline(path):
    return subprocess.check_output(["git","show","225ec0e4c:"+path],cwd=reference,text=True)
before=extract(baseline("source/build/include/android_surface.inc"),"static void androidSurfaceEvent(Uint8 event)")
after=extract(root/"source/build/include/android_surface.inc","static void androidSurfaceEvent(Uint8 event)")
old_halt=extract(baseline("android/app/jni/android_host.cpp"),'extern "C" void AndroidUpdateMobileHalt(int *halted, Uint32 eventType)').replace('AndroidUpdateMobileHalt(','oldHalt(')
new_host=root/"android/app/jni/android_host.cpp"
host=extract(new_host,'extern "C" uint32_t AndroidSurfaceEventActions(Uint8 event, uint32_t policy)')
new_halt=extract(new_host,'extern "C" void AndroidUpdateMobileHalt(int *halted, Uint32 eventType)')
with tempfile.TemporaryDirectory(prefix="surface-event-",dir=Path(__file__).parent) as tmp:
    work=Path(tmp)
    cpp=work/"probe.cpp"
    source=['#include <cassert>\n#include <cstdio>\n#include <initializer_list>\n'
            '#include "android_surface_lifecycle.h"\n'
            'struct Size { int x,y; };\n',host,old_halt,new_halt]
    for name, defines in (("duke","#define EDUKE_ANDROID_DUKE_FRAME_GATE 1\n"),("sw","#define EDUKE_ANDROID_VOIDSW 1\n"),("nb","")):
        for flavor,body in (("before",before),("after",after)):
            source.extend([defines,f"namespace {name}_{flavor} {{\nSize sdl_resize; bool androidSurfacePending;\n",
                           body,"}\n", "#undef EDUKE_ANDROID_DUKE_FRAME_GATE\n#undef EDUKE_ANDROID_VOIDSW\n"])
    source.extend([r'''
int main() {
    unsigned windowCases=0, mobileCases=0;
'''])
    for name in ("duke","sw","nb"):
        b=name+"_before"
        a=name+"_after"
        source.append(f'''
    for(unsigned event=0;event<=255;++event)
    for(bool pending: {{false,true}})
    for(int w: {{0,320,-4}})
    for(int h: {{0,240,-2}}) {{
        {b}::sdl_resize = {a}::sdl_resize = {{w,h}};
        {b}::androidSurfacePending = {a}::androidSurfacePending = pending;
        {b}::androidSurfaceEvent(Uint8(event));
        {a}::androidSurfaceEvent(Uint8(event));
        assert({b}::sdl_resize.x=={a}::sdl_resize.x && {b}::sdl_resize.y=={a}::sdl_resize.y);
        assert({b}::androidSurfacePending=={a}::androidSurfacePending);
        ++windowCases;
    }}
''')
        # Replay both state machines across all focus/minimize/restore/resize
        # event sequences of length four, retaining previous state each step.
        source.append(f'''
    for(int seq=0;seq<8*8*8*8;++seq) {{
        Uint8 events[]={{SDL_WINDOWEVENT_FOCUS_LOST,SDL_WINDOWEVENT_FOCUS_GAINED,
          SDL_WINDOWEVENT_MINIMIZED,SDL_WINDOWEVENT_RESTORED,SDL_WINDOWEVENT_MAXIMIZED,
          SDL_WINDOWEVENT_SIZE_CHANGED,SDL_WINDOWEVENT_RESIZED,SDL_WINDOWEVENT_MOVED}};
        {b}::sdl_resize={a}::sdl_resize={{320,240}};
        {b}::androidSurfacePending={a}::androidSurfacePending=false;
        int v=seq;
        for(int step=0;step<4;++step,v/=8) {{
            {b}::androidSurfaceEvent(events[v%8]);
            {a}::androidSurfaceEvent(events[v%8]);
            assert({b}::sdl_resize.x=={a}::sdl_resize.x && {b}::sdl_resize.y=={a}::sdl_resize.y);
            assert({b}::androidSurfacePending=={a}::androidSurfacePending);
            ++windowCases;
        }}
    }}
''')
    source.append(r'''
    for(unsigned event=0;event<=65535;++event)
    for(int value: {-9,0,1,2}) {
        int old=value,now=value;
        oldHalt(&old,event);
        AndroidUpdateMobileHalt(&now,event);
        assert(old==now);
        ++mobileCases;
    }
    // Unrelated events must not dereference or write the state pointer.
    oldHalt(nullptr,SDL_APP_LOWMEMORY);
    AndroidUpdateMobileHalt(nullptr,SDL_APP_LOWMEMORY);
    printf("PASS %u exact surface events; %u exact mobile lifecycle transitions; null unrelated event untouched\n",windowCases,mobileCases);
}
''')
    cpp.write_text("\n".join(source),encoding="utf-8")
    exe=work/"probe.exe"
    subprocess.run([compiler,"/nologo","/std:c++17","/EHsc","/O2",
       "/I"+str(root/"source/build/include"),"/I"+str(reference/"android/SDL/include"),
       str(cpp),"/Fe:"+str(exe)],cwd=work,check=True)
    subprocess.run([exe],cwd=work,check=True)
