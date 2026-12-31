#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdint.h>
#include <random>
#include <string>
#include <vector>
#include <clocale>
#define Bstrcasecmp _stricmp
#define Bstrcmp strcmp
#ifndef TEST_WINDOWS
#undef _WIN32
#endif
struct _BUILDVFS_FIND_REC { char *name; int32_t type, source; _BUILDVFS_FIND_REC *next,*prev,*usera,*userb; };
using BUILDVFS_FIND_REC=_BUILDVFS_FIND_REC;
enum { BUILDVFS_FIND_FILE=1, BUILDVFS_FIND_DIR=2, BUILDVFS_FIND_DRIVE=4, BUILDVFS_SOURCE_DRIVE=0, BUILDVFS_SOURCE_CURDIR=1, BUILDVFS_SOURCE_PATH=2, BUILDVFS_SOURCE_ZIP=0x7ffffffe, BUILDVFS_SOURCE_GRP=0x7fffffff };
int16_t editstatus=0;static int allocated=0;
static void check(bool x){if(!x)std::abort();}
static void *Xmalloc(size_t size){++allocated;void *p=malloc(size);check(p!=nullptr);return p;}
#include "old.inc"
#include "android_vfs_list_plan.h"
#include "android_vfs_list_plan_kernel.inc"
extern "C" int32_t AndroidVfsPlanListEntry(BUILDVFS_FIND_REC *head,const char *name,int32_t type,int32_t source,int16_t const *editStatus,BUILDVFS_FIND_REC **attach,BUILDVFS_FIND_REC **replace){return vfsPlanListEntry(head,name,type,source,editStatus,attach,replace);}
#define EDUKE_SHARED_GRP_DIRECTORY 1
#include "android_vfs_list_client.inc"
static void compare(BUILDVFS_FIND_REC *a,BUILDVFS_FIND_REC *b){BUILDVFS_FIND_REC *pa=nullptr,*pb=nullptr;for(;a&&b;pa=a,pb=b,a=a->next,b=b->next){check(a->prev==pa&&b->prev==pb);check(!strcmp(a->name,b->name)&&a->type==b->type&&a->source==b->source);check(a->usera==b->usera&&a->userb==b->userb);a->usera=b->usera=(BUILDVFS_FIND_REC*)uintptr_t(101);a->userb=b->userb=(BUILDVFS_FIND_REC*)uintptr_t(102);}check(a==nullptr&&b==nullptr);}
static void release(BUILDVFS_FIND_REC *a){while(a){auto n=a->next;free(a);a=n;}}
int main(){std::setlocale(LC_ALL,"C");std::mt19937 rng(0xbeb01);uint64_t count=0;std::vector<std::string> names={"", "A", "a", "b", "B", "ARCHIVE.GRP", "archive.grp", "ZIP.pk3", "zip.PK3", "foo bar", "Foo bar", "a!", "a-", "..", ".", "save001.sav", "SAVE001.SAV", "drive", "DRIVE", "\xff\x80"};int32_t sources[]={0,1,2,3,20,BUILDVFS_SOURCE_GRP,BUILDVFS_SOURCE_ZIP};int32_t types[]={1,2,4};
 for(int trial=0;trial<1024;++trial){BUILDVFS_FIND_REC *old=nullptr,*current=nullptr;editstatus=trial%2;for(int j=0;j<180;++j){auto const &name=names[rng()%names.size()];int32_t source=sources[rng()%7],type=types[rng()%3];int before=allocated;int x=oldListAdd(&old,name.c_str(),type,source);int oldAllocation=allocated-before;before=allocated;int y=klistaddentry(&current,name.c_str(),type,source);check(x==y&&allocated-before==oldAllocation);compare(old,current);++count;}release(old);release(current);}printf("PASS %llu exact file-list insertion/replacement/rejection traces with allocation and native link/name/type/source/user fields parity\n",(unsigned long long)count);
}
