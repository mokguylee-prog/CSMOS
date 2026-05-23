#ifndef SMOS_SCHEDULER_QUEUE_H
#define SMOS_SCHEDULER_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include "smos/scheduler/task.h"

#define READY_QUEUE_CAPACITY 64

typedef struct {
    Task tasks[READY_QUEUE_CAPACITY];
    bool occupied[READY_QUEUE_CAPACITY];
    size_t len;
} ReadyQueue;

void ready_queue_init(ReadyQueue *queue);
void ready_queue_push(ReadyQueue *queue, const Task *task);
uint64_t *ready_queue_push_rsp_ptr(ReadyQueue *queue, const Task *task);
bool ready_queue_pop_highest(ReadyQueue *queue, Task *out_task);
Task *ready_queue_peek_last_mut(ReadyQueue *queue);
bool ready_queue_find_and_remove(ReadyQueue *queue, TaskId id, Task *out_task);

#endif
