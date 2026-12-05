/* Linux/glibc diagnostic. Scope counts to the render thread and timed blocks. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stddef.h>

extern void *__libc_malloc(size_t);
extern void *__libc_calloc(size_t, size_t);
extern void *__libc_realloc(void *, size_t);
extern void __libc_free(void *);

static _Thread_local int active;
static _Thread_local unsigned long allocations, frees, mutex_locks;
extern int real_lock(pthread_mutex_t *);
__asm__(".symver real_lock,__pthread_mutex_lock@GLIBC_2.2.5");

void wf3a_probe_scope(int enabled)
{
    active = enabled;
}

unsigned long wf3a_probe_count(int which)
{
    if (which == 0)
        return allocations;
    if (which == 1)
        return frees;
    return mutex_locks;
}

void *malloc(size_t size)
{
    allocations += active;
    return __libc_malloc(size);
}

void *calloc(size_t count, size_t size)
{
    allocations += active;
    return __libc_calloc(count, size);
}

void *realloc(void *ptr, size_t size)
{
    allocations += active;
    return __libc_realloc(ptr, size);
}

void free(void *ptr)
{
    frees += active && ptr != NULL;
    __libc_free(ptr);
}

int pthread_mutex_lock(pthread_mutex_t *mutex)
{
    mutex_locks += active;
    return real_lock(mutex);
}
