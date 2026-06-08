#include "smos/shell/shell.h"

#include "smos/arch/x86_64/lapic.h"
#include "smos/console/console.h"
#include "smos/drivers/pci.h"
#include "smos/drivers/ps2_keyboard.h"
#include "smos/drivers/xhci.h"
#include "smos/drivers/uart.h"
#include "smos/io.h"
#include "smos/kernel.h"

#include <stdbool.h>
#include <stddef.h>

#define SHELL_LINE_MAX 128U

static size_t kstrlen(const char *text) {
    size_t len = 0;
    while (text[len] != '\0') {
        ++len;
    }
    return len;
}

static bool streq(const char *lhs, const char *rhs) {
    while (*lhs != '\0' && *rhs != '\0') {
        if (*lhs++ != *rhs++) {
            return false;
        }
    }
    return *lhs == '\0' && *rhs == '\0';
}

static void trim_line(char *line) {
    size_t start = 0;
    while (line[start] == ' ' || line[start] == '\t') {
        ++start;
    }

    size_t len = kstrlen(line + start);
    while (len != 0 && (line[start + len - 1U] == ' ' || line[start + len - 1U] == '\t')) {
        line[start + --len] = '\0';
    }

    if (start != 0) {
        for (size_t i = 0; i <= len; ++i) {
            line[i] = line[start + i];
        }
    }
}

static void print_prompt(void) {
    kprint("csmos> ");
}

static void print_help(void) {
    kprint("commands: help clear mem uptime reboot halt pci\n");
}

static void reboot(void) {
    kprint("rebooting...\n");
    for (uint32_t i = 0; i < 100000U; ++i) {
        cpu_relax();
    }
    outb(0x64, 0xFE);
    for (;;) {
        hlt();
    }
}

static void run_command(char *line) {
    trim_line(line);
    if (line[0] == '\0') {
        return;
    }

    if (streq(line, "help")) {
        print_help();
    } else if (streq(line, "clear")) {
        console_clear();
    } else if (streq(line, "mem")) {
        kprint("mem: initialized; detailed stats pending\n");
    } else if (streq(line, "uptime")) {
        kprint("uptime: %llu ticks\n", (unsigned long long)lapic_tick_count());
    } else if (streq(line, "pci")) {
        pci_print_all();
    } else if (streq(line, "reboot")) {
        reboot();
    } else if (streq(line, "halt")) {
        kprint("halting\n");
        for (;;) {
            hlt();
        }
    } else {
        kprint("unknown command: %s\n", line);
        print_help();
    }
}

static bool xhci_try_getc(char *ch) {
    int c = xhci_read_keyboard();
    if (c > 0 && c < 256) { *ch = (char)c; return true; }
    return false;
}

void shell_run(void) {
    char line[SHELL_LINE_MAX];
    size_t len = 0;

    kprint("CSMOS shell ready\n");
    print_prompt();

    for (;;) {
        char ch;
        if (uart_try_getc(&ch)) {
        } else if (ps2_try_getc(&ch)) {
        } else if (xhci_try_getc(&ch)) {
        } else {
            cpu_relax();
            continue;
        }

        if (ch == '\r' || ch == '\n') {
            kprint("\n");
            line[len] = '\0';
            run_command(line);
            len = 0;
            print_prompt();
            continue;
        }

        if (ch == '\b' || ch == 0x7F) {
            if (len != 0) {
                --len;
                console_backspace();
            }
            continue;
        }

        if (ch < ' ' || ch > '~') {
            continue;
        }

        if (len + 1U < sizeof(line)) {
            line[len++] = ch;
            kprint("%c", ch);
        }
    }
}
