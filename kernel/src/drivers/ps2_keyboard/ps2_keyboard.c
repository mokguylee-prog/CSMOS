#include "smos/drivers/ps2_keyboard.h"
#include "smos/io.h"
#include "smos/kernel.h"

#define PS2_DATA    0x60
#define PS2_CMD     0x64
#define PS2_STATUS  0x64

#define STATUS_OUTPUT_FULL  1U
#define STATUS_INPUT_EMPTY  (1U << 1)

#define CMD_READ_CONFIG     0x20
#define CMD_WRITE_CONFIG    0x60
#define CMD_DISABLE_PORT1   0xAD
#define CMD_ENABLE_PORT1    0xAE
#define CMD_DISABLE_PORT2   0xA7
#define CMD_SELF_TEST       0xAA
#define CMD_TEST_PORT1      0xAB

#define KB_CMD_RESET        0xFF
#define KB_CMD_SET_SCAN     0xF0
#define KB_CMD_ENABLE_SCAN  0xF4
#define KB_ACK              0xFA
#define KB_SELF_TEST_OK     0xAA

#define SCAN_RELEASE        0xF0
#define SCAN_EXTENDED       0xE0

#define BUF_SIZE 256U

static volatile char buf[BUF_SIZE];
static volatile size_t buf_head;
static volatile size_t buf_tail;

static void ps2_wait_write(void) {
    for (uint32_t timeout = 0; timeout < 100000; ++timeout) {
        if ((inb(PS2_STATUS) & STATUS_INPUT_EMPTY) != 0) {
            return;
        }
        cpu_relax();
    }
}

static void ps2_wait_read(void) {
    for (uint32_t timeout = 0; timeout < 100000; ++timeout) {
        if ((inb(PS2_STATUS) & STATUS_OUTPUT_FULL) != 0) {
            return;
        }
        cpu_relax();
    }
}

static void ps2_write(uint8_t data) {
    ps2_wait_write();
    outb(PS2_CMD, data);
}

static void ps2_write_data(uint8_t data) {
    ps2_wait_write();
    outb(PS2_DATA, data);
}

static uint8_t ps2_read_data(void) {
    ps2_wait_read();
    return inb(PS2_DATA);
}

static uint8_t ps2_write_kb_cmd(uint8_t cmd) {
    ps2_write_data(cmd);
    return ps2_read_data();
}

static void ps2_send_kb_cmd(uint8_t cmd) {
    for (int retry = 0; retry < 3; ++retry) {
        uint8_t ack = ps2_write_kb_cmd(cmd);
        if (ack == KB_ACK) {
            return;
        }
    }
}

static void ps2_send_kb_cmd_arg(uint8_t cmd, uint8_t arg) {
    for (int retry = 0; retry < 3; ++retry) {
        uint8_t ack = ps2_write_kb_cmd(cmd);
        if (ack == KB_ACK) {
            ack = ps2_write_kb_cmd(arg);
            if (ack == KB_ACK) {
                return;
            }
        }
    }
}

void ps2_keyboard_init(void) {
    ps2_write(CMD_DISABLE_PORT1);
    ps2_write(CMD_DISABLE_PORT2);
    inb(PS2_DATA);

    ps2_write(CMD_READ_CONFIG);
    uint8_t config = ps2_read_data();
    config |= 1U;
    config &= ~(1U << 6);
    ps2_write(CMD_WRITE_CONFIG);
    ps2_write_data(config);

    ps2_write(CMD_SELF_TEST);
    uint8_t test = ps2_read_data();
    if (test != KB_SELF_TEST_OK) {
        kprint("PS/2: controller self-test failed (0x%02x)\n", test);
        return;
    }

    ps2_write(CMD_TEST_PORT1);
    test = ps2_read_data();
    if (test != 0x00) {
        kprint("PS/2: port 1 test failed (0x%02x)\n", test);
        return;
    }

    ps2_write(CMD_ENABLE_PORT1);

    ps2_send_kb_cmd(KB_CMD_RESET);
    ps2_read_data();

    ps2_send_kb_cmd_arg(KB_CMD_SET_SCAN, 2);
    ps2_send_kb_cmd(KB_CMD_ENABLE_SCAN);

    buf_head = 0;
    buf_tail = 0;

    kprint("PS/2: keyboard initialized (Set 2)\n");
}

static char scancode_to_ascii(uint8_t scancode) {
    static const char table[256] = {
        [0x0D] = '\t',
        [0x15] = 'q', [0x16] = '1',
        [0x1A] = 'z', [0x1B] = 's', [0x1C] = 'a', [0x1D] = 'w', [0x1E] = '2',
        [0x21] = 'c', [0x22] = 'x', [0x23] = 'd', [0x24] = 'e',
        [0x25] = '4', [0x26] = '3',
        [0x29] = ' ', [0x2A] = 'v', [0x2B] = 'f', [0x2C] = 't', [0x2D] = 'r',
        [0x2E] = '5',
        [0x31] = 'n', [0x32] = 'b', [0x33] = 'h', [0x34] = 'g', [0x35] = 'y',
        [0x36] = '6',
        [0x3A] = 'm', [0x3B] = 'j', [0x3C] = 'u', [0x3D] = '7', [0x3E] = '8',
        [0x42] = 'k', [0x43] = 'i', [0x44] = 'o', [0x45] = '0', [0x46] = '9',
        [0x4B] = 'l', [0x4C] = ';', [0x4D] = 'p', [0x4E] = '-',
        [0x52] = '\'', [0x54] = '[', [0x55] = '=',
        [0x59] = ']', [0x5A] = '\n', [0x5B] = '\\',
        [0x5D] = '/', [0x5E] = '`',
        [0x66] = '\b', [0x69] = '1',
        [0x6B] = '4', [0x6C] = '7',
        [0x70] = '0', [0x71] = ',', [0x72] = '2',
        [0x73] = '5', [0x74] = '6', [0x75] = '8',
        [0x76] = 0x1B,
        [0x77] = '9',
        [0x79] = '+', [0x7A] = '3',
        [0x7B] = '-', [0x7C] = '*',
        [0x7D] = '9',
    };
    return table[scancode];
}

void ps2_keyboard_handler(void *registers) {
    (void)registers;
    uint8_t status = inb(PS2_STATUS);
    if ((status & STATUS_OUTPUT_FULL) == 0) {
        return;
    }
    uint8_t scancode = inb(PS2_DATA);
    static bool release_next;
    static bool extended;

    if (release_next) {
        release_next = false;
        return;
    }
    if (scancode == SCAN_RELEASE) {
        release_next = true;
        return;
    }
    if (scancode == SCAN_EXTENDED) {
        extended = true;
        return;
    }

    if (extended) {
        extended = false;
        return;
    }

    char ch = scancode_to_ascii(scancode);
    if (ch == 0) {
        return;
    }

    size_t next = (buf_head + 1) % BUF_SIZE;
    if (next != buf_tail) {
        buf[buf_head] = ch;
        buf_head = next;
    }
}

bool ps2_try_getc(char *out) {
    cli();
    bool available = buf_tail != buf_head;
    if (available) {
        *out = buf[buf_tail];
        buf_tail = (buf_tail + 1) % BUF_SIZE;
    }
    sti();
    return available;
}
