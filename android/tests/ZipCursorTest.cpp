#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
static const std::string entries[] = {"ABCDEFGHIJKLMNO", "0123456789", ""};
static char filenamsav[3][260]={"0","1","2"};
static int32_t kzcurhand=-1, decoder=-1, pos=0;
static bool available[3]={true,true,true};
static bool failSeek=false;
static int32_t kztell(){return decoder>=0?pos:-1;}
static void kzclose(){decoder=-1;}
static intptr_t kzipopen(char const *name){
    int i=name[0]-'0'; if(!available[i]) return 0;
    decoder=i;pos=0;return 1;
}
static int32_t kzseek(int32_t n,int where){
    if(decoder<0||failSeek){failSeek=false;return -1;}
    int len=int(entries[decoder].size());
    pos=std::clamp(where==SEEK_SET?n:(where==SEEK_CUR?pos+n:len+n),0,len);
    return pos;
}
#include "../../source/build/include/android_zip_cursor_client.inc"
static void closeHandle(int i){if(kzcurhand==i){kzclose();kzcurhand=-1;}}
static uint32_t seed=0xeff12409u;
static unsigned next(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
int main(){
    int32_t saved[3]={}; assert(selectZip(0,saved)); assert(kzseek(3,SEEK_SET)==3);
    assert(selectZip(1,saved)); assert(kzseek(4,SEEK_SET)==4);
    closeHandle(0); assert(kztell()==4 && decoder==1);
    available[0]=false; assert(!selectZip(0,saved)); assert(kzcurhand==-1 && saved[1]==4);
    available[0]=true; assert(selectZip(1,saved)); assert(kztell()==4);
    failSeek=true; assert(!selectZip(2,saved));assert(kzcurhand==-1&&decoder==-1);
    assert(selectZip(2,saved));assert(kztell()==0);assert(kzseek(100,SEEK_SET)==0);
    // Independent logical cursors, randomized opens, reads, seeks, closes and failed selections.
    unsigned admitted=0,inactive=0,failures=0;
    for(int trial=0;trial<50000;++trial){
        kzclose();kzcurhand=-1;int32_t state[3]={},ref[3]={};
        bool live[3]={};std::fill_n(available,3,true);
        for(int op=0;op<60;++op){
            int i=next()%3,kind=next()%8;
            if(kind==0){if(live[i])continue;detachZip(state);if(available[i]){assert(kzipopen(filenamsav[i]));kzcurhand=i;state[i]=ref[i]=0;live[i]=true;}++admitted;continue;}
            if(kind==1){available[i]=!available[i];++admitted;continue;}
            if(!live[i])continue;
            ++admitted;
            if(kind==2){inactive+=kzcurhand!=i;closeHandle(i);live[i]=false;continue;}
            bool ok=decoder==i||available[i];
            assert(selectZip(i,state)==ok);
            if(!ok){++failures;assert(kzcurhand==-1&&decoder==-1);continue;}
            assert(kztell()==ref[i]&&decoder==i);
            if(kind==3){
                int n=int(next()%24)-8,where=int(next()%3);
                int len=int(entries[i].size());
                ref[i]=std::clamp(where==SEEK_SET?n:(where==SEEK_CUR?ref[i]+n:len+n),0,len);
                assert(kzseek(n,where)==ref[i]);
            }else if(kind==4){
                int n=int(next()%6);
                auto wanted=entries[i].substr(ref[i],n);
                auto actual=entries[decoder].substr(pos,n);assert(actual==wanted);
                pos+=int(actual.size());ref[i]+=int(wanted.size());
            }else if(kind==5){assert(kztell()==ref[i]);}
            else if(kind==6){assert(entries[decoder].size()==entries[i].size());}
            else assert(selectZip(i,state)&&kztell()==ref[i]);
        }
    }
    printf("PASS %u admitted operations, %u inactive closes, %u failed selects\n",admitted,inactive,failures);
}
