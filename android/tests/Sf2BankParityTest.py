"""Compare the real driver branches against Debug 314, with deterministic TSF and VFS doubles."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
audio = root / 'source/audiolib/src'
source = 'source/audiolib/src/driver_sf2.cpp'
original = subprocess.check_output(['git', 'show', '23357efa6:' + source], cwd=root, text=True)
candidate = (root / source).read_text()
init = 'int SF2Drv_MIDI_Init('
assert original[original.index(init):] == candidate[candidate.index(init):]


def region(text, start):
    return text[text.index(start):text.index(init)]


fixture = r'''
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "android_sf2_bank.h"
using namespace std;
#define __ANDROID__ 1
#define BMAX_PATH 256
#define Bsnprintf snprintf
#define Bstrcasecmp _stricmp
enum { SF2_Error = -1, SF2_Ok = 0, buildvfs_kfd_invalid = -1 };
using buildvfs_kfd = int;
struct tsf { int id; };
struct tsf_stream { void *fd; int *read, *skip; };
int sf2_stream_read, sf2_stream_skip;
tsf oldBank{1}, fileBank{2}, streamBank{3}, *sf2_synth;
int vfs, fileOK;
const char *home;
vector<string> events;
const char *env(const char *key) {
    events.push_back(string("env:") + key);
    return home;
}
int kopen4loadfrommod(const char *name, int mode) {
    events.push_back("open:" + to_string(mode) + ":" + name);
    return vfs ? 73 : -1;
}
void kclose(int fd) { events.push_back("close:" + to_string(fd)); }
tsf *tsf_load_filename(const char *path) {
    events.push_back(string("file:") + path);
    return fileOK ? &fileBank : nullptr;
}
void tsf_close(tsf *bank) { events.push_back("release:" + to_string(bank ? bank->id : 0)); }
tsf *tsf_load(tsf_stream *stream) {
    events.push_back("read:" + to_string(*static_cast<int *>(stream->fd)));
    return vfs == 2 ? &streamBank : nullptr;
}
#define VLOG_F(level, format, ...) events.push_back(format)
#define LOG_F(level, format, ...) events.push_back(format)
#define getenv env
#include "core_sf2_bank.cpp"
namespace prior {
@ORIGINAL@
}
namespace current {
@CANDIDATE@
}
#undef getenv

auto run(int (*load)(const char *), const char *name, bool active) {
    events.clear();
    sf2_synth = active ? &oldBank : nullptr;
    events.push_back("result:" + to_string(load(name)));
    events.push_back("bank:" + to_string(sf2_synth ? sf2_synth->id : 0));
    return events;
}
int main() {
    string suffix = "/.config/eduke32/GeneralUser GS SoftSynth v1.44.sf2";
    int count = 0;
    for (auto name : {"", "/absolute.sf2", "/generaluser.sf2", "generaluser.sf2",
                      "GeNeRaLuSeR.SF2", "GeneralUser GS SoftSynth v1.44.sf2",
                      "GENERALUSER GS SOFTSYNTH V1.44.SF2", "generaluser.sf2 ",
                      "mod/generaluser.sf2", "custom.sf2", "C:\\bank.sf2"})
    for (int len : {-1, 0, 1, 23, 254-int(suffix.size()), 255-int(suffix.size()),
                    256-int(suffix.size()), 255, 256, 1024})
    for (vfs = 0; vfs < 3; ++vfs)
    for (fileOK = 0; fileOK < 2; ++fileOK)
    for (bool active : {false, true}) {
        string dir(len < 0 ? 0 : len, 'x');
        home = len < 0 ? nullptr : dir.c_str();
        auto expected = run(prior::SF2_LoadBank, name, active);
        auto actual = run(current::SF2_LoadBank, name, active);
        if (actual != expected) {
            fprintf(stderr, "Mismatch name=%s len=%d vfs=%d file=%d active=%d\n",
                    name, len, vfs, fileOK, active);
            return 1;
        }
        ++count;
    }
    printf("PASS %d exact lookup, ownership, path, log and result traces\n", count);
}
'''
fixture = fixture.replace('@ORIGINAL@', region(original, 'static int SF2_LoadBank('))
fixture = fixture.replace('@CANDIDATE@', region(candidate, 'static int SF2_LoadVfsBank('))
with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    (work / 'test.cpp').write_text(fixture)
    subprocess.run(['cl', '/nologo', '/O2', '/EHsc', '/std:c++17', '/I' + str(audio),
                    '/I' + str(root / 'android/app/jni'), 'test.cpp'], cwd=work, check=True)
    subprocess.run([str(work / 'test.exe')], cwd=work, check=True)
