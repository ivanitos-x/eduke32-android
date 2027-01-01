"""Deterministically delay decoder publication across the actual stop and shutdown paths."""
from pathlib import Path
import subprocess, tempfile

root = Path(__file__).resolve().parents[2]
audio = root/'source/audiolib/src'
src = (audio/'multivoc.cpp').read_text()
def function(text, signature):
    start = text.index(signature)
    return text[start:text.index('\n}', start)+2]+'\n'

for name in ['vorbis.cpp','xmp.cpp']:
    assert 'return MV_StartVoiceTask(voice,' in (audio/name).read_text()
code = r"""
#include <cassert>
#include <cstdio>
#include <mutex>
#include <future>
#include <chrono>
using namespace std::chrono_literals;
#define __ANDROID__ 1
#define FALSE false
#define ALIGNED_FREE_AND_NULL(x) x=nullptr
constexpr int MV_MAXVOICES=4, MV_MUSIC_PRIORITY=10, MV_Error=-1, MV_Ok=0, MV_NotInstalled=1, MV_NUMBEROFBUFFERS=2;
static std::promise<void> *waiting;
namespace async {
template<class T> struct shared_task {
    std::shared_future<T> future;
    bool valid()const{return future.valid();}
    bool ready()const{return future.wait_for(0s)==std::future_status::ready;}
    void wait()const{waiting->set_value();future.wait();}
};
template<class F> struct Task {
    std::future<int> f;
    shared_task<int> share(){return {f.share()};}
};
template<class F> Task<F> spawn(F f){return {std::async(std::launch::async,f)};}
}
struct VoiceNode {
    VoiceNode *next,*prev;int priority,handle;
    async::shared_task<int> task;
};
static VoiceNode VoiceList,VoicePool,*MV_Voices,**MV_Handles;
static int MV_MaxVoices;
static bool MV_Installed,driver;
static void *MV_MixBuffer[4];
static std::recursive_mutex pcm;
static thread_local int depth;
static void MV_Lock(){pcm.lock();assert(driver);++depth;}
static void MV_Unlock(){--depth;pcm.unlock();}
static int kills;
static void MV_Kill(int id,bool callback){
    assert(depth && callback && id==1);
    VoiceList.next=VoiceList.prev=&VoiceList;
    MV_Handles[0]=nullptr;++kills;
}
struct LL {static void Reset(VoiceNode *n){n->next=n->prev=n;}};
static void MV_StopPlayback(){assert(VoiceList.next!=&VoiceList && VoiceList.next->priority==MV_MUSIC_PRIORITY);}
static void SoundDriver_PCM_Shutdown(){assert(!depth);driver=false;}
static void MV_SetErrorCode(int){}
int MV_KillAllVoices(bool=true);
"""
code+=function((audio/'_multivc.h').read_text(),'template<class Init>\nstatic inline int MV_StartVoiceTask(')
for sig in ('static void MV_DrainVoiceStarts(', 'int MV_KillAllVoices(bool useCallBack)', 'int MV_Shutdown(void)'):
    code+=function(src,sig+'\n{' if sig.endswith(')') else sig)
code+=r"""
int main(){
    for(int scene=0;scene<100;++scene){
        for(bool music:{false,true}){
            VoiceNode voice{};VoiceNode *slots[]={&voice};
            voice.handle=1;voice.priority=music?MV_MUSIC_PRIORITY:1;
            MV_Handles=slots;MV_MaxVoices=1;MV_Installed=driver=true;
            LL::Reset(&VoiceList);kills=0;
            std::promise<void> arrived,release,draining;
            waiting=&draining;
            auto gate=release.get_future();
            int handle=MV_StartVoiceTask(&voice,[&]{
                arrived.set_value();gate.wait();
                MV_Lock();assert(voice.task.valid());
                VoiceList.next=VoiceList.prev=&voice;voice.next=voice.prev=&VoiceList;
                MV_Unlock();return MV_Ok;
            });
            assert(handle==1);arrived.get_future().wait();
            if(music) assert(MV_KillAllVoices()==0 && kills==0);
            auto stop=std::async(std::launch::async,[&]{return music?MV_Shutdown():MV_KillAllVoices();});
            assert(draining.get_future().wait_for(2s)==std::future_status::ready);
            assert(stop.wait_for(0s)!=std::future_status::ready);
            release.set_value();
            assert(stop.wait_for(2s)==std::future_status::ready && stop.get()==0);
            assert(music?(!driver && !MV_Installed && kills==0):(driver && kills==1));
        }
    }
    puts("PASS 100 scene stops and 100 shutdowns with delayed voice publication");
}
"""
with tempfile.TemporaryDirectory() as folder:
    d=Path(folder)
    (d/'test.cpp').write_text(code)
    subprocess.run(['cl','/nologo','/std:c++17','/EHsc','/O2','test.cpp'],cwd=d,check=True)
    subprocess.run([str(d/'test.exe')],cwd=d,check=True,timeout=30)
