// Exercises the actual Android SDL driver's lifetime against deterministic SDL stubs.
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <vector>
#include "android_pcm_ring.h"
#define __ANDROID__ 1
#define SDL_MAJOR_VERSION 2
#define SDL_INIT_AUDIO 0x10
#define AUDIO_S16SYS 0x8010
#define AUDIO_U8 8
#define AUDIO_S8 0x8008
#define UNREFERENCED_PARAMETER(x) (void)(x)
#define LOG_F(...) ((void)0)
#define VLOG_F(...) ((void)0)
#define Xstrdup(s) _strdup(s)
#define Xfree(p) std::free(p)
#define Bstrchr std::strchr
#define Bstrcasecmp _stricmp
#define DO_FREE_AND_NULL(p) do { std::free(p); p=nullptr; } while(0)
using Uint8=uint8_t;
using Uint32=uint32_t;
using SDL_AudioDeviceID=unsigned;
struct SDL_AudioSpec { int freq; unsigned format,channels,samples; void (*callback)(void*,Uint8*,int); void* userdata; };
static char toupperlookup[256];
static struct { int audio_buffer_size=768; } droidinfo;
static int refs, ownDevice, closes, quits, refills, pauseCalls, requestedSamples;
static bool failInit, failOpen, badChannels, badFormat, paused;
static SDL_AudioSpec callbackSpec;
static std::vector<char> order;
static int SDL_InitSubSystem(unsigned flag){assert(flag==SDL_INIT_AUDIO);order.push_back('I');if(failInit)return -1;++refs;return 0;}
static void SDL_QuitSubSystem(unsigned flag){assert(flag==SDL_INIT_AUDIO && refs>0 && !ownDevice);order.push_back('Q');--refs;++quits;}
static unsigned SDL_OpenAudioDevice(const char*,int,const SDL_AudioSpec *spec,SDL_AudioSpec *actual,int){
    assert(refs>0 && !ownDevice);order.push_back('O');if(failOpen)return 0;
    callbackSpec=*spec;*actual=*spec;requestedSamples=spec->samples;paused=true;ownDevice=7;
    if(badChannels)actual->channels=3;
    if(badFormat)actual->format=AUDIO_U8;
    return ownDevice;
}
static void SDL_CloseAudioDevice(unsigned id);
static void SDL_CloseAudio(){assert(!"legacy close must never be called");}
static void SDL_PauseAudioDevice(unsigned id,int p){assert(id==7 && ownDevice);paused=p!=0;++pauseCalls;}
static void SDL_LockAudioDevice(unsigned id){assert(id==7 && ownDevice);}
static void SDL_UnlockAudioDevice(unsigned id){assert(id==7 && ownDevice);}
static const char* SDL_getenv(const char*){return nullptr;}
static int SDL_setenv(const char*,const char*,int){return 0;}
static int SDL_GetNumAudioDrivers(){return 1;}
static const char* SDL_GetAudioDriver(int){return "mock";}
static const char* SDL_GetCurrentAudioDriver(){return "mock";}
static const char* SDL_GetAudioDeviceName(int,int){return "mock (device)";}
void SDLDrv_PCM_Shutdown();
void SDLDrv_PCM_StopPlayback();
#include "actual-sdl-driver.inc"
static char buffer[64];
static void refill(){++refills;for(int i=0;i<64;++i)buffer[i]=char(i+refills);}
static void SDL_CloseAudioDevice(unsigned id){
    assert(id==7 && ownDevice);order.push_back('C');
    // Model a callback completing during close: state must remain valid until return.
    if(!paused) {
        auto before=refills;
        assert(ring.valid());
        Uint8 out[4]={};callbackSpec.callback(callbackSpec.userdata,out,4);
        assert(out[0]!=0 && refills>=before);
    }
    paused=true;ownDevice=0;++closes;
}
static int init(){int rate=44100, channels=2;return SDLDrv_PCM_Init(&rate,&channels,nullptr);}
static void assertReleased(int expectedRefs){
    assert(refs==expectedRefs && !ownDevice && !Initialised && !Playing && !StartedSDL && !ring.valid());
#ifdef EDUKE_SDL_CAPTURE
    assert(!captureActive && captureRate==0 && captureChannels==0);
#endif
}
static void begin(){
    assert(SDLDrv_PCM_BeginPlayback(buffer,16,4,refill)==SDLErr_Ok);
    assert(Playing && !paused && ring.valid());
    Uint8 out[4];callbackSpec.callback(callbackSpec.userdata,out,4);
    for(int i=0;i<4;++i)assert(out[i]==Uint8(i+refills));
}
int main(){
    for(int i=0;i<256;++i)toupperlookup[i]=char(i);
    for(int external=0;external<2;++external){
        refs=external; order.clear();failInit=true;
        assert(init()==SDLErr_Error && SDLDrv_GetError()==SDLErr_InitSubSystem);
        assertReleased(external);assert(order==std::vector<char>{'I'});
        failInit=false;failOpen=true;order.clear();
        assert(init()==SDLErr_Error && SDLDrv_GetError()==SDLErr_OpenAudio);
        assertReleased(external);assert((order==std::vector<char>{'I','O','Q'}));
        failOpen=false;
        for(int fail=0;fail<2;++fail){
            badChannels=fail==0;badFormat=fail==1;order.clear();
            assert(init()==SDLErr_Error && SDLDrv_GetError()==SDLErr_OpenAudio);
            assertReleased(external);assert((order==std::vector<char>{'I','O','C','Q'}));
        }
        badChannels=badFormat=false;order.clear();
        assert(init()==SDLErr_Ok && refs==external+1 && ownDevice==7);
#ifdef EDUKE_SDL_DEFAULT_BUFFER
        assert(requestedSamples==512);
#else
        assert(requestedSamples==768);
#endif
        begin();
#ifdef EDUKE_SDL_CAPTURE
        int rate=0,channels=0;
        assert(SDLDrv_PCM_BeginCapture(rate,channels) && paused && rate==44100 && channels==2);
        Uint8 cap[4]{};SDLDrv_PCM_Capture(cap,4);assert(cap[0]!=0);
        SDLDrv_PCM_EndCapture();assert(!paused && !captureActive);
        assert(SDLDrv_PCM_BeginCapture(rate,channels) && paused);
        SDLDrv_PCM_Shutdown();assertReleased(external);
        SDLDrv_PCM_EndCapture();assertReleased(external);
        order.clear();assert(init()==SDLErr_Ok);begin();
#endif
        // Direct reinitialization while playing, the old callback is quiesced first.
        order.clear();assert(init()==SDLErr_Ok && refs==external+1);
        assert((order==std::vector<char>{'C','Q','I','O'}));
        assert(!Playing && !ring.valid() && paused);
        begin();SDLDrv_PCM_StopPlayback();assert(paused && !Playing);
        order.clear();SDLDrv_PCM_Shutdown();assertReleased(external);
        assert((order==std::vector<char>{'C','Q'}));
        order.clear();SDLDrv_PCM_Shutdown();assertReleased(external);assert(order.empty());
    }
    std::printf("PASS actual SDL wrapper: closes=%d quit=%d refills=%d pause=%d\n",closes,quits,refills,pauseCalls);
}
