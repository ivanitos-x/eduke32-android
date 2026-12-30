"""Prepare the pinned legacy Redneck presentation TU without editing its archive.

The old Redneck ELF reuses main-sdlayer.cpp.o from integrated-native-250, so
the current Build/SW and generated Blood gates do not apply to Redneck.
"""
from pathlib import Path
import hashlib
import argparse

SOURCE_SHA256 = "13f9e3e2c60dc493a9bfa167d74a837c09e09a6578be625062848a8723eb31e8"
OBJECT_SHA256 = "406c1f0f4ad7f3ed8f37643e9a98c31000b241cc4aa54227e6487b144b3464b9"

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def frame(source):
    start = source.index("void videoShowFrame(int32_t w)\n{")
    end = source.index("\n}\n", start) + 3
    return start, end, source[start:end]

def gate(source):
    start, end, f = frame(source)
    def once(old, new):
        nonlocal f
        if f.count(old) != 1:
            raise ValueError(f"Legacy frame admission anchor mismatch: {old}")
        f = f.replace(old, new)
    check = "if (SDL_AndroidDrawableToken() != frameToken) return;"
    once("    if (mobile_halted || !appactive) return;",
         "    if (mobile_halted || !appactive) return;\n"
         "    uint64_t const frameToken = SDL_AndroidDrawableToken();\n"
         "    if (!frameToken) return;")
    once("    androidApplyPendingMode();",
         f"    {check}\n    androidApplyPendingMode();\n    {check}")
    for mark in ("MP_GREEN", "MP_GREEN4"):
        label = "glFinish" if mark == "MP_GREEN" else "glFinish2"
        prev = f'            MICROPROFILE_SCOPEI("Engine", "{label}", {mark});\n            glFinish();'
        tail = f"\n#ifdef __ANDROID__\n            {check}\n#endif" if mark == "MP_GREEN4" else ""
        once(prev, prev.replace("            glFinish();",
             f"#ifdef __ANDROID__\n            {check}\n#endif\n            glFinish();") + tail)
    once("            androidTracePresent();",
         f"            {check}\n            androidTracePresent();\n            {check}")
    once("        if (r_glfinish == 1 && r_finishbeforeswap == 0 && vsync_renderlayer != 2)",
         f"#ifdef __ANDROID__\n        {check}\n#endif\n"
         "        if (r_glfinish == 1 && r_finishbeforeswap == 0 && vsync_renderlayer != 2)")
    once("        if (w != -1)", f"#ifdef __ANDROID__\n        {check}\n#endif\n        if (w != -1)")
    once("    if (offscreenrendering) return;",
         f"    if (offscreenrendering) return;\n#ifdef __ANDROID__\n    {check}\n#endif")
    once("    if (SDL_MUSTLOCK(sdl_surface)) SDL_LockSurface(sdl_surface);",
         f"#ifdef __ANDROID__\n    {check}\n#endif\n"
         "    if (SDL_MUSTLOCK(sdl_surface)) SDL_LockSurface(sdl_surface);")
    once("    if (SDL_UpdateWindowSurface(sdl_window))\n    {",
         f"#ifdef __ANDROID__\n    {check}\n#endif\n"
         "    if (SDL_UpdateWindowSurface(sdl_window))\n    {\n"
         f"#ifdef __ANDROID__\n        {check}\n#endif")
    once("        SDL_UpdateWindowSurface(sdl_window);",
         f"#ifdef __ANDROID__\n        {check}\n#endif\n        SDL_UpdateWindowSurface(sdl_window);")
    # The archived SDL headers have no token declaration; the actual linked
    # current SDL2 provides the C ABI. Keep all other archived headers intact.
    return source[:start] + (
        "#ifdef __ANDROID__\n"
        'extern "C" Uint64 SDLCALL SDL_AndroidDrawableToken(void);\n'
        "#endif\n") + f + source[end:]

def prepare(source, old_object, output):
    if digest(source) != SOURCE_SHA256 or digest(old_object) != OBJECT_SHA256:
        raise ValueError("Unrecognized archived Redneck source/object; do not guess a compiler replay")
    with output.open("x", encoding="utf-8", newline="\n") as stream:
        stream.write(gate(source.read_text(encoding="utf-8")))

if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("source", type=Path)
    ap.add_argument("old_object", type=Path)
    ap.add_argument("output", type=Path)
    args = ap.parse_args()
    prepare(args.source, args.old_object, args.output)
