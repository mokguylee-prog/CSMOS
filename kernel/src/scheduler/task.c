#include "smos/scheduler/task.h"
#include "smos/kernel.h"

#include <stddef.h>

static volatile uint64_t next_task_id = 1;

static uint64_t allocate_task_id(void) {
    return __atomic_fetch_add(&next_task_id, 1, __ATOMIC_RELAXED);
}

void task_init(Task *task, TaskEntry entry, Priority priority) {
    kmemset(task, 0, sizeof(*task));
    task->id = allocate_task_id();
    task->priority = priority;
    task->state = TASK_READY;

    uintptr_t stack_top = (uintptr_t)task->stack + TASK_STACK_SIZE;
    uintptr_t frame_base = (stack_top - 8U * sizeof(uint64_t)) & ~(uintptr_t)0xF;
    uint64_t *frame = (uint64_t *)frame_base;

    frame[0] = 0x0202;
    frame[1] = 0;
    frame[2] = 0;
    frame[3] = 0;
    frame[4] = 0;
    frame[5] = 0;
    frame[6] = 0;
    frame[7] = (uint64_t)(uintptr_t)entry;

    task->rsp = frame_base;
}

TaskId task_id(const Task *task) {
    return task->id;
}

void task_copy_rebased(Task *dst, const Task *src) {
    uintptr_t src_stack = (uintptr_t)src->stack;
    uintptr_t src_end = src_stack + TASK_STACK_SIZE;
    uint64_t old_rsp = src->rsp;

    kmemcpy(dst, src, sizeof(*dst));

    if (old_rsp >= src_stack && old_rsp <= src_end) {
        uintptr_t offset = (uintptr_t)old_rsp - src_stack;
        dst->rsp = (uint64_t)((uintptr_t)dst->stack + offset);
    }
}
