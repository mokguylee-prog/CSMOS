#ifndef SMOS_SCHEDULER_TASK_H
#define SMOS_SCHEDULER_TASK_H

#include <stdint.h>

#define TASK_STACK_SIZE (4096U * 4U)

typedef uint64_t TaskId;

typedef enum {
    PRIORITY_IDLE = 0,
    PRIORITY_LOW = 1,
    PRIORITY_NORMAL = 2,
    PRIORITY_HIGH = 3,
    PRIORITY_REALTIME = 4,
} Priority;

typedef enum {
    TASK_READY,
    TASK_RUNNING,
    TASK_BLOCKED,
    TASK_TERMINATED,
} TaskState;

typedef void (*TaskEntry)(void) __attribute__((noreturn));

typedef struct {
    TaskId id;
    Priority priority;
    TaskState state;
    uint64_t rsp;
    uint8_t stack[TASK_STACK_SIZE];
} Task;

void task_init(Task *task, TaskEntry entry, Priority priority);
TaskId task_id(const Task *task);
void task_copy_rebased(Task *dst, const Task *src);

#endif
