"""Exercise the actual Android frame producer and snapshot JNI against host stubs.
A deterministic busy spinlock models publisher/reader contention; no device or
Android EGL is emulated. The tested .c source is the production Debug SDL unit.
"""
from pathlib import Path
import subprocess, sys, tempfile
root=Path(__file__).resolve().parents[2]
atomic=r"""
#pragma once
#ifdef _WIN32
#include <windows.h>
typedef struct { volatile LONG value; } SDL_atomic_t;
typedef volatile LONG SDL_SpinLock;
static inline int SDL_AtomicGet(SDL_atomic_t *a){return InterlockedCompareExchange(&a->value,0,0);}
static inline int SDL_AtomicCAS(SDL_atomic_t *a,int old,int value){return InterlockedCompareExchange(&a->value,value,old)==old;}
static inline int SDL_AtomicAdd(SDL_atomic_t *a,int value){return InterlockedExchangeAdd(&a->value,value);}
static inline int SDL_AtomicTryLock(SDL_SpinLock *a){return InterlockedCompareExchange(a,1,0)==0;}
static inline void SDL_AtomicUnlock(SDL_SpinLock *a){InterlockedExchange(a,0);}
#else
typedef struct { int value; } SDL_atomic_t;
typedef int SDL_SpinLock;
static inline int SDL_AtomicGet(SDL_atomic_t *a){return __atomic_load_n(&a->value,__ATOMIC_SEQ_CST);}
static inline int SDL_AtomicCAS(SDL_atomic_t *a,int old,int value){return __atomic_compare_exchange_n(&a->value,&old,value,0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST);}
static inline int SDL_AtomicAdd(SDL_atomic_t *a,int value){return __atomic_fetch_add(&a->value,value,__ATOMIC_SEQ_CST);}
static inline int SDL_AtomicTryLock(SDL_SpinLock *a){int zero=0;return __atomic_compare_exchange_n(a,&zero,1,0,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED);}
static inline void SDL_AtomicUnlock(SDL_SpinLock *a){__atomic_store_n(a,0,__ATOMIC_RELEASE);}
#endif
"""
jni=r"""
#pragma once
#include <stdint.h>
#define JNIEXPORT
#define JNICALL
typedef int32_t jint, jsize;
typedef unsigned char jboolean;
typedef void *jclass;
typedef struct FakeArray {jsize length; jint values[386];} *jintArray;
typedef const struct JNINativeInterface_ *JNIEnv;
struct JNINativeInterface_ {
    jsize (*GetArrayLength)(JNIEnv *,jintArray);
    void (*SetIntArrayRegion)(JNIEnv *,jintArray,jsize,jsize,const jint*);
};
"""
fixture=r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 1
#endif
#ifndef CLOCK_THREAD_CPUTIME_ID
#define CLOCK_THREAD_CPUTIME_ID 3
#endif
static int test_clock(int id,struct timespec *t) {
    if(id==CLOCK_THREAD_CPUTIME_ID)return -1;
    t->tv_sec=1;t->tv_nsec=2345;return 0;
}
#define clock_gettime test_clock
#include "frame_timing_android.c"
#undef clock_gettime
static unsigned copies;
static jsize len(JNIEnv *env,jintArray data){(void)env;return data->length;}
static void copy(JNIEnv *env,jintArray a,jsize start,jsize count,const jint *src) {
    (void)env;
    assert(start==0 && count<=a->length);
    /* Deterministic fixture: JNI is called only after release of the lock. */
    assert(SDL_AtomicTryLock(&snapshot_lock));
    SDL_AtomicUnlock(&snapshot_lock);
    memcpy(a->values,src,(size_t)count*sizeof(*src));++copies;
}
static const struct JNINativeInterface_ funcs={len,copy};
static JNIEnv env=&funcs;
static struct FakeArray data={FRAME_GRAPH_BUFFER,{0}};
static jint known=-1;
static void enable(int active,int reset) {
    Java_com_codex_eduke32_RuntimeDiagnostics_nativeSetFrameGraphActive(&env,0,(jboolean)active,(jboolean)reset);
}
static int read(void) {
    int n=Java_com_codex_eduke32_RuntimeDiagnostics_nativeReadFrameGraph(&env,0,&data,known);
    if(n>=0){known=data.values[0];assert(data.values[1]==n);}
    return n;
}
int main(void) {
    uint32_t control,new_control;
    uint64_t token=UINT64_C(0x100000001),end=UINT64_C(1000000000),cpu=UINT64_C(500000000);
    unsigned i, prior_copies;
    assert(Android_FrameGraphClock(0)==UINT64_C(1000002345) && Android_FrameGraphClock(1)==0);
    enable(1,1);control=Android_FrameGraphControl();assert(control&1);
    assert(read()==-2);
    Android_FrameGraphPresented(control,token,0,end-1000000,end,cpu);
    assert(copies==0 && read()==0); // seed only, no invented frame
    end+=11111000;cpu+=4000000;
    Android_FrameGraphPresented(control,token,0,end-2000000,end,cpu);
    assert(read()==1 && data.values[2]==11111 && data.values[3]==4000 && data.values[4]==2000);
    prior_copies=copies;
    for(i=0;i<10;i++){
        end+=11111000;cpu+=4000000;
        Android_FrameGraphPresented(control,token,0,end-2000000,end,cpu);
    }
    assert(copies==prior_copies && read()==-1); // no JNI per presentation, rate limited
    assert(SDL_AtomicTryLock(&snapshot_lock));
    for(i=0;i<30;i++){
        end+=11111000;cpu+=4000000;
        Android_FrameGraphPresented(control,token,0,end-2000000,end,cpu);
    }
    assert(graph_ring.count==41 && read()==-1); // publisher never waits
    SDL_AtomicUnlock(&snapshot_lock);
    end+=11111000;cpu+=4000000;
    Android_FrameGraphPresented(control,token,0,end-2000000,end,cpu);
    assert(read()==42);
    /* A failed swap invalidates the segment even if a reader holds the lock. */
    assert(SDL_AtomicTryLock(&snapshot_lock));
    end+=1000;
    Android_FrameGraphPresented(control,token,-1,end-100,end,cpu);
    SDL_AtomicUnlock(&snapshot_lock);
    assert(read()==-2 && graph_ring.count==0);
    end+=134000000;
    Android_FrameGraphPresented(control,token+1,0,end-2000000,end,cpu);
    assert(read()==0); // drawable change seeds a new baseline
    end+=464000000;cpu+=20000000;
    Android_FrameGraphPresented(control,token+1,0,end-250000000,end,cpu);
    assert(read()==1 && data.values[2]==464000 && data.values[3]==20000 && data.values[4]==250000);
    enable(1,1);new_control=Android_FrameGraphControl();assert(new_control!=control);
    end+=10000000;
    Android_FrameGraphPresented(control,token+1,0,end-1000000,end,cpu);
    assert(read()==-2); // in-flight old epoch result cannot resurrect history
    Android_FrameGraphPresented(new_control,token+1,0,end-1000000,end,cpu);
    assert(read()==0);
    end+=148000000;cpu+=12000000;
    Android_FrameGraphPresented(new_control,token+1,0,end-100000000,end,cpu);
    assert(read()==1 && data.values[2]==148000 && data.values[4]==100000);
    enable(0,1);assert(!(Android_FrameGraphControl()&1));
    assert(read()==-2);
    prior_copies=copies;
    Android_FrameGraphPresented(new_control,token+1,0,end-100000000,end,cpu);
    assert(read()==-2 && copies==prior_copies);
    puts("PASS actual frame producer/snapshot JNI: batch-only copying, nonblocking lock contention, failed/changed epoch, long stalls and disabled control");
    return 0;
}
"""
with tempfile.TemporaryDirectory() as t:
    d=Path(t)
    (d/'SDL_atomic.h').write_text(atomic)
    (d/'jni.h').write_text(jni)
    (d/'fixture.c').write_text(fixture)
    cc=sys.argv[1] if len(sys.argv)>1 else 'cl'
    if cc in ('cl','cl.exe'):
        cmd=[cc,'/nologo','/std:c11','/O2','/I'+str(d),'/I'+str(root/'android/app/jni'),'fixture.c','/Fe:fixture.exe']
        exe=d/'fixture.exe'
    else:
        cmd=[cc,'-std=c11','-O2','-I'+str(d),'-I'+str(root/'android/app/jni'),'fixture.c','-o','fixture']
        exe=d/'fixture'
    subprocess.run(cmd,cwd=d,check=True)
    subprocess.run([str(exe)],cwd=d,check=True)
