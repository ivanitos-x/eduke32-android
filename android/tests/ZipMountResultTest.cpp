// Host adapters for ZipMountResultTest.py. All file reads and closes use real stdio.
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
using std::min;
using buildvfs_FILE = FILE *;
static std::set<FILE *> live;
static FILE *probe;
static FILE *trackedOpen(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file) assert(live.insert(file).second);
    return file;
}
static void trackedClose(FILE *file)
{
    assert(live.erase(file) == 1 && fclose(file) == 0);
}
static long buildvfs_flength(FILE *f)
{
    long pos = ftell(f);
    fseek(f, 0, SEEK_END);
    long length = ftell(f);
    fseek(f, pos, SEEK_SET);
    return length;
}
#define fopenfrompath(p,mode) trackedOpen(p)
#define buildvfs_fclose trackedClose
#define buildvfs_fopen_read trackedOpen
#define buildvfs_fread fread
#define buildvfs_ftell ftell
#define buildvfs_fseek_abs(f,p) fseek(f,p,SEEK_SET)
#define buildvfs_fseek_rel(f,p) fseek(f,p,SEEK_CUR)
#define B_LITTLE32(x) (x)
#define B_LITTLE16(x) (x)
#define B_UNBUF32(x) (*(int32_t *)(x))
#define B_UNBUF16(x) (*(uint16_t *)(x))
#define B_BUF32(x,v) do { int32_t val=(v); memcpy(x,&val,4); } while (0)
#define Bmemcpy memcpy
#define Bmemset memset
#define Xmalloc malloc
#define Xrealloc realloc
#define Xfree free
#define DO_FREE_AND_NULL(x) do { free(x); x=nullptr; } while (0)
#define MAYBE_FCLOSE_AND_NULL(x) do { if (x) trackedClose(x); x=nullptr; } while (0)
#define ARRAY_SIZE(x) (sizeof(x)/sizeof(x[0]))
#define kread_grp(h,b,n) fread(b,1,n,probe)
#define kclose_grp(h) trackedClose(probe)
enum { BMAX_PATH=256, MAXGROUPFILES=8, GRP_ZIP=254 };
static int pnginited, gslidew;
static void initpngtables() { abort(); }
static unsigned char toupperlookup[256];
static int32_t kzcurhand=-1, arraypos[2];
static intptr_t arrayhan[2];
static unsigned char arraygrp[2];
static char filenamsav[2][260];

// INSERT PRODUCTION CODE HERE

int main(int, char **argv)
{
    for (int i=0; i<256; ++i) toupperlookup[i] = (unsigned char)i;
    assert(mount("base.zip") == MAXGROUPFILES && live.empty());
    std::string const good(259,'a'), skipped(260,'b');
    assert(openMember(skipped.c_str(),0) == -1 && live.empty());
    assert(openMember(skipped.substr(1).c_str(),0) == -1 && live.empty());
    assert(openMember(good.c_str(),0) == 0 && good == filenamsav[0]);
    assert(kzgetc() == 'a' && kzgetc() == 'b' && live.size() == 1);
    int32_t heads[256];
    memcpy(heads,kzhashead,sizeof(heads));
    int const tail=kzlastfnam, pos=kzhashpos;
    for (auto path : {"short.zip", "bad.zip", "bad.zip"})
    {
        assert(mount(path) == -1);
        assert(kzlastfnam == tail && kzhashpos == pos && !memcmp(heads,kzhashead,sizeof(heads)));
        assert(live.size() == 1 && kzcurhand == 0 && kztell() == 2);
    }
    assert(openMember("other",1) == 1 && arraypos[0] == 2 && kzgetc() == '0');
    assert(selectZip(0,arraypos) && kzgetc() == 'c' && arraypos[1] == 1);
    detachZip(arraypos);
    assert(live.empty() && arraypos[0] == 3);
    assert(rename("base.zip","away.zip") == 0);
    assert(!selectZip(0,arraypos) && kzcurhand == -1 && live.empty() && arraypos[0] == 3);
    assert(rename("away.zip","base.zip") == 0);
    assert(selectZip(0,arraypos) && kzgetc() == 'd');
    assert(selectZip(1,arraypos) && kzgetc() == '1');
    detachZip(arraypos);
    kzuninit();
    assert(live.empty());
    printf("PASS %s mount 8/-1, rollback, 259/260, reopen retry, offsets and zero live files\n",argv[1]);
}
