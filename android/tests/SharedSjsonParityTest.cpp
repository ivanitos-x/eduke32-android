#include "compat.h"
#include "sjson.h"
#include "core_sjson_allocator.h"
#include <array>
#include <string>
#include <thread>
#include <vector>
#include <cstddef>
#include <unordered_map>

extern "C" {
#define EDUKE_SJSON_RESULT(ret,name,params,args) ret baseline_##name params; ret eduke_core_##name params;
#define EDUKE_SJSON_VOID(ret,name,params,args) ret baseline_##name params; ret eduke_core_##name params;
#include "core_sjson_api.inc"
#undef EDUKE_SJSON_RESULT
#undef EDUKE_SJSON_VOID
}
static thread_local int owner=0;
static thread_local size_t live=0, allocations=0, frees=0, reallocs=0;
struct alignas(std::max_align_t) HeapHeader { uint32_t magic; int owner; };
static thread_local std::unordered_map<HeapHeader*,size_t> tracked;
void* xmalloc(size_t n) {
    auto*p=static_cast<HeapHeader*>(malloc(sizeof(HeapHeader)+n));
    assert(p&&owner);p->magic=0xadc12345;p->owner=owner;++live;++allocations;assert(tracked.emplace(p,n).second);return p+1;
}
void xfree(void*q) {
    if(!q)return;auto*p=static_cast<HeapHeader*>(q)-1;
    assert(p->magic==0xadc12345&&p->owner==owner&&live);--live;++frees;assert(tracked.erase(p)==1);free(p);
}
void* xrealloc(void*q,size_t n) {
    if(!q)return xmalloc(n);auto*p=static_cast<HeapHeader*>(q)-1;
    assert(p->magic==0xadc12345&&p->owner==owner&&live);++reallocs;assert(tracked.erase(p)==1);
    p=static_cast<HeapHeader*>(realloc(p,sizeof(HeapHeader)+n));assert(p);assert(tracked.emplace(p,n).second);return p+1;
}
void engineDestroyAllocator(){assert(live==0);}
struct Result {
    std::string text;
    size_t a,f,r,leaked,leakedBytes;
    bool operator==(const Result&other) const{return text==other.text&&a==other.a&&f==other.f&&r==other.r&&leaked==other.leaked&&leakedBytes==other.leakedBytes;}
};
static Result roundtrip(bool baseline,const char* input,int id) {
    owner=id;assert(live==0);
    const size_t a=allocations,f=frees,r=reallocs;
    auto create=baseline?baseline_sjson_create_context:sjson_create_context;
    auto destroy=baseline?baseline_sjson_destroy_context:sjson_destroy_context;
    auto validate=baseline?baseline_sjson_validate:sjson_validate;
    auto decode=baseline?baseline_sjson_decode:sjson_decode;
    auto encode=baseline?baseline_sjson_encode:sjson_encode;
    auto stringify=baseline?baseline_sjson_stringify:sjson_stringify;
    auto check=baseline?baseline_sjson_check:sjson_check;
    auto release=baseline?baseline_sjson_free_string:sjson_free_string;
    auto reset=baseline?baseline_sjson_reset_context:sjson_reset_context;
    int opaque=0x1234;
    sjson_context*ctx=create(8,64,&opaque);assert(ctx);
    bool ok=validate(ctx,input);auto*node=decode(ctx,input);
    std::string out=ok?"T:":"F:";
    if(node) {
        char err[256]={};out+=check(node,err)?"valid:":"invalid:";
        char*x=encode(ctx,node),*y=stringify(ctx,node,"  ");assert(x&&y);
        out+=x;out+='|';out+=y;release(ctx,x);release(ctx,y);
    } else out+="null";
    reset(ctx);
    auto*again=decode(ctx,"{\"after_reset\":true}");assert(again);
    char*x=encode(ctx,again);assert(x);out+='|';out+=x;release(ctx,x);
    destroy(ctx);assert(allocations>a&&opaque==0x1234&&live==tracked.size());
    // The unchanged implementation loses one string page on a growth path.
    // Record exact leaked bytes and allocation counts, then clean up only the
    // synthetic fixture heap. No parser behavior or production fix is hidden.
    if (strlen(input)>10000) assert(live==1);
    else assert(live==0);
    size_t leakedBytes=0;
    for (auto &entry:tracked) leakedBytes+=entry.second;
    Result result{out,allocations-a,frees-f,reallocs-r,live,leakedBytes};
    for(auto &entry:tracked) free(entry.first);
    tracked.clear();live=0;
    return result;
}
static std::string constructed(bool base,int id) {
    owner=id;assert(live==0);
    auto create=base?baseline_sjson_create_context:sjson_create_context;
    auto destroy=base?baseline_sjson_destroy_context:sjson_destroy_context;
    auto mkobj=base?baseline_sjson_mkobject:sjson_mkobject;
    auto putarr=base?baseline_sjson_put_array:sjson_put_array;
    auto putint=base?baseline_sjson_put_int:sjson_put_int;
    auto putstr=base?baseline_sjson_put_string:sjson_put_string;
    auto putints=base?baseline_sjson_put_ints:sjson_put_ints;
    auto putf=base?baseline_sjson_put_float:sjson_put_float;
    auto putd=base?baseline_sjson_put_double:sjson_put_double;
    auto putb=base?baseline_sjson_put_bool:sjson_put_bool;
    auto mknum=base?baseline_sjson_mknumber:sjson_mknumber;
    auto mkstr=base?baseline_sjson_mkstring:sjson_mkstring;
    auto append=base?baseline_sjson_append_element:sjson_append_element;
    auto prepend=base?baseline_sjson_prepend_element:sjson_prepend_element;
    auto find=base?baseline_sjson_find_member:sjson_find_member;
    auto findnc=base?baseline_sjson_find_member_nocase:sjson_find_member_nocase;
    auto getint=base?baseline_sjson_get_int:sjson_get_int;
    auto getstr=base?baseline_sjson_get_string:sjson_get_string;
    auto getints=base?baseline_sjson_get_ints:sjson_get_ints;
    auto check=base?baseline_sjson_check:sjson_check;
    auto count=base?baseline_sjson_child_count:sjson_child_count;
    auto stringify=base?baseline_sjson_stringify:sjson_stringify;
    auto release=base?baseline_sjson_free_string:sjson_free_string;
    auto remove=base?baseline_sjson_remove_from_parent:sjson_remove_from_parent;
    auto del=base?baseline_sjson_delete_node:sjson_delete_node;
    sjson_context*c=create(4,64,nullptr);auto*root=mkobj(c);auto*a=putarr(c,root,"frame");
    append(a,mknum(c,0.25));prepend(a,mkstr(c,"first"));append(a,mknum(c,-7));
    putint(c,root,"hp",99);putstr(c,root,"name","synthetic");putf(c,root,"fraction",0.125f);
    putd(c,root,"double",1000.125);putb(c,root,"enabled",true);
    int vals[]={-3,0,1,70000};putints(c,root,"vector",vals,4);
    assert(find(root,"frame")==a&&findnc(root,"FRAME")==a&&count(a)==3&&getint(root,"hp",0)==99);
    assert(getint(root,"missing",17)==17&&!strcmp(getstr(root,"name",""),"synthetic"));
    int got[4]={};assert(getints(got,4,root,"vector")&&!memcmp(got,vals,sizeof(vals)));
    auto*tmp=mkstr(c,"temporary");append(a,tmp);remove(tmp);del(c,tmp);assert(count(a)==3);
    char err[256]={};assert(check(root,err));
    char*text=stringify(c,root,"\t");assert(text);std::string result(text);release(c,text);
    destroy(c);assert(live==0);return result;
}
static size_t outerLive;
static void *outer_alloc(size_t n,int,const char*,const char*){++outerLive;return malloc(n);}
static void *outer_realloc(void*p,size_t n,int,const char*,const char*){assert(p);return realloc(p,n);}
static void outer_free(void*p){if(p){assert(outerLive);--outerLive;free(p);}}
static void outer_fatal(int,const char*,const char*){abort();}
static void outer_abort(const char*,const char*,unsigned){abort();}
static void nested(){
    EdukeSjsonAllocator outer{outer_alloc,outer_realloc,outer_free,outer_fatal,outer_abort};
    auto*previous=eduke_core_sjson_push(&outer);
    auto*ctx=eduke_core_sjson_create_context(8,64,nullptr);assert(ctx&&outerLive);
    auto saved=outerLive;
    (void)constructed(false,3);assert(outerLive==saved&&live==0);
    assert(eduke_core_sjson_decode(ctx,"[1,2,3]"));
    eduke_core_sjson_destroy_context(ctx);assert(outerLive==0);
    eduke_core_sjson_pop(previous);
}
int main() {
    const std::vector<std::string> cases={
        "null","true","false","0","-0","1.25e-3","1e100","-5.5","\"text\"","\"\\u0416\\u2665\"",
        "\"\\uD834\\uDD1E\"","\"a\\nb\\t\\\\\\\"\"","[]","{}",
        "[1,\"x\",null,true,false,{\"x\":[2,3,[]]}]","{\"same\":1,\"same\":2,\"case\":\"X\"}",
        "  \r\n{\"nested\":{\"array\":[{\"int\":17}]}}\t", "", "{","[", "{\"a\":}","[1,]",
        "{\"x\":1,}", "null extra","01","1e","1e+","\"\\q\"","\"\\uGGGG\"","\"unterminated",
        "tru","[1 2]","{\"a\" 1}","{\"x\":false}garbage","\"\\uD800\"","\"\\uDC00\"",
        std::string("{\"long\":\"")+std::string(12000,'v')+"\"}"};
    for(auto &input:cases)assert(roundtrip(true,input.c_str(),1)==roundtrip(false,input.c_str(),2));
    assert(constructed(true,1)==constructed(false,2));nested();
    std::array<std::thread,4> threads;
    for(int i=0;i<4;++i)threads[i]=std::thread([&,i]{for(auto &input:cases)assert(roundtrip(true,input.c_str(),10+i*2)==roundtrip(false,input.c_str(),11+i*2));});
    for(auto&t:threads)t.join();
    printf("PASS %zu synthetic valid/malformed JSON cases: exact compact/pretty output, allocation counts, reset, lookups, construction/mutation, nested owner restoration, and four concurrent independent contexts\n",cases.size());
    auto leak=roundtrip(true,cases.back().c_str(),8);printf("Original long-string growth leak reproduced exactly: %zu page / %zu bytes; synthetic heap cleaned, production unchanged.\n",leak.leaked,leak.leakedBytes);
}
