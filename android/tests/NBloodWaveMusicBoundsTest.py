"""Synthetic test of exact generated NBlood song/WAV call and callback.
Pass --sound and --formats paths from CMake; run inside MSVC compiler shell."""
from pathlib import Path
import argparse, os, subprocess, tempfile
root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--sound',required=True,type=Path)
p.add_argument('--formats',required=True,type=Path)
args=p.parse_args()
def extract(src,a,b):
    i=src.index(a);return src[i:src.index(b,i)]
song=extract(args.sound.read_text(), 'int sndPlaySong(const char *songName, bool bLoop)', 'bool sndIsSongPlaying(void)')
generated=args.sound.read_text()
refresh=generated[generated.index('void AndroidRefreshMusic()\n{'):]
refresh=refresh[:refresh.index('\n}')+2]
fmt=args.formats.read_text()
getwav=extract(fmt,'static playbackstatus MV_GetNextWAVBlock(VoiceNode *voice)','static playbackstatus MV_GetNextVOCBlock')
playwav=extract(fmt,'int MV_PlayWAV(char *ptr, uint32_t length,','int MV_PlayVOC3D(')
assert song.count('FX_Play(pNewSongPtr, nNewSongSize, bLoop ? 0 : -1, 0, 0, MusicVolume')==1
assert 'AndroidWavParseMetadata(ptr, length, &metadata)' in playwav
prefix=r"""
#include "android_wav_metadata.h"
#include "android_music_candidates.h"
#define Bstrcasecmp _stricmp
static bool enabled=false;
static bool AndroidMusicMp3Enabled(){return enabled;}
#include <vector>
static std::vector<std::string> replacements;
#include <vector>
#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <climits>
using std::min;
using fix16_t=int;
constexpr int BMAX_PATH=260,MUSIC_Ok=0,FX_Ok=0,FX_MUSIC_PRIORITY=100,fix16_one=65536;
constexpr int MV_Error=-1,MV_InvalidFile=-2,MV_NoVoices=-3,FMT_WAV=3;
constexpr bool MV_Installed=true;
#define EDUKE32_PREDICT_FALSE(x) (x)
#define OSD_ERROR ""
#define Bmemcmp std::memcmp
static void Bstrncpyz(char *out,const char *in,size_t len){std::strncpy(out,in,len);out[len-1]=0;}
static void OSD_Printf(const char *,...){}
#define LOG_F(...)
static bool AndroidProbeEnabled(){return false;}
int MusicVolume=127,MusicToggle=1;
struct DICTNODE{int size;};
static DICTNODE rffSong{4};
static bool rffAvailable=false;
static int rffLookups=0,rffLoads=0;
static const char *requestedTrack=nullptr;
static const char *FakeGetEnv(const char *key){assert(!strcmp(key,"EDUKE_SESSION_TRACK"));return requestedTrack;}
#define getenv FakeGetEnv
struct Resource{
 DICTNODE *Lookup(const char *,const char *type){assert(!strcmp(type,"MID"));++rffLookups;return rffAvailable?&rffSong:nullptr;}
 void Load(DICTNODE *node,char *out){assert(node==&rffSong);++rffLoads;memcpy(out,"MThd",4);}
}gSoundRes;
DICTNODE *hSong;char *pSongPtr=nullptr;int nSongSize=0;bool bWaveMusic=false;int nWaveMusicHandle=-1;
static int stops=0,midiStops=0,midiPlays=0,closes=0,fxCalls=0;
static std::vector<unsigned char> vfs;static int reportedSize,readOverride=-2;
static size_t allocated=0,physical=0;static char *last=nullptr;static bool rejectVoice=false;
static uint32_t fxLen;static int fxLoop,fxEnd;
static int explicitOpens=0,implicitOpens=0,explicitResult=1,implicitResult=1;
static int kopen4loadfrommod(const char *path,int mode){assert(mode==0);if(!requestedTrack){replacements.push_back(path);return explicitResult;}
assert(!strcmp(path,requestedTrack));++explicitOpens;return explicitResult;}
static int S_OpenAudio(const char *,int mode,int music){assert(mode==0 && music==1);++implicitOpens;return implicitResult;}
static int32_t kfilelength(int){return reportedSize;}
static int kread(int,char *out,int n){if(readOverride!=-2)return readOverride;int k=(int)min<size_t>(n,vfs.size());assert((size_t)k<=physical);memcpy(out,vfs.data(),k);return k;}
static void kclose(int){++closes;}
static void *Xaligned_alloc(int,size_t n){allocated=n;physical=min<size_t>(n,1u<<20);last=(char *)malloc(physical);assert(last);return last;}
template<class T> static void freeNull(T *&p){free(p);p=nullptr;}
#define ALIGNED_FREE_AND_NULL(x) freeNull(x)
static void MUSIC_SetVolume(int){}
static int MUSIC_PlaySong(char *,int,bool){++midiPlays;return MUSIC_Ok;}
static void MUSIC_StopSong(){++midiStops;}
static void FX_StopSound(int h){assert(h==nWaveMusicHandle);++stops;}
enum playbackstatus{NoMoreData,KeepPlaying};
struct VoiceNode{
 int wavetype,bits,channels,priority,handle;playbackstatus (*GetSound)(VoiceNode *);
 uint8_t *rawdataptr;uint32_t rawdatasiz,position,BlockLength,length;const char *NextBlock,*sound;intptr_t callbackval;
 struct{const char *Start,*End;int Count;uint32_t Size;}Loop;
};
struct riff_header{uint32_t fields[4],format_size;};
struct format_header{uint32_t nSamplesPerSec;uint16_t nChannels,nBitsPerSample;};
struct data_header{uint32_t id,size;};
static_assert(sizeof(riff_header)==20 && sizeof(data_header)==8);
static VoiceNode voice;
static VoiceNode *MV_AllocVoice(int){if(rejectVoice)return nullptr;voice={};voice.handle=7;return &voice;}
static int MV_SetErrorCode(int e){return e;}
static void MV_SetVoicePitch(VoiceNode *,int,int){}
static void MV_SetVoiceVolume(VoiceNode *,int,int,int,int){}
static void MV_PlayVoice(VoiceNode *){}
"""
fx=r"""
static int FX_Play(char *ptr,uint32_t len,int loopstart,int loopend,int pitch,int vol,int left,int right,int priority,fix16_t volume,intptr_t callback)
{
 ++fxCalls;fxLen=len;fxLoop=loopstart;fxEnd=loopend;
 assert(ptr==last && len==allocated && len<=physical);
 if(len<16 || memcmp(ptr,"RIFF",4) || memcmp(ptr+8,"WAVE",4))return -1;
 return MV_PlayWAV(ptr,len,loopstart,loopend,pitch,vol,left,right,priority,volume,callback);
}
"""
mp3=r"""
static int mp3Calls=0,mp3Loop=0;
static int MV_PlayMP3(char *ptr,uint32_t len,int loop,int end,int pitch,int vol,int left,int right,int priority,fix16_t volume,intptr_t callback){
 assert(ptr==last && len==allocated && len<=physical && callback==(intptr_t)&nWaveMusicHandle);
 assert(!end && !pitch && vol==MusicVolume && left==vol && right==vol && priority==FX_MUSIC_PRIORITY && volume==fix16_one);
 ++mp3Calls;mp3Loop=loop;return rejectVoice?-1:12;
}
"""
mp3+=(root/'android/app/jni/nblood_music_mp3.inc').read_text()
main=r"""
static void le(std::vector<unsigned char>&b,size_t p,uint32_t v,int n){for(int i=0;i<n;++i)b[p+i]=(v>>(8*i))&255;}
static std::vector<unsigned char> wav(){
 std::vector<unsigned char>b(108,0);memcpy(b.data(),"RIFF",4);le(b,4,100,4);memcpy(b.data()+8,"WAVEfmt ",8);le(b,16,16,4);
 le(b,20,1,2);le(b,22,1,2);le(b,24,8000,4);le(b,28,8000,4);le(b,32,1,2);le(b,34,8,2);
 memcpy(b.data()+36,"data",4);le(b,40,64,4);std::fill(b.begin()+44,b.end(),128);return b;
}
static void input(std::vector<unsigned char>b){vfs=std::move(b);reportedSize=(int)vfs.size();readOverride=-2;}
int main(){
 input(wav());assert(sndPlaySong("synthetic",false)==0 && fxLen==108 && fxLoop==-1 && fxEnd==0);
 assert(voice.rawdatasiz==108 && !voice.Loop.Start && voice.GetSound(&voice)==KeepPlaying && voice.length==(64u<<16));
 assert(voice.GetSound(&voice)==NoMoreData && pSongPtr==last && nSongSize==108 && bWaveMusic);
 assert(stops==0 && midiStops==1 && closes==1 && fxCalls==1);
 input(wav());assert(sndPlaySong("synthetic",true)==0 && fxLen==108 && fxLoop==0 && fxEnd==0);
 assert(voice.Loop.Start==pSongPtr+44 && voice.Loop.Size==64);
 assert(voice.GetSound(&voice)==KeepPlaying && voice.sound==pSongPtr+44);
 assert(voice.GetSound(&voice)==KeepPlaying && voice.sound==pSongPtr+44);
 assert(stops==1 && midiStops==2 && closes==2 && fxCalls==2);
 auto saved=pSongPtr;auto failed=[&](int rc){assert(rc!=0 && pSongPtr==saved && bWaveMusic && nWaveMusicHandle==7 && stops==1 && midiStops==2);};
 int prev=fxCalls;
 for(int n:{-1,0,1,3,INT_MIN}){input({});reportedSize=n;failed(sndPlaySong("synthetic",false));assert(fxCalls==prev);}
 input(wav());readOverride=3;failed(sndPlaySong("synthetic",false));assert(fxCalls==prev);
 input({});reportedSize=INT_MAX;readOverride=0;failed(sndPlaySong("synthetic",false));assert(fxCalls==prev && allocated==(size_t)INT_MAX);
 auto full=wav();for(size_t n=4;n<full.size();++n){input(std::vector<unsigned char>(full.begin(),full.begin()+n));failed(sndPlaySong("synthetic",false));}
 input(full);le(vfs,16,0xffffffffu,4);failed(sndPlaySong("synthetic",false));
 input(full);le(vfs,40,0xffffffffu,4);failed(sndPlaySong("synthetic",false));
 input(full);rejectVoice=true;failed(sndPlaySong("synthetic",false));rejectVoice=false;
 input({'M','T','h','d'});prev=fxCalls;assert(sndPlaySong("synthetic",false)==0 && fxCalls==prev && midiPlays==1);
 assert(!bWaveMusic && nSongSize==4 && stops==2);freeNull(pSongPtr);
 // Implicit RFF-first policy: matching MID does not open loose VFS.
 rffAvailable=true;
 int io=implicitOpens,eo=explicitOpens,rl=rffLookups,loads=rffLoads,mid=midiPlays;
 assert(sndPlaySong("COLLISION",true)==0 && implicitOpens==io && explicitOpens==eo);
 assert(rffLookups==rl+2 && rffLoads==loads+1 && midiPlays==mid+1 && !bWaveMusic);
 assert(nSongSize==4 && !memcmp(pSongPtr,"MThd",4));
 // Exact explicit VFS request, even with a same-name RFF MIDI available.
 requestedTrack="music/pack.v1/COLLISION.wav";
 auto active=pSongPtr;int activeSize=nSongSize,activeHandle=nWaveMusicHandle;
 int closeBefore=closes,fxBefore=fxCalls,stopBefore=stops,midiStopBefore=midiStops;
 rl=rffLookups;loads=rffLoads;mid=midiPlays;
 explicitResult=-1;
 assert(sndPlaySong("COLLISION",true)==2 && explicitOpens==eo+1);
 assert(rffLookups==rl && rffLoads==loads && implicitOpens==io && closes==closeBefore);
 assert(pSongPtr==active && nSongSize==activeSize && nWaveMusicHandle==activeHandle && !bWaveMusic);
 assert(midiPlays==mid && stops==stopBefore && midiStops==midiStopBefore && fxCalls==fxBefore);
 explicitResult=1;input({'b','a','d','!'});
 assert(sndPlaySong("COLLISION",false)==5 && explicitOpens==eo+2 && fxCalls==fxBefore+1 && closes==closeBefore+1);
 assert(rffLookups==rl && rffLoads==loads && implicitOpens==io && pSongPtr==active && nSongSize==activeSize && !bWaveMusic);
 assert(midiPlays==mid && stops==stopBefore && midiStops==midiStopBefore);
 input(wav());readOverride=3;
 assert(sndPlaySong("COLLISION",false)==4 && explicitOpens==eo+3 && closes==closeBefore+2 && fxCalls==fxBefore+1);
 assert(rffLookups==rl && rffLoads==loads && pSongPtr==active && nSongSize==activeSize && !bWaveMusic);
 input(wav());
 assert(sndPlaySong("COLLISION",true)==0 && explicitOpens==eo+4 && closes==closeBefore+3 && bWaveMusic);
 assert(rffLookups==rl && rffLoads==loads && implicitOpens==io && nSongSize==108 && pSongPtr==last);
 assert(midiPlays==mid && midiStops==midiStopBefore+1 && voice.Loop.Size==64);
 active=pSongPtr;activeHandle=nWaveMusicHandle;activeSize=nSongSize;stopBefore=stops;fxBefore=fxCalls;
 explicitResult=-1;
 assert(sndPlaySong("COLLISION",false)==2 && pSongPtr==active && bWaveMusic && nWaveMusicHandle==activeHandle && nSongSize==activeSize);
 assert(fxCalls==fxBefore && stops==stopBefore && rffLookups==rl && rffLoads==loads);
 requestedTrack=nullptr;rffAvailable=true;
 assert(sndPlaySong("COLLISION",false)==0 && !bWaveMusic && rffLoads==loads+1 && stops==stopBefore+1);
 // Implicit loose fallback and missing implicit track still retain native semantics.
 rffAvailable=false;input(wav());
 assert(sndPlaySong("LOOSE",false)==0 && implicitOpens==io+1 && bWaveMusic);
 active=pSongPtr;activeHandle=nWaveMusicHandle;activeSize=nSongSize;implicitResult=-1;
 assert(sndPlaySong("MISSING",false)==2 && implicitOpens==io+2 && pSongPtr==active && bWaveMusic && nWaveMusicHandle==activeHandle && nSongSize==activeSize);
 requestedTrack="test.MP3";explicitResult=1;input(wav());
 assert(sndPlaySong("test",true)==2 && !mp3Calls && pSongPtr==active);
 enabled=true;rejectVoice=true;
 assert(sndPlaySong("test",true)==5 && mp3Calls==1 && pSongPtr==active && replacements.empty());
 rejectVoice=false;readOverride=2;
 assert(sndPlaySong("test",true)==4 && mp3Calls==1 && pSongPtr==active);
 readOverride=-2;
 assert(!sndPlaySong("test",false) && mp3Calls==2 && mp3Loop==-1 && nWaveMusicHandle==12);
 requestedTrack=nullptr;rejectVoice=true;rffAvailable=true;
 assert(!sndPlaySong("dir/test.mid",true) && !bWaveMusic && mp3Calls==5);
 assert((replacements==std::vector<std::string>{"dir/test.mp3","test.mp3","music/test.mp3"}));
 rejectVoice=false;
 assert(!sndPlaySong("dir/test.mid",true) && bWaveMusic && mp3Loop==0 && mp3Calls==6);
 rffAvailable=false;implicitResult=1;
 assert(!sndPlaySong("loose.wav",false) && mp3Calls==6);
 input({'M','T','h','d'});
 assert(!sndPlaySong("loose.mid",false) && mp3Calls==7 && bWaveMusic);
 AndroidRefreshMusic();assert(mp3Calls==7 && bloodLoopSong.empty());
 rffAvailable=true;enabled=false;
 assert(!sndPlaySong("ambient",true) && !bWaveMusic && bloodLoopSong=="ambient");
 enabled=true;rejectVoice=true;active=pSongPtr;
 AndroidRefreshMusic();assert(!bWaveMusic && pSongPtr==active && bloodLoopSong=="ambient");
 rejectVoice=false;AndroidRefreshMusic();assert(bWaveMusic && bloodLoopSong=="ambient");
 enabled=false;AndroidRefreshMusic();assert(!bWaveMusic && bloodLoopSong=="ambient");
 enabled=true;assert(!sndPlaySong("direct.mp3",true) && bWaveMusic && bloodLoopSong.empty());
 active=pSongPtr;enabled=false;AndroidRefreshMusic();assert(pSongPtr==active && bWaveMusic);
 freeNull(pSongPtr);
 puts("PASS NBlood actual song and WAV callbacks: exact bounds, one-shot EOF, repeat, malformed lengths, explicit exact-path miss/invalid/short/success, no substitution, implicit RFF and loose fallback, ownership, MP3 resolution, live toggle and preserved MIDI");
}
"""
with tempfile.TemporaryDirectory() as d:
    q=Path(d); f=q/'test.cpp'
    f.write_text(prefix+getwav+playwav+fx+mp3+song+refresh+main)
    subprocess.run(['cl','/nologo','/EHsc','/std:c++17','/I'+str(root/'source/build/include'),str(f),str(root/'android/app/jni/core_wav_metadata.cpp'),'/Fe:test.exe'],cwd=q,check=True)
    env=os.environ.copy();env.pop('EDUKE_SESSION_TRACK',None)
    subprocess.run([str(q/'test.exe')],cwd=q,env=env,check=True)
