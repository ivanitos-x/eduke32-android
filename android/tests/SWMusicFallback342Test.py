"""Extract actual SW candidate and PlaySong routes; test synthetic byte markers only."""
from pathlib import Path
import sys,re,subprocess
p=Path(sys.argv[1]); out=Path(sys.argv[2]); header=Path(sys.argv[3])
src=p.read_text()
def fn(anchor):
 a=src.index(anchor);b=src.index('{',a);depth=1;i=b+1
 while depth:
  if src[i]=='{':depth+=1
  elif src[i]=='}':depth-=1
  i+=1
 return src[a:i]
stub=r'''
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <string>
#include <map>
#include <set>
#include <vector>
#include <iostream>
#include "android_music_candidates.h"
#define EDUKE_ANDROID_VOIDSW 1
#define HAVE_VORBIS 1
#define SWBOOL bool
#define TRUE true
#define FALSE false
#define SW_SHAREWARE false
#define MAXWAVEFORMTRACKLENGTH 128
#define FX_LOOP 0
#define FX_ONESHOT -1
#define FX_Ok 0
#define FX_MUSIC_PRIORITY 100
#define fix16_one 65536
#define MUSIC_ID -65536
#define MUSIC_LoopSong 1
#define ARRAY_SIZE(a) (sizeof(a)/sizeof(a[0]))
#define Bstrncpy strncpy
#define Bstrrchr strrchr
#define Bstrcasecmp _stricmp
#define Bstrstr strstr
#define Bstrlen strlen
#define Bstrncat strncat
#define Xmalloc malloc
#define Xfree free
#define Xstrdup _strdup
#define LOG_F(...)
using buildvfs_kfd=int;
constexpr int buildvfs_kfd_invalid=-1;
struct {bool MusicOn=true; int MusicVolume=200; char WaveformTrackName[128]="music/Track??";} gs;
bool DemoMode=false, androidTrack=false, enabled=true, javaOK=false;
char *forcedMidi=nullptr,*SongPtr=nullptr,*SongName=nullptr;
int SongLength=0,SongTrack=0,SongVoice=0,SongType=0;
enum {SongTypeNone,SongTypeMIDI,SongTypeWave};
int nextfd=0,opens=0,closes=0,lastLoop=123;
std::map<std::string,std::string> files;
std::map<int,std::string> handles;
std::set<void*> allocs;
std::vector<std::string> trace;
bool AndroidMusicMp3Enabled(){return enabled;}
char* SW_AndroidMidiOverride(){return forcedMidi;}
namespace AndroidSoundtrack { enum Cmd{Play}; bool control(Cmd,int,int,bool){trace.push_back("JAVA");return javaOK;} }
void* AllocMem(int n){auto p=malloc(n);if(p)allocs.insert(p);return p;}
void FreeMem(void*p){if(p){assert(allocs.erase(p)==1);free(p);}}
int kopen4load(char const* p,int){trace.push_back(p);auto i=files.find(p);if(i==files.end())return -1;opens++;handles[++nextfd]=i->second;return nextfd;}
int kfilelength(int fd){return int(handles.at(fd).size());}
int kread(int fd,char*p,int n){auto const&data=handles.at(fd);if(data[0]=='R')return 0;memcpy(p,data.data(),n);return n;}
void kclose(int fd){assert(handles.erase(fd)==1);closes++;}
int FX_Play(char* p,int,int loop,int,int,int,int,int,int,int,int){lastLoop=loop;return p[0]=='D'?4:-1;}
int MV_PlayMP3(char*p,int n,int loop,int e,int pitch,int v,int l,int r,int pr,int vol,int cb){return FX_Play(p,n,loop,e,pitch,v,l,r,pr,vol,cb);}
void MUSIC_PlaySong(char*,int,int){trace.push_back("MIDI");}
void StopSong(){FreeMem(SongPtr);SongPtr=nullptr;free(SongName);SongName=nullptr;SongType=0;SongVoice=0;SongTrack=0;}
bool LoadSong(char const* p){int h=kopen4load(p,0);if(h==-1)return false;int n=kfilelength(h);auto ptr=(char*)AllocMem(n);int got=kread(h,ptr,n);kclose(h);if(got!=n){FreeMem(ptr);return false;} SongPtr=ptr;SongLength=n;return true;}
'''
tests=r'''
void reset(){StopSong();assert(handles.empty()&&opens==closes&&allocs.empty());files.clear();trace.clear();enabled=true;javaOK=false;forcedMidi=nullptr;_putenv_s("EDUKE_SESSION_TRACK","");}
int main(){
 char name[]="song.mid";
 reset();files["song.mid"]="MThd";files["music/Track02.mp3"]="D123";assert(PlaySong(name,2,true,true));assert(SongTrack==2&&SongType==SongTypeWave&&lastLoop==FX_LOOP);assert(trace==std::vector<std::string>({"JAVA","music/Track02.flac","music/Track02.ogg","song.ogg","song.mid","music/Track02.mp3"}));
 reset();files["song.mid"]="MThd";files["song.ogg"]="D123";files["music/Track02.mp3"]="D123";assert(PlaySong(name,2,false,true));assert(SongTrack==0&&SongType==SongTypeWave&&lastLoop==FX_ONESHOT);assert(trace.back()=="song.ogg");
 reset();files["song.mid"]="MThd";files["music/Track02.ogg"]="D123";files["music/Track02.mp3"]="D123";assert(PlaySong(name,2,false,true));assert(SongTrack==2&&trace.back()=="music/Track02.ogg");
 reset();files["song.mid"]="MThd";files["music/Track02.mp3"]="BAD!";files["Track02.mp3"]="R123";files["song.mp3"]="X";files["music/song.mp3"]="BAD!";assert(PlaySong(name,2,true,true));assert(SongType==SongTypeMIDI&&allocs.size()==1&&trace.back()=="MIDI");
 reset();files["song.mid"]="MThd";files["song.mp3"]="D123";enabled=false;assert(PlaySong(name,-1,true,true));assert(trace==std::vector<std::string>({"JAVA","song.ogg","song.mid","MIDI"}));
 reset();files["song.mid"]="MThd";files["song.mp3"]="D123";_putenv_s("EDUKE_SESSION_TRACK","explicit.ogg");assert(PlaySong(name,-1,true,true));assert(trace==std::vector<std::string>({"JAVA","song.ogg","song.mid","MIDI"}));
 reset();files["song.mid"]="MThd";files["song.mp3"]="D123";forcedMidi=name;assert(PlaySong(name,2,true,true));assert(trace==std::vector<std::string>({"song.mid","MIDI"}));
 reset();javaOK=true;files["song.mp3"]="D123";assert(PlaySong(name,2,true,true));assert(trace==std::vector<std::string>({"JAVA"}));
 reset();files["song.mp3"]="D123";assert(PlaySong(name,-1,false,true));assert(SongType==SongTypeWave&&lastLoop==FX_ONESHOT&&trace.back()=="song.mp3");
 reset();files["music/Track02.mp3"]="D123";assert(PlaySong(nullptr,2,true,true));assert(SongTrack==2);
 reset();char direct[]="direct.wav";files["direct.wav"]="D123";files["music/Track02.mp3"]="D123";assert(PlaySong(direct,2,true,true));assert(trace.back()=="direct.wav"&&SongTrack==0);
 reset();files["music/Track02.ogg"]="BAD!";files["song.mid"]="MThd";files["music/Track02.mp3"]="BAD!";assert(PlaySong(name,2,true,true));assert(allocs.size()==1&&SongType==SongTypeMIDI);
 reset();assert(!PlaySong(name,-1,true,true));assert(allocs.empty()&&handles.empty());
 reset();std::cout<<"PASS 13 SW source-extracted route, toggle, loop and handle-ownership fixtures\n";
}
'''
out.write_text(stub+fn("static inline SWBOOL LoadSongUpgrade")+'\n'+fn("static bool SW_TryNativeMp3")+'\n'+fn("SWBOOL\nPlaySong(")+'\n'+tests)