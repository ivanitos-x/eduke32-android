"""Run the actual Duke limiter against a synthetic clock on Windows x64.
Usage: python ShadeCadenceTest.py <NDK LLVM bin directory>
"""
import ctypes
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
tools = Path(sys.argv[1])


def function(path, signature):
    text = (root / "source/build" / path).read_text(encoding="utf8")
    start = text.index(signature)
    return text[start:text.index("\n}", start) + 2]


code = """
#define __ANDROID__ 1
using uint64_t = unsigned long long;
extern "C" int _fltused = 0;
static uint64_t now, g_frameDelay;
static int r_maxfps;
static double hz, refreshfreq;
uint64_t timerGetNanoTicks() { return now; }
uint64_t timerGetNanoTickRate() { return 1000000000; }
uint64_t tabledivide64(uint64_t n, int d) { return n/d; }
double AndroidGetDisplayRefreshRate() { return hz; }
void idle(int) {}
"""
code += function("include/baselayer.h", "static inline uint64_t calcFrameDelay(")
code += "\n" + function("src/baselayer.cpp", "int engineFPSLimit(bool const throttle)")
code += """
extern "C" __declspec(dllexport) int run(int cap, int panel, int rate, int menu) {
    r_maxfps = cap;
    hz = panel;
    now = 0;
    if (!rate) return engineFPSLimit(menu) && !g_frameDelay;
    auto step = timerGetNanoTickRate()/rate;
    if (engineFPSLimit(menu) || g_frameDelay != step) return 0;
    for (int i=1; i<=120; ++i) {
        now = i*step-1;
        if (engineFPSLimit(menu)) return 0;
        ++now;
        if (!engineFPSLimit(menu) || engineFPSLimit(menu)) return 0;
    }
    now += 90*step;
    return engineFPSLimit(menu) && !engineFPSLimit(menu)
        && r_maxfps == cap && refreshfreq == panel;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    (path / "test.cpp").write_text(code)
    for enabled in (False, True):
        flags = ["-DEDUKE_TEST_SHADE_60=1"] if enabled else []
        subprocess.run([tools / "clang.exe", "--target=x86_64-pc-windows-msvc",
                        "-O2", "-c", "test.cpp", "-o", "test.obj", *flags], cwd=tmp, check=True)
        subprocess.run([tools / "ld.lld.exe", "-flavor", "link", "/dll", "/noentry",
                        "/nodefaultlib", "/out:test.dll", "test.obj"], cwd=tmp, check=True)
        import _ctypes
        for cap, panel, normal in [(-2, 90, 0), (0, 90, 1000), (-1, 90, 90),
                                   (-1, 50, 50), (30, 90, 30), (59, 120, 59),
                                   (60, 90, 60), (120, 90, 120)]:
            for menu in (0, 1):
                rate = min(normal or 60, 60) if enabled else normal
                lib = ctypes.CDLL(str(path / "test.dll"))
                try:
                    if lib.run(cap, panel, rate, menu) != 1:
                        raise AssertionError((enabled, cap, panel, rate, menu))
                finally:
                    _ctypes.FreeLibrary(lib._handle)
    print("PASS: 32 pacing cases including missed frames, Auto and lower user caps")
