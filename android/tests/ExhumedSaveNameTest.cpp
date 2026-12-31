#include <cassert>
#include <cstring>
#include <cstdio>
#include <vector>
constexpr int kMaxSaveSlotChars = 25, sc_Escape=1;
#define Bmemcpy memcpy
#define ARRAY_SIZE(a) (sizeof(a)/sizeof(*(a)))
struct AndroidMenuSaveNameResult { int status=0; char name[80]{}; };
static int request=13, cancel=0, frame=0, escape=-1, draws=0;
static std::vector<AndroidMenuSaveNameResult> results;
static size_t cursor=0;
void KB_FlushKeyboardQueue(){} void KB_ClearKeysDown(){} void HandleAsync(){++frame;}
bool MenuKey(int){return frame==escape;}
int AndroidMenuRequestSaveName(const char *, bool overwrite,int cap){assert(!overwrite&&cap==24);return request;}
void AndroidMenuCancelSaveName(int id){assert(id==request);++cancel;}
AndroidMenuSaveNameResult AndroidMenuPollSaveName(int id){assert(id==request&&cursor<results.size());return results[cursor++];}
void DrawPage(const char *, const char *const *, size_t count,int){assert(count==2);++draws;}
#include "adapter.inc"
static AndroidMenuSaveNameResult result(int st,const char *s){AndroidMenuSaveNameResult r{st};strcpy(r.name,s);return r;}
int main(){
 char name[25]="OLD";
 for(int c=1;c<256;++c){char src[2]={char(c),0}, dst[25]{}; bool valid=NormalizeSlotName(dst,src);bool alnum=(c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9');assert(valid==alnum);assert(dst[0]==(alnum?(c>='a'&&c<='z'?c-32:c):c==' '?c:0));}
 results={result(0,"draft"),result(1,"Alpha_ 2!")}; assert(NameSlot(name)&&!strcmp(name,"ALPHA 2")&&draws==1);
 cursor=0; results={result(-1,"NO")}; assert(!NameSlot(name)&&!strcmp(name,"ALPHA 2"));
 cursor=0; results={result(1,"!@#")}; assert(!NameSlot(name)&&!strcmp(name,"ALPHA 2"));
 cursor=0; results={result(1,"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")}; assert(NameSlot(name)&&strlen(name)==24&&!strcmp(name,"ABCDEFGHIJKLMNOPQRSTUVWX"));
 cursor=0; escape=frame+1; assert(!NameSlot(name)&&cancel==1&&cursor==0&&!strcmp(name,"ABCDEFGHIJKLMNOPQRSTUVWX"));
 request=0; assert(!NameSlot(name));puts("PASS Exhumed campaign save-name adapter: 255-byte alphabet, max24, pending, accepted, cancelled, invalid, native escape, owner failure");
}
