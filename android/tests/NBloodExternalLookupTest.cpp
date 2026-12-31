#include <cassert>
#include <cctype>
#include <cstring>
#include <cstdio>
constexpr int BMAX_PATH=512, DICT_EXTERNAL=2;
#define dassert assert
static void Bstrupr(char *s){for(;*s;++s)*s=(char)std::toupper((unsigned char)*s);}
struct DICTNODE {unsigned flags=0; int identity=0;};
struct Resource {
    DICTNODE nodes[2]{};
    DICTNODE *dict=nullptr,*current=nullptr;
    DICTNODE **indexName=nullptr;
    bool file=false;
    int opens=0, grows=0;
    char path[BMAX_PATH]{};
    void setup(int status, bool present, int validity) {
        current=status?&nodes[0]:nullptr;
        nodes[0]={status==2?DICT_EXTERNAL:0u,17};
        file=present;dict=validity==1?nullptr:&nodes[0];
        indexName=validity==2?nullptr:&current;
    }
    DICTNODE **Probe(const char *name,const char *type) {
        assert(dict&&indexName);
        assert(!std::strcmp(name,"MIXED") && !std::strcmp(type,"RAW"));
        return &current;
    }
    void AddExternalResource(const char *name,const char *type) {
        // Actual pinned prefix: first resolver attempt, then early return
        // on an existing external node, else register/replace.
        ++opens;std::snprintf(path,sizeof(path),"%s.%s",name,type);
        // For invalid setup, mock the old ordering and initialization
        // boundary; production's old failure behavior remains untouched.
        dict=&nodes[0];indexName=&current;
        if(!file)return;
        if(current&&(current->flags&DICT_EXTERNAL))return;
        if(!current) {++grows;current=&nodes[1];}
        *current={DICT_EXTERNAL,29};
    }
    DICTNODE *Old(const char*,const char*);
    DICTNODE *New(const char*,const char*);
};
#include "lookup.inc"
static int id(DICTNODE *n){return n?n->identity:0;}
static void check(Resource &a,Resource &b,bool alreadyExternal){
    auto *old=a.Old("MiXeD","raw");
    auto *fresh=b.New("MiXeD","raw");
    assert(id(old)==id(fresh));
    assert((old?old->flags:0)==(fresh?fresh->flags:0));
    assert(a.grows==b.grows);
    assert(a.opens-b.opens>=0);
    if(!alreadyExternal)assert(!std::strcmp(a.path,b.path));
}
int main(){
    int cases=0,saved=0;
    for(int s=0;s<3;++s)for(int f=0;f<2;++f)for(int validity=0;validity<3;++validity){
        Resource a,b;a.setup(s,f,validity);b.setup(s,f,validity);
        bool existing=s==2&&validity==0;
        check(a,b,existing);
        assert(a.opens==1 && b.opens==(existing?0:1));
        saved+=a.opens-b.opens;++cases;
        // Provider file removed or newly created, no persistent negative cache.
        a.file=b.file=!f;
        int before=a.opens-b.opens;
        existing=b.current&&(b.current->flags&DICT_EXTERNAL);
        check(a,b,existing);
        assert(a.opens-b.opens==before+(existing?1:0));
        ++cases;saved+=existing;
        // Reset/re-index dictionary, ensure new external override still observed.
        a.current=b.current=nullptr;a.file=b.file=true;
        before=a.opens-b.opens;check(a,b,false);
        assert(a.opens-b.opens==before);++cases;
        assert(a.current&&b.current&&a.current->flags==DICT_EXTERNAL);
    }
    std::printf("PASS %d original/new lookup states; %d redundant external opens removed\n",cases,saved);
}
