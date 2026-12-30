#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <vector>
static constexpr int MAXGROUPFILES=8,MAXOPENFILES=8,GRP_RESERVED_ID_START=254,
    GRP_ZIP=254,GRP_FILESYSTEM=255;
static int32_t numgroupfiles;
static intptr_t groupfil[MAXGROUPFILES],filehan[MAXOPENFILES];
static uint8_t groupfilgrp[MAXGROUPFILES],filegrp[MAXOPENFILES];
static char *gfilelist[MAXGROUPFILES],*groupname[MAXGROUPFILES];
static int32_t *gfileoffs[MAXGROUPFILES];
static std::vector<intptr_t> actuallyClosed;
static unsigned frees;
template<typename T> static void freeNull(T*& p)
{
    if (p) { ++frees;std::free(p);p=nullptr; }
}
#define DO_FREE_AND_NULL(p) freeNull(p)
static void kclose_grp(int32_t i)
{
    // Mirror existing kclose_internal dispatch: physical descriptors only.
    if (groupfilgrp[i]==GRP_FILESYSTEM) actuallyClosed.push_back(groupfil[i]);
    else { assert(groupfilgrp[i]<GRP_RESERVED_ID_START && groupfil[groupfilgrp[i]]!=-1); }
    groupfil[i]=-1;
}
#include "../../source/build/include/android_grp_unmount_client.inc"
static void addMount(int i,uint8_t parent,intptr_t handle)
{
    groupfilgrp[i]=parent;groupfil[i]=handle;
    gfilelist[i]=static_cast<char*>(std::malloc(16));
    gfileoffs[i]=static_cast<int32_t*>(std::malloc(8));
    groupname[i]=static_cast<char*>(std::malloc(16));
}
int main()
{
    for (int i=0;i<MAXGROUPFILES;++i) groupfil[i]=-1;
    // Nested mount IDs intentionally equal unrelated standalone FDs.
    addMount(0,GRP_FILESYSTEM,100);addMount(1,0,3);addMount(2,1,4);
    addMount(3,GRP_FILESYSTEM,200);addMount(4,3,5);
    numgroupfiles=5;
    for (int i=0;i<MAXOPENFILES;++i) { filegrp[i]=0;filehan[i]=-1; }
    filegrp[0]=0;filehan[0]=10;
    filegrp[1]=1;filehan[1]=11;
    filegrp[2]=2;filehan[2]=12;
    filegrp[3]=GRP_FILESYSTEM;filehan[3]=3;
    filegrp[4]=GRP_FILESYSTEM;filehan[4]=4;
    filegrp[5]=GRP_ZIP;filehan[5]=500;
    uninitgroupfile();
    assert((actuallyClosed==std::vector<intptr_t>{200,100}));
    assert(numgroupfiles==0 && frees==15);
    for(int i=0;i<5;++i) assert(groupfil[i]==-1 && !gfilelist[i] && !gfileoffs[i] && !groupname[i]);
    assert(filehan[0]==-1 && filehan[1]==-1 && filehan[2]==-1);
    assert(filehan[3]==3 && filehan[4]==4 && filehan[5]==500);
    uninitgroupfile(); assert(actuallyClosed.size()==2 && frees==15);
    addMount(0,GRP_FILESYSTEM,300);addMount(1,0,3);numgroupfiles=2;
    uninitgroupfile(); assert((actuallyClosed==std::vector<intptr_t>{200,100,300}) && frees==21);
    std::puts("PASS nested GRP unmount ownership, repeated teardown/remount, unrelated ZIP/standalone handles preserved");
}
