"""Generate a C++17 host comparison of native working-folder argument routing.

Run with stdout redirected to a temporary .cpp, compile with assertions enabled,
then run the binary. File, environment and engine calls are recording stubs.
"""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[2]
path = 'android/app/jni/main.cpp'
baseline = 'a75733368ba49c4344e3760b2e04b071642cff7a'
old = subprocess.check_output(['git', 'show', baseline + ':' + path], cwd=root, text=True)
new = (root/path).read_text()
start = '                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not load the BloodCM weapon variants module");\n        }\n'
end = '        if (preset == "bloodcm")\n        {\n            std::ifstream folderInput'
# Outside the working-folder conversion, keep filtering and fallback identical.
def filtering(src):
    return src[src.index('static int LaunchDuke('):src.index('    if(androidEmergencyStart) {', src.index('static int LaunchDuke('))]


assert filtering(old) == filtering(new)
assert old.split(end)[1].split('std::string migrationMarker')[0] == new.split(end)[1].split('std::string migrationMarker')[0]

print(r"""
#include <cassert>
#include <string>
#include <vector>
#include <cstring>
#include <utility>
using Trace = std::vector<std::string>;
Trace trace;
int g_bloodCMCompat, failure;
bool saf;
char const *lookup(char const *key) {
    trace.push_back(key);
    if (!strcmp(key, "EDUKE32_SAF_READ_TREE")) return saf ? "1" : nullptr;
    return failure == 1 ? nullptr : failure == 2 ? "" : "/private/profile";
}
#define getenv lookup
int chdir(char const *p) { trace.push_back(p); return failure==3; }
void unsetenv_stub(char const *p) { trace.push_back(p); }
#define unsetenv unsetenv_stub
#define SDL_ShowSimpleMessageBox(type,title,...) trace.push_back(title)
#define SDL_Log(label,dir) trace.push_back(dir)
std::string AndroidFindChild(std::string dir, std::string name) {
    trace.push_back(dir+"/"+name);
    if (name=="BloodCM.grp") return failure==4 ? "" : dir+"/BLOODCM.GRP";
    if (name=="bloodcm.con" && failure==5) return "";
    return dir+"/"+name;
}
int AndroidRunEngine(int n, char const **argv) {
    trace.push_back("engine");
    trace.insert(trace.end(),argv,argv+n);
    return 42;
}
""")
for name, src in [('before', old), ('after', new)]:
    print('int '+name+'''(std::string preset, std::string folder, bool androidEmergencyStart,
              std::string bloodcmWeaponModule, int argc, char **argv) {''')
    print(src.split(start)[1].split(end)[0])
    print('return -1; }')

print(r"""
int main() {
    for (auto game : {"duke3d","bloodcm","redneck","exhumed"})
    for (auto folder : {"", "/path with spaces"})
    for (bool tree : {false,true})
    for (bool safe : {false,true})
    for (auto module : {"", "/private/variants file.con"})
    for (int fail=0; fail<=5; ++fail)
    for (Trace args : {Trace{"SDL"}, Trace{"SDL","-map","space name.map"},
                       Trace{"SDL","-cfg","custom.cfg","-mx","extra.con","","-cfg","last.cfg"}}) {
        std::vector<char*> raw;
        for (auto &s:args) raw.push_back(s.data());
        raw.push_back(nullptr);
        auto run=[&](auto fn) {
            trace.clear(); g_bloodCMCompat=0; failure=fail; saf=tree;
            int rc=fn(game,folder,safe,module,int(args.size()),raw.data());
            trace.push_back(std::to_string(g_bloodCMCompat));
            return std::make_pair(rc,trace);
        };
        auto expected=run(before);
        auto actual=run(after);
        assert(expected==actual);
    }
}
""")
