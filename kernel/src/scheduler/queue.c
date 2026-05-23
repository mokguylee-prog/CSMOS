#include "smos/scheduler/queue.h"
#include "smos/kernel.h"

void ready_queue_init(ReadyQueue *queue) {
    queue->len = 0;
    for (size_t i = 0; i < READY_QUEUE_CAPACITY; ++i) {
        queue->occupied[i] = false;
    }
}

void ready_queue_push(ReadyQueue *queue, const Task *task) {
    if (queue->len >= READY_QUEUE_CAPACITY) {
        kpanic("ready queue full");
    }

    task_copy_rebased(&queue->tasks[queue->len], task);
    queue->occupied[queue->len] = true;
    queue->len++;
}

uint64_t *ready_queue_push_rsp_ptr(ReadyQueue *queue, const Task *task) {
    ready_queue_push(queue, task);
    return &queue->tasks[queue->len - 1].rsp;
}

bool ready_queue_pop_highest(ReadyQueue *queue, Task *out_task) {
    if (queue->len == 0) {
        return false;
    }

    size_t best = 0;
    for (size_t i = 1; i < queue->len; ++i) {
        if (queue->tasks[i].priority > queue->tasks[best].priority) {
            best = i;
        }
    }

    task_copy_rebased(out_task, &queue->tasks[best]);

    for (size_t i = best; i + 1 < queue->len; ++i) {
        task_copy_rebased(&queue->tasks[i], &queue->tasks[i + 1]);
        queue->occupied[i] = queue->occupied[i + 1];
    }
    queue->len--;
    queue->occupied[queue->len] = false;
    return true;
}

Task *ready_queue_peek_last_mut(ReadyQueue *queue) {
    if (queue->len == 0) {
        return NULL;
    }
    return &queue->tasks[queue->len - 1];
}

bool ready_queue_find_and_remove(ReadyQueue *queue, TaskId id, Task *out_task) {
    size_t pos = READY_QUEUE_CAPACITY;
    for (size_t i = 0; i < queue->len; ++i) {
        if (queue->tasks[i].id == id) {
            pos = i;
            break;
        }
    }

    if (pos == READY_QUEUE_CAPACITY) {
        return false;
    }

    task_copy_rebased(out_task, &queue->tasks[pos]);
    for (size_t i = pos; i + 1 < queue->len; ++i) {
        task_copy_rebased(&queue->tasks[i], &queue->tasks[i + 1]);
        queue->occupied[i] = queue->occupied[i + 1];
    }
    queue->len--;
    queue->occupied[queue->len] = false;
    return true;
}
