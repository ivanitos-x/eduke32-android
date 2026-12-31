/* Compiled into SDL2 only in diagnostics-enabled Android builds. */
#include "frame_timing_ring.h"
#include "../../SDL/src/video/android/SDL_androidframetime.h"
#include "SDL_atomic.h"
#include <jni.h>
#include <time.h>

enum { FRAME_GRAPH_FIELDS = 3, FRAME_GRAPH_HEADER = 2,
       FRAME_GRAPH_BUFFER = FRAME_GRAPH_HEADER + FRAME_GRAPH_FIELDS * FRAME_GRAPH_CAPACITY };
#define FRAME_GRAPH_PUBLISH_NS UINT64_C(250000000)

/* UI controls only this atomic generation; the render thread owns the ring. */
static SDL_atomic_t graph_control, graph_segment;
static FrameGraphRing graph_ring;
static uint64_t last_publish;
static unsigned published_count;
static SDL_SpinLock snapshot_lock;
static struct {
    uint32_t control, segment, sequence;
    unsigned count;
    FrameGraphSample samples[FRAME_GRAPH_CAPACITY];
} graph_snapshot;

uint32_t Android_FrameGraphControl(void)
{
    return (uint32_t)SDL_AtomicGet(&graph_control);
}

uint64_t Android_FrameGraphClock(int thread_cpu)
{
    struct timespec stamp;
    if (clock_gettime(thread_cpu ? CLOCK_THREAD_CPUTIME_ID : CLOCK_MONOTONIC, &stamp) != 0
            || stamp.tv_sec < 0 || stamp.tv_nsec < 0)
        return 0;
    return (uint64_t)stamp.tv_sec * UINT64_C(1000000000) + (uint64_t)stamp.tv_nsec;
}

/* Publish a bounded snapshot at most 4 times/s, apart from the first
   sample/reset. A busy reader never blocks the render thread. */
static void publish(uint32_t control, uint64_t end)
{
    if (!SDL_AtomicTryLock(&snapshot_lock)) return;
    if (control == Android_FrameGraphControl()) {
        graph_snapshot.control = control;
        graph_snapshot.segment = (uint32_t)SDL_AtomicGet(&graph_segment);
        ++graph_snapshot.sequence;
        graph_snapshot.count = graph_ring.count;
        FrameGraphCopy(&graph_ring, graph_snapshot.samples);
        last_publish = end;
        published_count = graph_ring.count;
    }
    SDL_AtomicUnlock(&snapshot_lock);
}

void Android_FrameGraphPresented(uint32_t control, uint64_t token, int result,
                                uint64_t before, uint64_t end, uint64_t cpu)
{
    int segment_changed, had_history, status;
    if (!(control & 1u) || control != Android_FrameGraphControl()) return;
    segment_changed = graph_ring.control != control || graph_ring.token != token;
    had_history = graph_ring.count != 0;
    status = FrameGraphRecord(&graph_ring, control, token, result, before, end, cpu);
    if (segment_changed || (status != FRAME_GRAPH_SAMPLE && had_history))
        SDL_AtomicAdd(&graph_segment, 1);
    if (segment_changed || status != FRAME_GRAPH_SAMPLE)
        last_publish = 0;
    if (segment_changed || (status == FRAME_GRAPH_SAMPLE && (!published_count || !last_publish ||
            (end >= last_publish && end - last_publish >= FRAME_GRAPH_PUBLISH_NS))) ||
            (status != FRAME_GRAPH_SAMPLE && published_count))
        publish(control, end);
}

JNIEXPORT void JNICALL Java_com_codex_eduke32_RuntimeDiagnostics_nativeSetFrameGraphActive(
        JNIEnv *env, jclass cls, jboolean active, jboolean reset)
{
    uint32_t old, next;
    (void)env;
    (void)cls;
    do {
        old = Android_FrameGraphControl();
        if (!reset && (old & 1u) == (active ? 1u : 0u)) return;
        next = ((old + 2u) & ~1u) | (active ? 1u : 0u);
    } while (!SDL_AtomicCAS(&graph_control, (int)old, (int)next));
}

/* UI uses a reusable array. -2 = reset/no current epoch, -1 = unchanged or
   publisher busy. Copying to Java never holds the native snapshot lock. */
JNIEXPORT jint JNICALL Java_com_codex_eduke32_RuntimeDiagnostics_nativeReadFrameGraph(
        JNIEnv *env, jclass cls, jintArray data, jint known_sequence)
{
    jint local[FRAME_GRAPH_BUFFER];
    uint32_t control = Android_FrameGraphControl();
    uint32_t segment = (uint32_t)SDL_AtomicGet(&graph_segment);
    unsigned count, i;
    (void)cls;
    if (!(control & 1u) || !data ||
            (*env)->GetArrayLength(env, data) < FRAME_GRAPH_BUFFER) return -2;
    if (!SDL_AtomicTryLock(&snapshot_lock)) return -1;
    if (graph_snapshot.control != control || graph_snapshot.segment != segment) {
        SDL_AtomicUnlock(&snapshot_lock);
        return -2;
    }
    if (graph_snapshot.sequence == (uint32_t)known_sequence) {
        SDL_AtomicUnlock(&snapshot_lock);
        return -1;
    }
    count = graph_snapshot.count;
    local[0] = (jint)graph_snapshot.sequence;
    local[1] = (jint)count;
    for (i = 0; i < count; ++i) {
        local[FRAME_GRAPH_HEADER + FRAME_GRAPH_FIELDS * i] = graph_snapshot.samples[i].frame_us;
        local[FRAME_GRAPH_HEADER + FRAME_GRAPH_FIELDS * i + 1] = graph_snapshot.samples[i].cpu_us;
        local[FRAME_GRAPH_HEADER + FRAME_GRAPH_FIELDS * i + 2] = graph_snapshot.samples[i].swap_us;
    }
    SDL_AtomicUnlock(&snapshot_lock);
    if (control != Android_FrameGraphControl() || segment != (uint32_t)SDL_AtomicGet(&graph_segment)) return -2;
    (*env)->SetIntArrayRegion(env, data, 0, (jsize)(FRAME_GRAPH_HEADER + FRAME_GRAPH_FIELDS * count), local);
    return (jint)count;
}
