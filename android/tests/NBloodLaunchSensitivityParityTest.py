"""Compare NBlood's original launch settings reader with its shared CoreInput adapter."""
from pathlib import Path
import re
import subprocess
import tempfile
import os

root = Path(__file__).resolve().parents[2]
native = root / 'android/app/jni'
include = root / 'source/build/include'
source = (native / 'nblood_android.cpp').read_text()
candidate = re.search(r'void loadTouchSensitivity\(\)\s*\{.*?\n\}', source, re.S).group()
old = r"""
void loadTouchSensitivity()
{
    auto const *settings = std::getenv("EDUKE32_TOUCH_SETTINGS");
    if (!settings) return;
    if (auto *file = std::fopen(settings, "r"))
    {
        float pitch, yaw, move, strafe;
        int const read = std::fscanf(file, "%f %f %f %f", &pitch, &yaw, &move, &strafe);
        std::fclose(file);
        auto const valid = [](float value) { return value >= 1.f && value <= 9.f; };
        if (read == 4 && valid(pitch) && valid(yaw) && valid(move) && valid(strafe))
        {
            touchPitchSensitivity = pitch;
            touchYawSensitivity = yaw;
        }
    }
    SDL_Log("Android touch sensitivity: turn=%.1f look=%.1f", touchYawSensitivity, touchPitchSensitivity);
}
"""
prefix = r"""
#include "android_core_input.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <filesystem>
#include <fstream>
#include <vector>
#include <random>
#include <cstdarg>
static std::vector<std::string> logs;
static void SDL_Log(char const *fmt, ...)
{
    char buffer[128];
    va_list args; va_start(args,fmt); vsnprintf(buffer,sizeof(buffer),fmt,args); va_end(args);
    logs.emplace_back(buffer);
}
"""
def wrap(name, body):
    return f'namespace {name} {{ float touchYawSensitivity=5.f, touchPitchSensitivity=5.f;\n{body}\n}}\n'
fixture = r"""
static void env(char const *str) {
#ifdef _WIN32
    _putenv_s("EDUKE32_TOUCH_SETTINGS", str ? str : "");
#else
    if(str) setenv("EDUKE32_TOUCH_SETTINGS",str,1);
    else unsetenv("EDUKE32_TOUCH_SETTINGS");
#endif
}
int main() {
    unsigned checks=0;
    auto compare=[&](char const *path) {
        env(path); logs.clear(); baseline::loadTouchSensitivity(); auto const expected=logs;
        logs.clear(); candidate::loadTouchSensitivity();
        assert(expected==logs);
        assert(baseline::touchYawSensitivity==candidate::touchYawSensitivity);
        assert(baseline::touchPitchSensitivity==candidate::touchPitchSensitivity);
        ++checks;
    };
    compare(nullptr); assert(logs.empty());
    compare("missing-settings.cfg"); assert(logs.size()==1);
    compare("."); assert(logs.size()==1);
    std::vector<std::string> samples={"1 9 3 4","8 2 5 6 trailing","", "1", "1 2", "1 2 3", "foo", "3 4 bad 6",
        "0 2 3 4", "1 10 3 4", "1 2 0 4", "1 2 3 10", "nan 2 3 4", "1 inf 3 4",
        "-inf 2 3 4", "\t1.5\n8.25 4e0 8\r\n", "1 2 3 4\0ignored", "1e99 2 3 4", "1e-99 2 3 4"};
    std::mt19937 rng(322);
    for(unsigned i=0;i<2048;++i) {
        std::string s;
        for(unsigned j=0;j<4;++j) s+=std::to_string(int(rng()%150)-25)+ "e-1 ";
        samples.push_back(s);
    }
    for(auto const &text:samples){
        std::ofstream file("settings.cfg",std::ios::binary); file.write(text.data(),text.size()); file.close();
        compare("settings.cfg"); compare(nullptr); compare("missing-settings.cfg");
    }
    printf("PASS %u launch settings comparisons, retained values + exact log parity\n",checks);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    (work/'test.cpp').write_text(prefix + wrap('baseline', old) + wrap('candidate', candidate) + fixture)
    if os.name == 'nt':
        cmd=['cl','/nologo','/EHsc','/std:c++17','/O2','/I'+str(include),str(native/'core_input.cpp'),str(work/'test.cpp'),'/Fe:test.exe']
        exe=work/'test.exe'
    else:
        cmd=['c++','-std=c++17','-O2','-pthread','-I'+str(include),str(native/'core_input.cpp'),str(work/'test.cpp'),'-o','test']
        exe=work/'test'
    subprocess.run(cmd,cwd=work,check=True)
    subprocess.run([str(exe)],cwd=work,check=True)
