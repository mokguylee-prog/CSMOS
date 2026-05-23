#ifndef SMOS_SYNC_SEMAPHORE_H
#define SMOS_SYNC_SEMAPHORE_H

#include <stdbool.h>

typedef struct {
    volatile int count;
} Semaphore;

void semaphore_init(Semaphore *sem, int initial);
void semaphore_wait(Semaphore *sem);
bool semaphore_try_wait(Semaphore *sem);
void semaphore_signal(Semaphore *sem);

#endif
