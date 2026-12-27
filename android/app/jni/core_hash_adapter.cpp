#include "compat.h"
#include "baselayer.h"
#include "android_hash_core.h"
namespace {
const AndroidHashOps ops = {
    [](size_t a,size_t s) -> void * { return Xaligned_alloc(a,s); },
    [](size_t a,size_t n,size_t s) -> void * { return Xaligned_calloc(a,n,s); },
    [](const char *s) -> char * { return Xstrdup(s); },
    [](void *p) { Xfree(p); },
    [](void *p) { Xaligned_free(p); },
    [](uint64_t n) { LOG_F(ERROR, "hash_findprime: size %" PRIu64 "requested, consider expanding prime table!", n); },
    []() { fatal_exit("inthash_add(): table full!"); },
    [](bool b) {
#ifdef DEBUGGINGAIDS
        Bassert(b);
#else
        (void)b;
#endif
    }
};
}
void hash_init(hashtable_t *t) { AndroidHash_hash_init(&ops, t); }
void hash_loop(hashtable_t *t, void(*func)(const char *, intptr_t)) { AndroidHash_hash_loop(&ops, t,func); }
void hash_free(hashtable_t *t) { AndroidHash_hash_free(&ops, t); }
void hash_add(hashtable_t *t, const char *s, intptr_t key, int32_t replace) { AndroidHash_hash_add(&ops, t,s,key,replace); }
void hash_delete(hashtable_t *t, const char *s) { AndroidHash_hash_delete(&ops, t,s); }
intptr_t hash_findcase(const hashtable_t * const t, char const * const s) { return AndroidHash_hash_findcase(&ops, t,s); }
intptr_t hash_find(const hashtable_t * const t, char const * const s) { return AndroidHash_hash_find(&ops, t,s); }
void inthash_init(inthashtable_t *t) { AndroidHash_inthash_init(&ops, t); }
void inthash_loop(inthashtable_t const *t, void(*func)(intptr_t, intptr_t)) { AndroidHash_inthash_loop(&ops, t,func); }
void inthash_free(inthashtable_t *t) { AndroidHash_inthash_free(&ops, t); }
void inthash_add(inthashtable_t *t, intptr_t key, intptr_t value, int32_t replace) { AndroidHash_inthash_add(&ops, t,key,value,replace); }
void inthash_delete(inthashtable_t *t, intptr_t key) { AndroidHash_inthash_delete(&ops, t,key); }
intptr_t inthash_find(inthashtable_t const *t, intptr_t key) { return AndroidHash_inthash_find(&ops, t,key); }
