// Host harness: compile the actual native resource/open functions extracted
// from vfs.cpp. Only the filesystem/JNI bridge is substituted by Java policy
// results and real synthetic fixture descriptors; no Android API is mocked
// inside the code under test.
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <fcntl.h>
#ifdef _WIN32
#include <io.h>
#define OPENFILE _open
#define READFILE _read
#define CLOSEFILE _close
#else
#include <unistd.h>
#define OPENFILE open
#define READFILE read
#define CLOSEFILE close
#ifndef O_BINARY
#define O_BINARY 0
#endif
#define _O_BINARY O_BINARY
#define _O_RDONLY O_RDONLY
#endif
#define __ANDROID__ 1
#define WITHKPLIB 1
using buildvfs_kfd=int;
using bssize_t=int;
enum { BO_BINARY=0x01,BO_RDONLY=0,BO_WRONLY=0x02,BO_RDWR=0x04,BO_CREAT=0x08,BO_TRUNC=0x10,BS_IREAD=0,
       GRP_FILESYSTEM=254,GRP_ZIP=255 };
#define UNREFERENCED_PARAMETER(x) (void)(x)
#define Xmalloc malloc
#define Xfree free
char toupperlookup[256];
static int numgroupfiles=0,groupfil[1]={-1},gnumfiles[1]={0};
static char gfilelist[1][16],filenamsav[1][512];
static int kzcurhand=-1;
static std::map<std::string,std::string> policy;
static std::vector<std::string> calls;
static bool enabled=true;
static bool safReadEnabled(){return enabled;}
static int findfrompath(const char *,char **){return -1;}
static int Bopen(const char *,int,int){assert(false && "SAF retry must never use OS open");return -1;}
static int safOpenRead(char const *name){
    if(!enabled)return -1;
    if(!strncmp(name,"saf://",6))name+=6;
    calls.emplace_back(name);
    auto i=policy.find(name);
    return i==policy.end()?-1:OPENFILE(i->second.c_str(),_O_RDONLY|_O_BINARY);
}
static int kztell(){return -1;}
static void kzclose(){}
static intptr_t kzipopen(char const *name){return !strcmp(name,"archived.map")?777:0;}
#include "vfs-open-under-test.inc"
#include "vfs-kopen-under-test.inc"
static void check(const char *name,const char *expected,const char *canonical,
                  std::vector<std::string> attempts,int searchfirst=0)
{
    char *where=nullptr;
    uint8_t grp[1]={};
    intptr_t han[1]={-1};
    int32_t pos[1]={77};
    calls.clear();
    int r=kopen_internal(name,&where,searchfirst,0,1,0,grp,han,pos);
    assert(calls==attempts);
    if(expected){
        assert(r==0 && grp[0]==GRP_FILESYSTEM && pos[0]==0 && where);
        assert(std::string(where)=="saf://"+std::string(canonical));
        char buf[128]={};
        int n=READFILE(int(han[0]),buf,sizeof(buf)-1);
        assert(n>=0 && std::string(buf,size_t(n))==expected);
        CLOSEFILE(int(han[0]));
    }else{
        assert(r==-1 && han[0]==-1 && where==nullptr);
    }
    free(where);
}
int main(int argc,char **argv)
{
    assert(argc==2);
    for(int i=0;i<256;++i)toupperlookup[i]=char(std::toupper(i));
    toupperlookup['\\']='/';
    std::ifstream mapping(argv[1]);
    assert(mapping);
    for(std::string line;std::getline(mapping,line);){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        auto split=line.find('\t');assert(split!=std::string::npos);
        policy.emplace(line.substr(0,split),line.substr(split+1));
    }
    // The general path API still denies arbitrary leading-slash inputs.
    char *where=nullptr;
    calls.clear();
    assert(openfrompath_internal("/prologue.map",&where,BO_RDONLY,0)<0 && !where);
    assert((calls==std::vector<std::string>{"/prologue.map"}));
    check("/prologue.map","fixture-map","prologue.map",{"/prologue.map","prologue.map"});
    check("/ie3.ogg","fixture-ogg","ie3.ogg",{"/ie3.ogg","ie3.ogg"});
    check("\\E1L1.MAP","fixture-usermap","E1L1.MAP",{"\\E1L1.MAP","E1L1.MAP"});
    check("/rel/level.map","fixture-nested","rel/level.map",{"/rel/level.map","rel/level.map"});
    check("DUKEPLUS_RESOURCES/graphics/railtailx3.md3","IDP3fixture","DUKEPLUS_RESOURCES/graphics/railtailx3.md3",{"DUKEPLUS_RESOURCES/graphics/railtailx3.md3"});
    check("imperium/models/railtailx3.md3",nullptr,nullptr,{"imperium/models/railtailx3.md3"});
    for(auto request:{"/sdcard/private","/data/private","/storage/private","/../secret.map","//prologue.map","/./prologue.map","/bad:map"})
        check(request,nullptr,nullptr,{request});
    const char *profile="/data/user/0/com.codex.eduke32.saf/files/profile/DukePlus/private-profile.map";
    check(profile,"fixture-profile",profile,{profile});
    const char *alias="/data/data/com.codex.eduke32.saf/files/profile/DukePlus/private-profile.map";
    check(alias,"fixture-profile",alias,{alias});
    // Archive-only flags bypass direct resource lookup.
    check("/prologue.map",nullptr,nullptr,{},1);
    // Missing files preserve ZIP fallback with the native stripped name.
    uint8_t grp[1]={};intptr_t han[1]={};int32_t pos[1]={};
    calls.clear();
    assert(kopen_internal("/archived.map",&where,0,0,1,0,grp,han,pos)==0);
    assert(grp[0]==GRP_ZIP && han[0]==777 && !strcmp(filenamsav[0],"archived.map"));
    assert((calls==std::vector<std::string>{"/archived.map","archived.map"}));
    free(where);where=nullptr;
    enabled=false;
    check("/prologue.map",nullptr,nullptr,{});
    std::puts("PASS actual native kopen_internal + scoped Java policy, read sentinels, rooted map/music/usermap, nested paths, case, original profile, no escape, ZIP fallback and ordinary disabled");
}
