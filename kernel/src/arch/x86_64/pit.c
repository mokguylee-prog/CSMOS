#include "smos/arch/x86_64/pit.h"
#include "smos/io.h"

#define PIT_CMD 0x43
#define PIT_CH0 0x40
#define PIT_HZ 1193182U

void pit_sleep_ms(uint32_t ms) {
    uint32_t raw = (PIT_HZ * ms) / 1000U;
    uint16_t divisor = raw > 0xFFFFU ? 0xFFFFU : (uint16_t)raw;

    outb(PIT_CMD, 0x30);
    outb(PIT_CH0, (uint8_t)(divisor & 0xFF));
    outb(PIT_CH0, (uint8_t)(divisor >> 8));

    for (;;) {
        outb(PIT_CMD, 0xE2);
        uint8_t status = inb(PIT_CH0);
        if ((status & 0x80) != 0) {
            break;
        }
    }
}
