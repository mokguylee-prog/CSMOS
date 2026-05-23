#include "smos/sync/mutex.h"
#include "smos/io.h"

void kmutex_init(KMutex *mutex) {
    mutex->locked = false;
}

KMutexGuard kmutex_lock(KMutex *mutex) {
    uint64_t saved = read_rflags();
    cli();

    while (__atomic_test_and_set(&mutex->locked, __ATOMIC_ACQUIRE)) {
        cpu_relax();
    }

    KMutexGuard guard = {
        .mutex = mutex,
        .saved_rflags = saved,
    };
    return guard;
}

void kmutex_unlock(KMutexGuard *guard) {
    __atomic_clear(&guard->mutex->locked, __ATOMIC_RELEASE);
    if ((guard->saved_rflags & (1ULL << 9)) != 0) {
        sti();
    }
}
