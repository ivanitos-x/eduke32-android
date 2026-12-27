
#include <assert.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#if defined(_MSC_VER)
static __declspec(thread) int owner;
#else
static _Thread_local int owner;
#endif
void miniz_test_heap_owner(int id){owner=id;}
typedef union Header {struct{uintptr_t magic;int owner;}v;long double align;}Header;
void *_xmalloc(size_t n){Header *p=(Header*)malloc(sizeof(Header)+n);assert(p&&owner);p->v.magic=0x4512acfd;p->v.owner=owner;return p+1;}
void _xfree(void *q){if(!q)return;Header *p=(Header*)q-1;assert(p->v.magic==0x4512acfd&&p->v.owner==owner);free(p);}
void *_xrealloc(void *q,size_t n){if(!q)return _xmalloc(n);Header *p=(Header*)q-1;assert(p->v.magic==0x4512acfd&&p->v.owner==owner);if(!n){free(p);return NULL;}p=(Header*)realloc(p,sizeof(Header)+n);assert(p);return p+1;}
