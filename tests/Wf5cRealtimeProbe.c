// Linux glibc qualification helper. Build only for the explicit LD_PRELOAD run.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

extern void* __libc_malloc(size_t);
extern void* __libc_calloc(size_t, size_t);
extern void* __libc_realloc(void*, size_t);
extern void __libc_free(void*);
extern void* __libc_memalign(size_t, size_t);

static _Thread_local int enabled;
static _Thread_local uint64_t allocations, releases, locks;
static int (*real_mutex_lock)(pthread_mutex_t*);
static int (*real_spin_lock)(pthread_spinlock_t*);

__attribute__((constructor)) static void initialise(void)
{
    real_mutex_lock = dlsym(RTLD_NEXT, "pthread_mutex_lock");
    real_spin_lock = dlsym(RTLD_NEXT, "pthread_spin_lock");
}

void wf5c_begin(void)
{
    allocations = releases = locks = 0;
    enabled = 1;
}

void wf5c_end(uint64_t* result)
{
    enabled = 0;
    result[0] = allocations;
    result[1] = releases;
    result[2] = locks;
}

void* malloc(size_t n)
{
    if (enabled) ++allocations;
    return __libc_malloc(n);
}

void* calloc(size_t n, size_t bytes)
{
    if (enabled) ++allocations;
    return __libc_calloc(n, bytes);
}

void* realloc(void* p, size_t n)
{
    if (enabled) ++allocations;
    return __libc_realloc(p, n);
}

void free(void* p)
{
    if (enabled && p) ++releases;
    __libc_free(p);
}

void* aligned_alloc(size_t alignment, size_t bytes)
{
    if (enabled) ++allocations;
    return __libc_memalign(alignment, bytes);
}

int pthread_mutex_lock(pthread_mutex_t* lock)
{
    if (enabled) ++locks;
    return real_mutex_lock(lock);
}

int pthread_spin_lock(pthread_spinlock_t* lock)
{
    if (enabled) ++locks;
    return real_spin_lock(lock);
}
