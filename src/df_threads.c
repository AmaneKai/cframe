#include "df_api.h"
#include "df_internal.h"

/*
 * Threads, only with DF_THREADS. Without it every task runs on the caller's
 * thread, and the library needs nothing beyond standard C.
 *
 * df__parallel(n, workers, fn, ctx) runs fn(ctx, task, worker) for every task
 * below n. A worker takes the next task when it is free. `worker` is below
 * `workers`, so a task can use buffers that belong to its worker.
 *
 * Errors: df_error() is per thread. A task that fails must record why in ctx,
 * and the caller sets the message.
 */

typedef void (*df__task_fn)(void *ctx, size_t task, size_t worker);

#define DF__MAX_WORKERS 64

/* Below this many rows, starting threads costs more than they save. */
#ifndef DF_PARALLEL_MIN_ROWS
#  define DF_PARALLEL_MIN_ROWS 50000
#endif

#ifdef DF_THREADS

#if defined(_MSC_VER)
#  include <windows.h>
#  include <intrin.h>
typedef volatile long df__counter;
#  define DF__NEXT(c) ((size_t)(_InterlockedIncrement(c) - 1))
typedef HANDLE df__thread;
typedef CRITICAL_SECTION df__mutex;
#  define DF__MUTEX_INIT(m)    InitializeCriticalSection(m)
#  define DF__MUTEX_LOCK(m)    EnterCriticalSection(m)
#  define DF__MUTEX_UNLOCK(m)  LeaveCriticalSection(m)
#  define DF__MUTEX_FREE(m)    DeleteCriticalSection(m)
#else
#  if defined(__STDC_NO_ATOMICS__)
#    error "DF_THREADS needs C11 atomics"
#  endif
#  include <pthread.h>
#  include <stdatomic.h>
#  include <unistd.h>
typedef atomic_size_t df__counter;
#  define DF__NEXT(c) atomic_fetch_add((c), 1)
typedef pthread_t df__thread;
typedef pthread_mutex_t df__mutex;
#  define DF__MUTEX_INIT(m)    ((void)pthread_mutex_init((m), NULL))
#  define DF__MUTEX_LOCK(m)    ((void)pthread_mutex_lock(m))
#  define DF__MUTEX_UNLOCK(m)  ((void)pthread_mutex_unlock(m))
#  define DF__MUTEX_FREE(m)    ((void)pthread_mutex_destroy(m))
#endif

#if defined(_MSC_VER)
static volatile long df__thread_limit = 0; /* 0: one thread for each core */
#else
static atomic_int df__thread_limit = 0;    /* 0: one thread for each core */
#endif

DF_API void df_set_threads(int n)
{
    int v = n < 0 ? 0 : n;
#if defined(_MSC_VER)
    _InterlockedExchange(&df__thread_limit, (long)v);
#else
    atomic_store_explicit(&df__thread_limit, v, memory_order_relaxed);
#endif
}

DF_API int df_threads(void)
{
#if defined(_MSC_VER)
    long n = _InterlockedCompareExchange(&df__thread_limit, 0, 0);
#else
    long n = atomic_load_explicit(&df__thread_limit, memory_order_relaxed);
#endif
    if (n == 0) {
#if defined(_MSC_VER)
        SYSTEM_INFO info;
        GetSystemInfo(&info);
        n = (long)info.dwNumberOfProcessors;
#else
        n = sysconf(_SC_NPROCESSORS_ONLN);
#endif
    }
    if (n < 1) n = 1;
    return n > DF__MAX_WORKERS ? DF__MAX_WORKERS : (int)n;
}

typedef struct {
    df__task_fn fn;
    void       *ctx;
    size_t      ntasks;
    df__counter next;
} df__job;

typedef struct {
    df__job *job;
    size_t   worker;
} df__worker;

static void df__work(df__worker *w)
{
    df__job *job = w->job;
    for (size_t t = DF__NEXT(&job->next); t < job->ntasks; t = DF__NEXT(&job->next))
        job->fn(job->ctx, t, w->worker);
}

#if defined(_MSC_VER)
static DWORD WINAPI df__thread_main(LPVOID arg)
{
    df__work((df__worker *)arg);
    return 0;
}
#else
static void *df__thread_main(void *arg)
{
    df__work((df__worker *)arg);
    return NULL;
}
#endif

DF__PRIV void df__parallel(size_t ntasks, size_t workers, df__task_fn fn, void *ctx)
{
    if (!fn || ntasks == 0)
        return;

    if (workers > ntasks) workers = ntasks;
    if (workers > DF__MAX_WORKERS) workers = DF__MAX_WORKERS;

    df__job job;
    job.fn = fn;
    job.ctx = ctx;
    job.ntasks = ntasks;
    job.next = 0;

    df__thread threads[DF__MAX_WORKERS];
    df__worker args[DF__MAX_WORKERS];
    size_t started = 0;

    /* The caller is worker 0. A thread that cannot start is not an error:
     * the other workers take its tasks. */
    for (size_t i = 1; i < workers; i++) {
        args[started].job = &job;
        args[started].worker = started + 1;
#if defined(_MSC_VER)
        threads[started] = CreateThread(NULL, 0, df__thread_main, &args[started], 0, NULL);
        if (!threads[started])
            break;
#else
        if (pthread_create(&threads[started], NULL, df__thread_main, &args[started]) != 0)
            break;
#endif
        started++;
    }

    df__worker self = { &job, 0 };
    df__work(&self);

    for (size_t i = 0; i < started; i++) {
#if defined(_MSC_VER)
        WaitForSingleObject(threads[i], INFINITE);
        CloseHandle(threads[i]);
#else
        pthread_join(threads[i], NULL);
#endif
    }
}

#else /* !DF_THREADS */

typedef char df__mutex;
#define DF__MUTEX_INIT(m)    ((void)(*(m) = 0))
#define DF__MUTEX_LOCK(m)    ((void)(m))
#define DF__MUTEX_UNLOCK(m)  ((void)(m))
#define DF__MUTEX_FREE(m)    ((void)(m))

DF_API void df_set_threads(int n)
{
    (void)n;
}

DF_API int df_threads(void)
{
    return 1;
}

DF__PRIV void df__parallel(size_t ntasks, size_t workers, df__task_fn fn, void *ctx)
{
    (void)workers;
    for (size_t t = 0; t < ntasks; t++)
        fn(ctx, t, 0);
}

#endif /* DF_THREADS */
