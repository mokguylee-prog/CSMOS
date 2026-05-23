#ifndef SMOS_SYNC_MUTEX_H
#define SMOS_SYNC_MUTEX_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    volatile bool locked;
} KMutex;

typedef struct {
    KMutex *mutex;
    uint64_t saved_rflags;
} KMutexGuard;

#define KMUTEX_INITIALIZER { false }

void kmutex_init(KMutex *mutex);
KMutexGuard kmutex_lock(KMutex *mutex);
void kmutex_unlock(KMutexGuard *guard);

#endif
