#include "smos/sync/semaphore.h"
#include "smos/io.h"

void semaphore_init(Semaphore *sem, int initial) {
    __atomic_store_n(&sem->count, initial, __ATOMIC_RELEASE);
}

void semaphore_wait(Semaphore *sem) {
    for (;;) {
        int cur = __atomic_load_n(&sem->count, __ATOMIC_ACQUIRE);
        if (cur > 0 && __atomic_compare_exchange_n(
                &sem->count, &cur, cur - 1, true, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
            return;
        }
        cpu_relax();
    }
}

bool semaphore_try_wait(Semaphore *sem) {
    int cur = __atomic_load_n(&sem->count, __ATOMIC_ACQUIRE);
    return cur > 0 && __atomic_compare_exchange_n(
        &sem->count, &cur, cur - 1, false, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED);
}

void semaphore_signal(Semaphore *sem) {
    __atomic_add_fetch(&sem->count, 1, __ATOMIC_RELEASE);
}
