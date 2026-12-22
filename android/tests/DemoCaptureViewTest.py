"""Exercise the production capture scope with mocked engine and GL state."""
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[2]
demo = (root / "source/duke3d/src/demo.cpp").read_text()
begin = demo.index("struct DemoCaptureView")
scope = demo[begin:demo.index("struct DemoExport", begin)]
polymer = (root / "source/build/src/polymer.cpp").read_text()
begin = polymer.index("static void         polymer_prepareshadows(void)\n{")
shadows = polymer[begin:polymer.index("// RENDER TARGETS", begin)]
assert "GL_FRAMEBUFFER_BINDING_EXT, &parentFramebuffer" in shadows
assert "parentFramebuffer\n#else\n                                 0" in shadows
assert "xdim != target.width || ydim != target.height" in demo

source = """
using GLint = int;
using intptr_t = long long;
struct vec2_t { int x, y; };
struct DemoCaptureTarget {
    int width, height;
    unsigned framebuffer;
    struct { unsigned char buf[1]; unsigned char *data() { return buf; } } indexed;
};
int xdim = 2408, ydim = 1080, bytesperline = 2464;
int viewingrange = 101, yxaspect = 102, pub, pus;
int hudWidth, hudHeight, clearTarget, bound = 37, stackDepth;
intptr_t frameplace = 1234;
char offscreenrendering;
bool captureActive;
vec2_t windowxy1 = {3, 7}, windowxy2 = {2200, 930};
int viewportState[4] = {5, 6, 2408, 1080};
enum { GL_FRAMEBUFFER_BINDING_EXT, GL_VIEWPORT, GL_FRAMEBUFFER_EXT, GL_SCISSOR_TEST, GL_TRUE,
       GL_COLOR_BUFFER_BIT = 8, GL_DEPTH_BUFFER_BIT = 16, GL_STENCIL_BUFFER_BIT = 32,
       GL_SCISSOR_BIT = 64, NUMPAGES = 2 };
void glGetIntegerv(int attr, int *out) {
    if (attr == GL_FRAMEBUFFER_BINDING_EXT) *out = bound;
    else for (int i = 0; i < 4; ++i) out[i] = viewportState[i];
}
void glBindFramebufferEXT(int, int id) { bound = id; }
void glPushAttrib(int) { ++stackDepth; }
void glPopAttrib() { --stackDepth; }
void glDisable(int) {}
void glColorMask(int, int, int, int) {}
void glDepthMask(int) {}
void glStencilMask(unsigned) {}
void glClearColor(int, int, int, int) {}
void glClear(int) { clearTarget = bound; }
void glViewport(int x, int y, int w, int h) {
    viewportState[0] = x; viewportState[1] = y; viewportState[2] = w; viewportState[3] = h;
}
void buildgl_setViewport(int x, int y, int w, int h) { glViewport(x, y, w, h); }
void videoSetCaptureView(int w, int h, int stride, bool active) {
    xdim = w; ydim = h; bytesperline = stride; captureActive = active;
}
void G_UpdateScreenArea() {
    hudWidth = xdim; hudHeight = ydim;
    if (bound != 37) glViewport(0, 0, xdim, ydim);
}
void videoSetViewableArea(int x1, int y1, int x2, int y2) {
    windowxy1 = {x1, y1}; windowxy2 = {x2, y2};
}
void renderSetAspect(int range, int aspect) { viewingrange = range; yxaspect = aspect; }
""" + scope + """
int exercise(unsigned framebuffer) {
    DemoCaptureTarget target{1280, 720, framebuffer, {}};
    DemoCaptureView view(target);
    if (!captureActive || !offscreenrendering || xdim != 1280 || ydim != 720) return 1;
    if (hudWidth != 1280 || hudHeight != 720) return 2;
    if (framebuffer) {
        if (bound != int(framebuffer) || clearTarget != int(framebuffer) || bytesperline != 0) return 3;
    } else if (frameplace != reinterpret_cast<intptr_t>(target.indexed.data()) || bytesperline != 1280) return 4;
    windowxy1 = {1, 2}; windowxy2 = {11, 12};
    viewingrange = yxaspect = 999;
    return 0;
}
bool restored() {
    return !captureActive && !offscreenrendering && xdim == 2408 && ydim == 1080 &&
           bytesperline == 2464 && frameplace == 1234 && bound == 37 && stackDepth == 0 &&
           viewportState[0] == 5 && viewportState[1] == 6 &&
           viewportState[2] == 2408 && viewportState[3] == 1080 &&
           windowxy1.x == 3 && windowxy1.y == 7 && windowxy2.x == 2200 && windowxy2.y == 930 &&
           viewingrange == 101 && yxaspect == 102;
}
int main() {
    if (exercise(123) || !restored()) return 5;
    if (exercise(0) || !restored()) return 6;
    return 0;
}
"""

with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp)
    cpp, binary = temp / "capture.cpp", temp / "capture.exe"
    cpp.write_text(source)
    if len(sys.argv) > 2:
        obj = temp / "capture.obj"
        subprocess.run([sys.argv[1], "--target=x86_64-pc-windows-msvc", "-std=c++17", "-fno-stack-protector",
                        "-O1", "-c", str(cpp), "-o", str(obj)], check=True)
        subprocess.run([sys.argv[2], "-flavor", "link", "/entry:main", "/subsystem:console", "/nodefaultlib",
                        str(obj), "/out:" + str(binary)], check=True)
    else:
        subprocess.run([sys.argv[1], "-std=c++17", str(cpp), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("Native HUD received 1280x720; the capture scope restored the 2408x1080 drawable view and GL parent.")
