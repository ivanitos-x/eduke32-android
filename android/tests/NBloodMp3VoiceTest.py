"""Exercise the shared decoder and the generated NBlood voice with silent MPEG frames."""
from pathlib import Path
import argparse
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--cfg', type=Path, required=True)
cfg = parser.parse_args().cfg
voice = (cfg/'nblood-mp3.cpp').read_bytes()
assert voice == (root/'source/audiolib/src/mp3.cpp').read_bytes()
mixer = (cfg/'nblood-multivoc.cpp').read_text()
for operation in ('MV_ReleaseMP3Voice', 'MV_SetMP3Position', 'MV_GetMP3Position'):
    assert sum('case FMT_MP3:' in line and operation in line for line in mixer.splitlines()) == 1

# Isolate only the mixer and device boundary. Link the real core decoder separately.
fixture = r"""
#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cstdint>
#include <cstdio>
#include <vector>
using std::min;
using std::max;
using fix16_t = int;
#define ALIGNED_FREE_AND_NULL(p) do { free(p); (p)=nullptr; } while (0)
#define ARRAY_SIZE(a) (sizeof(a)/sizeof(a[0]))
enum playbackstatus { NoMoreData, KeepPlaying };
enum { MV_NotInstalled=1, MV_InvalidFile, MV_NoVoices, FMT_MP3 };
struct VoiceNode {
    void *rawdataptr;
    uint32_t rawdatasiz, position, length;
    const char *sound;
    int channels, bits, priority, wavetype, handle;
    intptr_t callbackval;
    playbackstatus (*GetSound)(VoiceNode *);
    struct {const char *Start,*End; int Count;uint32_t Size;} Loop;
};
static bool MV_Installed=false, allow=false;
static VoiceNode current;
static int MV_SetErrorCode(int e){return -e;}
static VoiceNode *MV_AllocVoice(int, uint32_t size){
    if(!allow)return nullptr;
    assert(!current.rawdataptr);
    current={};current.rawdatasiz=size;current.rawdataptr=calloc(1,size);
    return &current;
}
static void MV_SetVoicePitch(VoiceNode *,int rate,int){assert(rate==44100);}
static void MV_SetVoiceMixMode(VoiceNode *){}
static void MV_SetVoiceVolume(VoiceNode *,int,int,int,int){}
static void MV_PlayVoice(VoiceNode *v){v->handle=19;}
#define EDUKE_CORE_CLIENT 1
#define __ANDROID__ 1
#include "nblood-mp3.cpp"
int main(){
    std::vector<char> frames(417*4,0);
    auto play=[&](int loop){return MV_PlayMP3(frames.data(),uint32_t(frames.size()),loop,0,0,100,100,100,10,65536,7);};
    assert(play(-1)==-MV_NotInstalled);
    MV_Installed=true;
    assert(play(-1)==-MV_InvalidFile);
    // MPEG-1 Layer III, 128 kbps, 44.1 kHz, zero-length spectral payloads.
    for(int i=0;i<4;++i){
        auto p=frames.data()+417*i;
        p[0]=char(0xff); p[1]=char(0xfb); p[2]=char(0x90);
    }
    assert(play(-1)==-MV_NoVoices);
    allow=true;
    for(int loop:{-1,0}){
        assert(play(loop)==19 && current.channels==2 && current.bits==16);
        assert(current.callbackval==7 && current.wavetype==FMT_MP3);
        for(int i=0;i<4;++i){
            assert(current.GetSound(&current)==KeepPlaying);
            assert(current.length==(1152u<<16));
            assert(std::all_of(current.sound,current.sound+4608,[](char b){return b==0;}));
        }
        assert(current.GetSound(&current)==(loop<0?NoMoreData:KeepPlaying));
        MV_SetMP3Position(&current,0);
        assert(MV_GetMP3Position(&current)==0);
        assert(current.GetSound(&current)==KeepPlaying);
        MV_ReleaseMP3Voice(&current);
        assert(!current.rawdataptr && !current.rawdatasiz);
    }
    puts("PASS shared MP3 decoder, invalid input, no voice, silent PCM, EOF, loop, seek and release");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    (d/'_multivc.h').write_text('')
    (d/'test.cpp').write_text(fixture)
    subprocess.run(['cl','/nologo','/EHsc','/std:c++17','/O2','/I'+str(d),'/I'+str(cfg.resolve()),
                    '/I'+str(root/'source/audiolib/src'),'test.cpp',str(root/'android/app/jni/core_mp3.cpp'),
                    '/Fe:test.exe'],cwd=d,check=True)
    subprocess.run([str(d/'test.exe')],cwd=d,check=True)
