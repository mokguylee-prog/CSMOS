#ifndef SMOS_SCHEDULER_SCHEDULER_H
#define SMOS_SCHEDULER_SCHEDULER_H

#include "smos/scheduler/task.h"

void scheduler_init(void);
void scheduler_tick(void);
TaskId scheduler_spawn(TaskEntry entry, Priority priority);
void scheduler_block_current(void);
void scheduler_wake(TaskId id);

#endif
