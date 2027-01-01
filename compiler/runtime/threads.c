// Native thread backend embedded in the compiler and linked only when needed.
// All calls into Ocean use explicit C ABI bridges emitted in the support module.
#if !defined(_WIN32)
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <setjmp.h>
#include <limits.h>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
// Ocean's diagnostic runtime uses dprintf; the Windows CRT exposes vsnprintf
// and _write instead. Keep the compatibility symbol local to threading-enabled programs.
int dprintf(int descriptor, const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    va_list copy;
    va_copy(copy, arguments);
    int need = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    if (need < 0) { va_end(arguments); return -1; }
    char stack_buf[256];
    char *buf = (size_t)need + 1 <= sizeof(stack_buf) ? stack_buf : malloc((size_t)need + 1);
    if (!buf) { va_end(arguments); return -1; }
    int len = vsnprintf(buf, (size_t)need + 1, format, arguments);
    va_end(arguments);
    int written = len > 0 ? _write(descriptor, buf, (unsigned int)len) : 0;
    if (buf != stack_buf) free(buf);
    return written;
}
typedef CRITICAL_SECTION Lock;
typedef CONDITION_VARIABLE Cond;
typedef HANDLE Handle;
static void lock_init(Lock *p) { InitializeCriticalSection(p); }
static void lock(Lock *p) { EnterCriticalSection(p); }
static void unlock(Lock *p) { LeaveCriticalSection(p); }
static void cond_init(Cond *p) { InitializeConditionVariable(p); }
static void broadcast(Cond *p) { WakeAllConditionVariable(p); }
static void cond_wait(Cond *p, Lock *m) {
    if (!SleepConditionVariableCS(p, m, 10) && GetLastError() != ERROR_TIMEOUT) abort();
}
static void join(Handle h) { if (WaitForSingleObject(h, INFINITE) != WAIT_OBJECT_0) abort(); CloseHandle(h); }
#else
#include <pthread.h>
#include <time.h>
#include <errno.h>
typedef pthread_mutex_t Lock;
typedef pthread_cond_t Cond;
typedef pthread_t Handle;
static void checked(int status) { if (status) abort(); }
static void lock_init(Lock *p) { checked(pthread_mutex_init(p, NULL)); }
static void lock(Lock *p) { checked(pthread_mutex_lock(p)); }
static void unlock(Lock *p) { checked(pthread_mutex_unlock(p)); }
static void cond_init(Cond *p) {
#if !defined(__APPLE__) && defined(CLOCK_MONOTONIC)
    pthread_condattr_t attr;
    checked(pthread_condattr_init(&attr));
    checked(pthread_condattr_setclock(&attr, CLOCK_MONOTONIC));
    checked(pthread_cond_init(p, &attr));
    pthread_condattr_destroy(&attr);
#else
    checked(pthread_cond_init(p, NULL));
#endif
}
static void broadcast(Cond *p) { checked(pthread_cond_broadcast(p)); }
static void cond_wait(Cond *p, Lock *m) {
#ifdef __APPLE__
    struct timespec rel = { 0, 10000000 };
    int status = pthread_cond_timedwait_relative_np(p, m, &rel);
    if (status && status != ETIMEDOUT) abort();
#elif defined(CLOCK_MONOTONIC)
    struct timespec deadline;
    if (clock_gettime(CLOCK_MONOTONIC, &deadline)) abort();
    deadline.tv_nsec += 10000000;
    if (deadline.tv_nsec >= 1000000000) { deadline.tv_sec++; deadline.tv_nsec -= 1000000000; }
    int status = pthread_cond_timedwait(p, m, &deadline);
    if (status && status != ETIMEDOUT) abort();
#else
    struct timespec deadline;
    if (clock_gettime(CLOCK_REALTIME, &deadline)) abort();
    deadline.tv_nsec += 10000000;
    if (deadline.tv_nsec >= 1000000000) { deadline.tv_sec++; deadline.tv_nsec -= 1000000000; }
    int status = pthread_cond_timedwait(p, m, &deadline);
    if (status && status != ETIMEDOUT) abort();
#endif
}
static void join(Handle h) { checked(pthread_join(h, NULL)); }
#endif

extern void ocean_runtime_thread_invoke(void *code, void *environment);
extern void oc_env_release(void *env);
extern void ocean_runtime_thread_return(void);
extern int ocean_runtime_can_cancel(void);
extern void ocean_runtime_closure_init(void);
extern _Noreturn void oc_panic_sync_closed(void);

typedef struct Thread Thread;
struct Thread {
    int64_t id;
    Handle handle;
#if defined(_WIN32)
    DWORD tid;
#endif
    void *code, *environment;
    int done, yielded, joining, joined;
    _Atomic int cancelled;
    jmp_buf root;
    Thread *next;
};
static Lock registry;
static Cond changed;
static Thread main_thread;
static Thread **buckets;
static size_t nbuckets;
static size_t nthreads;
static int64_t next_id = 1;
static int shutting_down;
_Atomic int32_t ocean_threads_cancel_pending = 0;
static _Thread_local Thread *self;
static _Thread_local int returning;

static size_t hash_thread_id(int64_t id) {
    uint64_t h = (uint64_t)id * 11400714819323198485ULL;
    return (size_t)(h ^ (h >> 30));
}
static void table_insert(Thread *t) {
    if (!buckets || (nthreads + 1) * 2 >= nbuckets) {
        size_t ncap = nbuckets ? nbuckets * 2 : 64;
        Thread **nb = calloc(ncap, sizeof(*nb));
        if (!nb) abort();
        for (size_t i = 0; i < nbuckets; i++) {
            Thread *cur = buckets[i];
            while (cur) {
                Thread *nxt = cur->next;
                size_t b = hash_thread_id(cur->id) & (ncap - 1);
                cur->next = nb[b];
                nb[b] = cur;
                cur = nxt;
            }
        }
        free(buckets);
        buckets = nb;
        nbuckets = ncap;
    }
    size_t b = hash_thread_id(t->id) & (nbuckets - 1);
    t->next = buckets[b];
    buckets[b] = t;
    nthreads++;
}
static void cleanup_sync(void);
static void shutdown_threads(void);
static void init_sync_stripes(void);
static void initialize(void) {
    lock_init(&registry);
    cond_init(&changed);
    init_sync_stripes();
    self = &main_thread;
    // atexit runs in reverse order: join workers before closure/global cleanup.
    ocean_runtime_closure_init();
    if (atexit(shutdown_threads)) abort();
}
#if defined(_WIN32)
static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK initialize_once(PINIT_ONCE p, PVOID arg, PVOID *context) {
    (void)p; (void)arg; (void)context; initialize(); return TRUE;
}
static void ensure(void) { if (!InitOnceExecuteOnce(&once, initialize_once, NULL, NULL)) abort(); }
#else
static pthread_once_t once = PTHREAD_ONCE_INIT;
static void ensure(void) { checked(pthread_once(&once, initialize)); }
#endif
#if defined(_MSC_VER)
#pragma section(".CRT$XCU", read)
static void __cdecl ocean_threads_startup(void) { ensure(); }
__declspec(allocate(".CRT$XCU")) void (__cdecl *ocean_threads_startup_ptr)(void) = ocean_threads_startup;
#else
__attribute__((constructor))
static void ocean_threads_startup(void) { ensure(); }
#endif

static Thread *find(int64_t id) {
    if (id == 0) return &main_thread;
    if (id < 0 || !nbuckets) return NULL;
    size_t b = hash_thread_id(id) & (nbuckets - 1);
    for (Thread *t = buckets[b]; t; t = t->next) if (t->id == id) return t;
    return NULL;
}
static int cancelled(void) {
    return self && !returning && atomic_load_explicit(&self->cancelled, memory_order_acquire) && ocean_runtime_can_cancel();
}
void ocean_threads_checkpoint(void) {
    if (__builtin_expect(!self, 0)) ensure();
    if (__builtin_expect(cancelled(), 0)) ocean_runtime_thread_return();
}
void ocean_threads_begin_return(void) { ensure(); returning = 1; }
static void complete(Thread *t) {
    lock(&registry);
    if (!t->done) {
        t->done = 1;
        if (atomic_load_explicit(&t->cancelled, memory_order_relaxed)) {
            atomic_fetch_sub_explicit(&ocean_threads_cancel_pending, 1, memory_order_release);
        }
    }
    t->yielded = 0;
    broadcast(&changed);
    unlock(&registry);
}
_Noreturn void ocean_threads_exit(void) {
    ensure();
    if (self) {
        if (self != &main_thread) longjmp(self->root, 1);
        complete(&main_thread);
    }
#if defined(_WIN32)
    ExitThread(0);
#else
    pthread_exit(NULL);
#endif
    abort();
}
#if defined(_WIN32)
static DWORD WINAPI start(void *argument) {
#if defined(__x86_64__) || defined(__i386__)
    unsigned short cw;
    __asm__ __volatile__("fnstcw %0" : "=m"(cw));
    cw = (unsigned short)(cw | 0x0300u);
    __asm__ __volatile__("fldcw %0" : : "m"(cw));
#endif
#else
static void *start(void *argument) {
#endif
    Thread *t = argument;
    self = t;
    // Pair with Spawn's registry lock: native handle publication completes
    // before user code or cancellation can inspect this record.
    lock(&registry); unlock(&registry);
    if (!setjmp(t->root)) {
        ocean_threads_checkpoint();
        ocean_runtime_thread_invoke(t->code, t->environment);
    }
    // The thread owns its closure copy (Spawn transferred it).
    oc_env_release(t->environment);
    t->environment = NULL;
    self = NULL;
    complete(t);
#if defined(_WIN32)
    return 0;
#else
    return NULL;
#endif
}
// Spawn takes ownership of environment, releasing it if no thread starts.
int64_t ocean_threads_spawn(void *code, void *environment) {
    if (!code) { oc_env_release(environment); return -1; }
    ensure();
    Thread *t = calloc(1, sizeof(*t));
    if (!t) { oc_env_release(environment); return -1; }
    lock(&registry);
    if (shutting_down || next_id == INT64_MAX) { unlock(&registry); free(t); oc_env_release(environment); return -1; }
    t->code = code;
    t->environment = environment;
    t->id = next_id;
    atomic_init(&t->cancelled, 0);
#if defined(_WIN32)
    t->handle = CreateThread(NULL, 0, start, t, 0, &t->tid);
    int failed = t->handle == NULL;
#else
    // Darwin defaults new pthreads to 512 KiB, which is too small for native
    // Ocean parsing and other recursive code. Preserve larger host defaults.
    pthread_attr_t attributes;
    int failed = pthread_attr_init(&attributes);
    if (!failed) {
        size_t stack_size = 0;
        failed = pthread_attr_getstacksize(&attributes, &stack_size);
        const size_t minimum_stack = 8 * 1024 * 1024;
        if (!failed && stack_size < minimum_stack)
            failed = pthread_attr_setstacksize(&attributes, minimum_stack);
        if (!failed) failed = pthread_create(&t->handle, &attributes, start, t);
        pthread_attr_destroy(&attributes);
    }
#endif
    if (failed) { unlock(&registry); free(t); oc_env_release(environment); return -1; }
    next_id++;
    table_insert(t);
    int64_t id = t->id;
    unlock(&registry);
    return id;
}
int64_t ocean_threads_current(void) { ensure(); return self ? self->id : -1; }
int32_t ocean_threads_is_done(int64_t id) {
    ensure(); lock(&registry);
    Thread *t = find(id);
    int result = t ? t->done : -1;
    unlock(&registry); return result;
}
int32_t ocean_threads_await(int64_t id) {
    ensure(); lock(&registry);
    Thread *t = find(id);
    if (!t || t == self) { unlock(&registry); return t ? -2 : -1; }
    while (!t->done || t->joining) {
        if (cancelled()) { unlock(&registry); ocean_runtime_thread_return(); }
        cond_wait(&changed, &registry);
    }
    if (t == &main_thread || t->joined) {
        unlock(&registry);
        ocean_threads_checkpoint();
        return 0;
    }
    t->joining = 1;
    Handle h = t->handle;
    unlock(&registry);
    join(h);
    lock(&registry);
    t->joined = 1;
    t->joining = 0;
    broadcast(&changed);
    unlock(&registry);
    ocean_threads_checkpoint(); return 0;
}
void ocean_threads_yield(void) {
    ensure();
    if (!self) { ocean_threads_checkpoint(); return; }
    lock(&registry);
    self->yielded = 1;
    while (self->yielded && !cancelled()) cond_wait(&changed, &registry);
    self->yielded = 0;
    unlock(&registry);
    ocean_threads_checkpoint();
}
int32_t ocean_threads_wake(int64_t id) {
    ensure(); lock(&registry);
    Thread *t = find(id);
    if (!t) { unlock(&registry); return -1; }
    if (t->yielded) { t->yielded = 0; broadcast(&changed); }
    unlock(&registry); return 0;
}
int32_t ocean_threads_kill(int64_t id) {
    ensure(); lock(&registry);
    Thread *t = find(id);
    if (!t) { unlock(&registry); return -1; }
    if (!t->done && !atomic_exchange_explicit(&t->cancelled, 1, memory_order_acq_rel)) {
        atomic_fetch_add_explicit(&ocean_threads_cancel_pending, 1, memory_order_release);
    }
    broadcast(&changed);
    unlock(&registry);
    ocean_threads_checkpoint(); return 0;
}
static int is_current_os_thread(const Thread *t) {
    if (!t) return 0;
    if (t == self) return 1;
#if defined(_WIN32)
    return t != &main_thread && t->tid == GetCurrentThreadId();
#else
    return t != &main_thread && pthread_equal(t->handle, pthread_self());
#endif
}
static void shutdown_threads(void) {
    lock(&registry);
    if (self != &main_thread && (self || !main_thread.done)) {
        // Worker-initiated exit: preserve caller exit status without freeing shared storage.
        unlock(&registry); return;
    }
    shutting_down = 1;
    main_thread.done = 1;
    broadcast(&changed);
    returning = 1;
    // No worker can be spawned or removed during this walk.
    for (size_t b = 0; b < nbuckets; b++) {
        for (Thread *t = buckets[b]; t; t = t->next) {
            // A successful native join invalidates the handle.
            if (t->joined || (!t->joining && is_current_os_thread(t))) continue;
            int64_t id = t->id;
            unlock(&registry);
            ocean_threads_await(id);
            lock(&registry);
        }
    }
    for (size_t b = 0; b < nbuckets; b++) {
        Thread *t = buckets[b];
        while (t) {
            Thread *next = t->next;
            if (t == self) self = NULL;
#if defined(_WIN32)
            if (!t->joined) CloseHandle(t->handle);
#endif
            free(t); t = next;
        }
    }
    free(buckets);
    buckets = NULL;
    nbuckets = 0;
    nthreads = 0;
    unlock(&registry);
    cleanup_sync();
}

// Both public synchronization types contain a single zero-initialized word.
#define SYNC_CLOSED UINTPTR_MAX
typedef struct Sync Sync;
static Sync *sync_head;
typedef struct {
    Lock mu;
    char pad[64];
} SyncStripe;
static SyncStripe sync_stripes[64];
static void init_sync_stripes(void) {
    for (int i = 0; i < 64; i++) lock_init(&sync_stripes[i].mu);
}
static Lock *sync_stripe_lock(void *slot) {
    return &sync_stripes[((uintptr_t)slot >> 4) & 63u].mu;
}
struct Sync {
    Sync *prev, *next;
    Lock gate;
    Cond changed;
    _Atomic size_t refs;
    _Atomic int closed;
    _Atomic int state; // 0 = unlocked, 1 = locked (no waiters), 2 = locked (waiters)
    int64_t count, waiters;
};
static void free_sync(Sync *s) {
#if defined(_WIN32)
    DeleteCriticalSection(&s->gate);
#else
    checked(pthread_mutex_destroy(&s->gate));
    checked(pthread_cond_destroy(&s->changed));
#endif
    free(s);
}
static void sync_acquire(Sync *s) {
    atomic_fetch_add_explicit(&s->refs, 1, memory_order_relaxed);
}
static void sync_release(Sync *s) {
    if (atomic_fetch_sub_explicit(&s->refs, 1, memory_order_acq_rel) == 1) {
        free_sync(s);
    }
}
static int sync_is_closed(Sync *s) {
    return atomic_load_explicit(&s->closed, memory_order_acquire);
}
static void sync_close_object(Sync *s) {
    lock(&s->gate);
    atomic_store_explicit(&s->closed, 1, memory_order_release);
    broadcast(&s->changed);
    unlock(&s->gate);
    sync_release(s);
}
static Sync *sync_alloc_locked(void *slot, int initial_state, int extra_ref) {
    Sync *s = calloc(1, sizeof(*s));
    if (!s) abort();
    lock_init(&s->gate);
    cond_init(&s->changed);
    atomic_init(&s->refs, (size_t)(1 + extra_ref));
    atomic_init(&s->closed, 0);
    atomic_init(&s->state, initial_state);
    _Atomic(uintptr_t) *location = slot;
    atomic_store_explicit(location, (uintptr_t)s, memory_order_release);
    lock(&registry);
    s->next = sync_head;
    if (sync_head) sync_head->prev = s;
    sync_head = s;
    unlock(&registry);
    return s;
}
static Sync *synchronizer(void *slot) {
    if (!slot) return NULL;
    _Atomic(uintptr_t) *location = slot;
    Lock *sl = sync_stripe_lock(slot);
    lock(sl);
    uintptr_t present = atomic_load_explicit(location, memory_order_acquire);
    if (present == SYNC_CLOSED) {
        unlock(sl);
        return NULL;
    }
    Sync *s;
    if (!present) {
        s = sync_alloc_locked(slot, 0, 1);
    } else {
        s = (Sync *)present;
        if (sync_is_closed(s)) {
            unlock(sl);
            return NULL;
        }
        sync_acquire(s);
    }
    unlock(sl);
    return s;
}
static Sync *sync_enter(void *slot) {
    if (__builtin_expect(!self, 0)) ensure();
    Sync *s = synchronizer(slot);
    if (!s) oc_panic_sync_closed();
    lock(&s->gate);
    if (sync_is_closed(s)) {
        unlock(&s->gate);
        sync_release(s);
        oc_panic_sync_closed();
    }
    return s;
}
static void destroy_sync_slot(void *slot) {
    if (!slot) return;
    ensure();
    _Atomic(uintptr_t) *location = slot;
    Lock *sl = sync_stripe_lock(slot);
    lock(sl);
    uintptr_t present = atomic_exchange_explicit(location, SYNC_CLOSED, memory_order_acq_rel);
    if (!present || present == SYNC_CLOSED) {
        unlock(sl);
        if (present == SYNC_CLOSED) oc_panic_sync_closed();
        return;
    }
    Sync *s = (Sync *)present;
    lock(&registry);
    if (s->prev) s->prev->next = s->next;
    else sync_head = s->next;
    if (s->next) s->next->prev = s->prev;
    s->prev = NULL;
    s->next = NULL;
    unlock(&registry);
    unlock(sl);
    sync_close_object(s);
}
void ocean_threads_mutex_lock(void *slot) {
    if (!slot) oc_panic_sync_closed();
    if (__builtin_expect(!self, 0)) ensure();
    if (__builtin_expect(cancelled(), 0)) ocean_runtime_thread_return();
    _Atomic(uintptr_t) *location = slot;
    Lock *sl = sync_stripe_lock(slot);
    lock(sl);
    uintptr_t present = atomic_load_explicit(location, memory_order_acquire);
    if (present == SYNC_CLOSED) {
        unlock(sl);
        oc_panic_sync_closed();
    }
    if (!present) {
        (void)sync_alloc_locked(slot, 1, 0);
        unlock(sl);
        return;
    }
    Sync *s = (Sync *)present;
    if (sync_is_closed(s)) {
        unlock(sl);
        oc_panic_sync_closed();
    }
    int expected = 0;
    if (__builtin_expect(atomic_compare_exchange_strong_explicit(
            &s->state, &expected, 1, memory_order_acquire, memory_order_relaxed), 1)) {
        unlock(sl);
        return;
    }
    sync_acquire(s);
    unlock(sl);
    lock(&s->gate);
    for (;;) {
        if (sync_is_closed(s)) { unlock(&s->gate); sync_release(s); oc_panic_sync_closed(); }
        if (cancelled()) { unlock(&s->gate); sync_release(s); ocean_runtime_thread_return(); }
        int cur = atomic_load_explicit(&s->state, memory_order_acquire);
        if (cur == 0) {
            int want = (s->waiters > 0) ? 2 : 1;
            if (atomic_compare_exchange_strong_explicit(&s->state, &cur, want,
                    memory_order_acquire, memory_order_relaxed)) {
                unlock(&s->gate);
                sync_release(s);
                return;
            }
            continue;
        }
        if (cur == 1) {
            if (!atomic_compare_exchange_strong_explicit(&s->state, &cur, 2,
                    memory_order_acq_rel, memory_order_relaxed)) {
                continue;
            }
        }
        s->waiters++;
        cond_wait(&s->changed, &s->gate);
        s->waiters--;
    }
}
int32_t ocean_threads_mutex_try_lock(void *slot) {
    if (!slot) oc_panic_sync_closed();
    if (__builtin_expect(!self, 0)) ensure();
    _Atomic(uintptr_t) *location = slot;
    Lock *sl = sync_stripe_lock(slot);
    lock(sl);
    uintptr_t present = atomic_load_explicit(location, memory_order_acquire);
    if (present == SYNC_CLOSED) {
        unlock(sl);
        oc_panic_sync_closed();
    }
    if (!present) {
        (void)sync_alloc_locked(slot, 1, 0);
        unlock(sl);
        return 1;
    }
    Sync *s = (Sync *)present;
    if (sync_is_closed(s)) {
        unlock(sl);
        oc_panic_sync_closed();
    }
    int expected = 0;
    int result = atomic_compare_exchange_strong_explicit(
        &s->state, &expected, 1, memory_order_acquire, memory_order_relaxed);
    unlock(sl);
    return result;
}
int32_t ocean_threads_mutex_unlock(void *slot) {
    if (!slot) oc_panic_sync_closed();
    if (__builtin_expect(!self, 0)) ensure();
    _Atomic(uintptr_t) *location = slot;
    Lock *sl = sync_stripe_lock(slot);
    lock(sl);
    uintptr_t present = atomic_load_explicit(location, memory_order_acquire);
    if (present == SYNC_CLOSED) {
        unlock(sl);
        oc_panic_sync_closed();
    }
    if (!present) {
        unlock(sl);
        return -1;
    }
    Sync *s = (Sync *)present;
    if (sync_is_closed(s)) {
        unlock(sl);
        oc_panic_sync_closed();
    }
    int expected = 1;
    if (__builtin_expect(atomic_compare_exchange_strong_explicit(
            &s->state, &expected, 0, memory_order_release, memory_order_relaxed), 1)) {
        unlock(sl);
        return 0;
    }
    if (expected == 0) {
        unlock(sl);
        return -1;
    }
    sync_acquire(s);
    unlock(sl);
    lock(&s->gate);
    if (sync_is_closed(s)) { unlock(&s->gate); sync_release(s); oc_panic_sync_closed(); }
    int prev = atomic_exchange_explicit(&s->state, 0, memory_order_release);
    if (prev == 0) { unlock(&s->gate); sync_release(s); return -1; }
    if (s->waiters > 0) broadcast(&s->changed);
    unlock(&s->gate);
    sync_release(s);
    return 0;
}
void ocean_threads_mutex_destroy(void *slot) { destroy_sync_slot(slot); }
void ocean_threads_mutex_close(void *slot) { destroy_sync_slot(slot); }
int32_t ocean_threads_group_add(void *slot, int64_t delta) {
    Sync *s = sync_enter(slot);
    if (delta < -s->count) { unlock(&s->gate); sync_release(s); return -1; }
    if (delta > INT64_MAX - s->count) { unlock(&s->gate); sync_release(s); return -2; }
    if (delta > 0 && s->count == 0 && s->waiters) { unlock(&s->gate); sync_release(s); return -3; }
    s->count += delta;
    if (!s->count && s->waiters > 0) broadcast(&s->changed);
    unlock(&s->gate);
    sync_release(s);
    return 0;
}
void ocean_threads_group_wait(void *slot) {
    Sync *s = sync_enter(slot);
    if (s->count) {
        s->waiters++;
        while (s->count && !sync_is_closed(s)) {
            if (cancelled()) {
                s->waiters--; unlock(&s->gate); sync_release(s); ocean_runtime_thread_return();
            }
            cond_wait(&s->changed, &s->gate);
        }
        s->waiters--;
        if (sync_is_closed(s)) {
            unlock(&s->gate);
            sync_release(s);
            oc_panic_sync_closed();
        }
    }
    unlock(&s->gate);
    sync_release(s);
    ocean_threads_checkpoint();
}
/* Native regression tests use this snapshot to wait for the actual wait boundary. */
int64_t ocean_threads_sync_waiters(void *slot) {
    Sync *s = sync_enter(slot);
    int64_t count = s->waiters;
    unlock(&s->gate);
    sync_release(s);
    return count;
}
void ocean_threads_group_destroy(void *slot) { destroy_sync_slot(slot); }
void ocean_threads_group_close(void *slot) { destroy_sync_slot(slot); }

static void cleanup_sync(void) {
    lock(&registry);
    while (sync_head) {
        Sync *s = sync_head;
        sync_head = s->next;
        if (sync_head) sync_head->prev = NULL;
        s->prev = NULL;
        s->next = NULL;
        unlock(&registry);
        sync_close_object(s);
        lock(&registry);
    }
    unlock(&registry);
}

_Noreturn void ocean_threads_panic_exit(int32_t status) { _Exit(status); }
