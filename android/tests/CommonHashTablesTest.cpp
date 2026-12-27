// Build against native hash.cpp and against the core+adapter; compare stdout bytes.
#include "compat.h"
#include "hash.h"
#include <random>
#include <string>
#include <vector>
int allocs=0,frees=0,logs=0;
static void stringItem(const char *s,intptr_t k){printf("s:%s:%lld;",s,(long long)k);}
static void integerItem(intptr_t k,intptr_t v){printf("i:%lld:%lld;",(long long)k,(long long)v);}
static void strings()
{
    std::mt19937 rng(1452);
    for(unsigned sz: {0u,1u,10u,11u,12u,13u,14u,17u,18u,36u,37u,38u,100u,997u,998u})
    {
        hashtable_t a{},b{};a.size=sz;b.size=sz+1;hash_init(&a);hash_init(&b);
        printf("P%u,%u;",a.prime.v,b.prime.v);
        for(int k=0;k<180;++k) {
            auto n=std::to_string(rng()%45);
            std::string key=(k%3?"tile":"TILE")+n;
            hash_add(&a,key.c_str(),k,k%2);hash_add(&b,key.c_str(),-k,1);
            printf("%lld,%lld;",(long long)hash_find(&a,key.c_str()),(long long)hash_findcase(&b,("TILE"+n).c_str()));
            if(k%7==0)hash_delete(&a,key.c_str());
        }
        hash_loop(&a,stringItem);hash_loop(&b,stringItem);hash_free(&a);hash_free(&b);
    }
}
static void integers()
{
    std::mt19937 rng(1703);
    for(unsigned sz:{0u,11u,12u,18u,36u,38u,99u,100u,997u,998u})
    {
        inthashtable_t a{},b{};a.count=sz;b.count=sz+1;inthash_init(&a);inthash_init(&b);
        printf("P%u,%u;",a.prime.v,b.prime.v);
        for(unsigned k=0;k<a.prime.v/3;++k) {
            intptr_t key=(intptr_t)rng();
            if(k%3==0)key=-key;
            inthash_add(&a,key,k,0);inthash_add(&b,key,-(intptr_t)k,1);
            inthash_add(&a,key,k+55,0);inthash_add(&b,key,k+55,1);
            printf("%lld,%lld;",(long long)inthash_find(&a,key),(long long)inthash_find(&b,key));
            if(k%5==0){inthash_delete(&a,key);printf("%lld;",(long long)inthash_find(&a,key));}
        }
        inthash_loop(&a,integerItem);inthash_loop(&b,integerItem);inthash_free(&a);inthash_free(&b);
    }

}
int main(int argc, char **argv)
{
    if(argc>1) {
        inthashtable_t full{}; full.count=11; inthash_init(&full);
        for(int k=0;k<30;k++) inthash_add(&full,k,k+1,0);
        return 3;
    }
    strings();integers();
    hashtable_t limit{};limit.size=1056050;hash_init(&limit);printf("large=%u;",limit.prime.v);hash_free(&limit);
    printf("alloc=%d free=%d logs=%d",allocs,frees,logs);
    return allocs!=frees || logs!=1;
}
