#include "smos/scheduler/scheduler.h"
#include "smos/arch/x86_64/context.h"
#include "smos/io.h"
#include "smos/kernel.h"
#include "smos/scheduler/queue.h"
#include "smos/sync/mutex.h"

#include <stdbool.h>

typedef struct {
    ReadyQueue ready;
    ReadyQueue blocked;
    Task current;
    bool has_current;
    uint64_t tick;
} Scheduler;

typedef enum {
    SWITCH_NONE,
    SWITCH_COLD,
    SWITCH_NORMAL,
} SwitchKind;

typedef struct {
    SwitchKind kind;
    uint64_t *old_rsp_ptr;
    uint64_t new_rsp;
} SwitchRequest;

static Scheduler scheduler;
static KMutex scheduler_lock = KMUTEX_INITIALIZER;

static void idle_task(void) __attribute__((noreturn));

static void idle_task(void) {
    for (;;) {
        hlt();
    }
}

static void scheduler_do_switch(SwitchRequest request) {
    switch (request.kind) {
    case SWITCH_NONE:
        return;
    case SWITCH_COLD:
        jump_to_task(request.new_rsp);
    case SWITCH_NORMAL:
        context_switch(request.old_rsp_ptr, request.new_rsp);
        return;
    }
}

void scheduler_init(void) {
    KMutexGuard guard = kmutex_lock(&scheduler_lock);
    ready_queue_init(&scheduler.ready);
    ready_queue_init(&scheduler.blocked);
    scheduler.has_current = false;
    scheduler.tick = 0;

    Task idle;
    task_init(&idle, idle_task, PRIORITY_IDLE);
    ready_queue_push(&scheduler.ready, &idle);
    kmutex_unlock(&guard);
}

void scheduler_tick(void) {
    SwitchRequest request = {
        .kind = SWITCH_NONE,
        .old_rsp_ptr = NULL,
        .new_rsp = 0,
    };

    {
        KMutexGuard guard = kmutex_lock(&scheduler_lock);
        scheduler.tick++;

        Task next;
        if (!ready_queue_pop_highest(&scheduler.ready, &next)) {
            kmutex_unlock(&guard);
            return;
        }

        next.state = TASK_RUNNING;
        request.new_rsp = next.rsp;

        if (!scheduler.has_current) {
            task_copy_rebased(&scheduler.current, &next);
            scheduler.has_current = true;
            request.kind = SWITCH_COLD;
        } else {
            Task old;
            task_copy_rebased(&old, &scheduler.current);
            old.state = TASK_READY;
            request.old_rsp_ptr = ready_queue_push_rsp_ptr(&scheduler.ready, &old);
            task_copy_rebased(&scheduler.current, &next);
            request.kind = SWITCH_NORMAL;
        }

        kmutex_unlock(&guard);
    }

    scheduler_do_switch(request);
}

TaskId scheduler_spawn(TaskEntry entry, Priority priority) {
    Task task;
    task_init(&task, entry, priority);
    TaskId id = task_id(&task);

    KMutexGuard guard = kmutex_lock(&scheduler_lock);
    ready_queue_push(&scheduler.ready, &task);
    kmutex_unlock(&guard);
    return id;
}

void scheduler_block_current(void) {
    cli();

    SwitchRequest request = {
        .kind = SWITCH_NONE,
        .old_rsp_ptr = NULL,
        .new_rsp = 0,
    };

    {
        KMutexGuard guard = kmutex_lock(&scheduler_lock);
        if (!scheduler.has_current) {
            kmutex_unlock(&guard);
            sti();
            return;
        }

        Task old;
        task_copy_rebased(&old, &scheduler.current);
        old.state = TASK_BLOCKED;
        request.old_rsp_ptr = ready_queue_push_rsp_ptr(&scheduler.blocked, &old);

        Task next;
        if (!ready_queue_pop_highest(&scheduler.ready, &next)) {
            kpanic("block_current: no tasks ready");
        }

        next.state = TASK_RUNNING;
        request.new_rsp = next.rsp;
        task_copy_rebased(&scheduler.current, &next);
        request.kind = SWITCH_NORMAL;

        kmutex_unlock(&guard);
    }

    scheduler_do_switch(request);
    sti();
}

void scheduler_wake(TaskId id) {
    KMutexGuard guard = kmutex_lock(&scheduler_lock);
    Task task;
    if (ready_queue_find_and_remove(&scheduler.blocked, id, &task)) {
        task.state = TASK_READY;
        ready_queue_push(&scheduler.ready, &task);
    }
    kmutex_unlock(&guard);
}
