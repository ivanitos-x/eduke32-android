"""Synthetic metadata only; valid PCM headers and all truncations."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[2]
old=subprocess.check_output(['git','show','a7eb37327fc2e768b6a9e1307092d90739376fb3:source/audiolib/src/formats.cpp'],cwd=root).decode()
new=(root/'source/audiolib/src/formats.cpp').read_text()
a='    // Request a voice from the voice pool'
assert old[old.index(a,old.index('int MV_PlayWAV(char *ptr')):]==new[new.index(a,new.index('int MV_PlayWAV(char *ptr')):], 'voice lifetime, pitch, loop and all subsequent formats must remain unchanged'
assert old[old.index('static playbackstatus MV_GetNextWAVBlock'):old.index('int MV_PlayWAV(char *ptr')]==new[new.index('static playbackstatus MV_GetNextWAVBlock'):new.index('int MV_PlayWAV(char *ptr')], 'playback callbacks must remain unchanged'
fixture=r"""
#include "android_wav_metadata.h"
#include <vector>
#include <cstring>
#include <cassert>
#include <cstdio>
void le(std::vector<unsigned char>&b,size_t p,unsigned v,int n) { for(int i=0;i<n;i++)b[p+i]=(v>>(8*i))&255; }
int main() {
unsigned cases=0,trunc=0;
for(unsigned fmt:{16u,18u,40u})for(unsigned ch:{1u,2u})for(unsigned bits:{8u,16u})for(unsigned rate:{8000u,22050u,44100u})for(unsigned size:{0u,1u,31u,512u}) {
 std::vector<unsigned char> b(28+fmt+size);memcpy(b.data(),"RIFF",4);memcpy(b.data()+8,"WAVEfmt ",8);memcpy(b.data()+20+fmt,"data",4);le(b,4,b.size()-8,4);le(b,16,fmt,4);le(b,20,1,2);le(b,22,ch,2);le(b,24,rate,4);le(b,34,bits,2);le(b,24+fmt,size,4);
 AndroidWavMetadata m{};assert(AndroidWavParseMetadata(b.data(),b.size(),&m));assert(m.formatSize==fmt&&m.dataSize==size&&m.samplesPerSec==rate&&m.channels==ch&&m.bits==bits);++cases;
 for(unsigned n=0;n<b.size();++n){AndroidWavMetadata guard{7,8,9,10,11};assert(!AndroidWavParseMetadata(b.data(),n,&guard));assert(guard.formatSize==7&&guard.dataSize==8);++trunc;}
 for(unsigned bad:{0u,15u,0xffffffffu}){auto c=b;le(c,16,bad,4);assert(!AndroidWavParseMetadata(c.data(),c.size(),&m));}
 auto c=b;le(c,24+fmt,0xffffffffu,4);assert(!AndroidWavParseMetadata(c.data(),c.size(),&m));
 c=b;c[20]=2;assert(!AndroidWavParseMetadata(c.data(),c.size(),&m));
}
 printf("PASS %u valid WAV metadata cases, %u truncated lengths, malformed metadata and untouched output on failure\n",cases,trunc);
}
"""
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.cpp').write_text(fixture);subprocess.run(['cl','/nologo','/EHsc','/std:c++17','/I'+str(root/'source/build/include'),str(p/'test.cpp'),str(root/'android/app/jni/core_wav_metadata.cpp'),'/Fe:test.exe'],cwd=p,check=True);subprocess.run([str(p/'test.exe')],cwd=p,check=True)
