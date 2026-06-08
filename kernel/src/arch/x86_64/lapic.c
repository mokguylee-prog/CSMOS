#include "smos/arch/x86_64/lapic.h"
#include "smos/arch/x86_64/pit.h"
#include "smos/kernel.h"
#include "smos/scheduler/scheduler.h"

#include <stdint.h>

#define REG_EOI           0x0B0
#define REG_SPURIOUS      0x0F0
#define REG_LVT_TIMER     0x320
#define REG_TIMER_INITIAL 0x380
#define REG_TIMER_CURRENT 0x390
#define REG_TIMER_DIVIDE  0x3E0

#define SPURIOUS_ENABLE (1U << 8)
#define TIMER_PERIODIC  (1U << 17)
#define TIMER_VECTOR    32U
#define TARGET_MS       10U

static volatile uint32_t *lapic_base;
static volatile uint64_t tick_count;

static uint32_t lapic_read(uint32_t offset) {
    return *(volatile uint32_t *)((uintptr_t)lapic_base + offset);
}

static void lapic_write(uint32_t offset, uint32_t value) {
    *(volatile uint32_t *)((uintptr_t)lapic_base + offset) = value;
}

static uint32_t lapic_calibrate(void) {
    lapic_write(REG_LVT_TIMER, 1U << 16);
    lapic_write(REG_TIMER_INITIAL, UINT32_MAX);

    pit_sleep_ms(TARGET_MS);

    uint32_t elapsed = UINT32_MAX - lapic_read(REG_TIMER_CURRENT);
    uint32_t ticks_per_ms = elapsed / TARGET_MS;
    return ticks_per_ms < 1000U ? 1000U : ticks_per_ms;
}

void lapic_init(uint64_t lapic_phys) {
    lapic_base = (volatile uint32_t *)(uintptr_t)lapic_phys;

    lapic_write(REG_SPURIOUS, lapic_read(REG_SPURIOUS) | SPURIOUS_ENABLE | 0xFFU);
    lapic_write(REG_TIMER_DIVIDE, 0x3);

    uint32_t ticks_per_ms = lapic_calibrate();
    kprint("LAPIC: %u ticks/ms (%u Hz bus/16)\n", ticks_per_ms, ticks_per_ms * 1000U);

    lapic_write(REG_LVT_TIMER, TIMER_PERIODIC | TIMER_VECTOR);
    lapic_write(REG_TIMER_INITIAL, ticks_per_ms);
    tick_count = 0;
}

void lapic_end_of_interrupt(void) {
    lapic_write(REG_EOI, 0);
}

uint64_t lapic_tick_count(void) {
    return tick_count;
}

void lapic_timer_handler(void *registers) {
    (void)registers;
    ++tick_count;
    scheduler_tick();
}
