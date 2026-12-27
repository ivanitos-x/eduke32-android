#pragma once
#include "hash.h"
struct AndroidHashOps {
    void *(*alloc)(size_t,size_t);
    void *(*calloc)(size_t,size_t,size_t);
    char *(*strdup)(const char *);
    void (*free)(void *);
    void (*alignedFree)(void *);
    void (*tooLarge)(uint64_t);
    void (*full)();
    void (*check)(bool);
};
extern "C" {
void AndroidHash_hash_init(const AndroidHashOps *ops, hashtable_t *t);
void AndroidHash_hash_loop(const AndroidHashOps *ops, hashtable_t *t, void (*func)(const char *, intptr_t));
void AndroidHash_hash_free(const AndroidHashOps *ops, hashtable_t *t);
void AndroidHash_hash_add(const AndroidHashOps *ops, hashtable_t *t, const char *s, intptr_t key, int32_t replace);
void AndroidHash_hash_delete(const AndroidHashOps *ops, hashtable_t *t, const char *s);
intptr_t AndroidHash_hash_findcase(const AndroidHashOps *ops, hashtable_t const *t, char const *s);
intptr_t AndroidHash_hash_find(const AndroidHashOps *ops, hashtable_t const *t, char const *s);
void AndroidHash_inthash_init(const AndroidHashOps *ops, inthashtable_t *t);
void AndroidHash_inthash_loop(const AndroidHashOps *ops, inthashtable_t const *t, void (*func)(intptr_t, intptr_t));
void AndroidHash_inthash_free(const AndroidHashOps *ops, inthashtable_t *t);
void AndroidHash_inthash_add(const AndroidHashOps *ops, inthashtable_t *t, intptr_t key, intptr_t value, int32_t replace);
void AndroidHash_inthash_delete(const AndroidHashOps *ops, inthashtable_t *t, intptr_t key);
intptr_t AndroidHash_inthash_find(const AndroidHashOps *ops, inthashtable_t const *t, intptr_t key);
}
