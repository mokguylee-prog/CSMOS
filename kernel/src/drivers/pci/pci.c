#include "smos/drivers/pci.h"
#include "smos/io.h"
#include "smos/kernel.h"

#include <stdint.h>

#define CONFIG_ADDR 0xCF8
#define CONFIG_DATA 0xCFC

#define CAP_PTR_OFFSET 0x34
#define COMMAND_OFFSET 0x04
#define BAR0_OFFSET    0x10
#define CLASS_OFFSET   0x08

static uint32_t pci_make_addr(PciAddress addr, uint8_t offset) {
    return 0x80000000U
        | ((uint32_t)addr.bus << 16)
        | ((uint32_t)addr.slot << 11)
        | ((uint32_t)addr.func << 8)
        | (offset & 0xFC);
}

static uint32_t pci_read_config(PciAddress addr, uint8_t offset) {
    outl(CONFIG_ADDR, pci_make_addr(addr, offset));
    return inl(CONFIG_DATA);
}

static void pci_write_config(PciAddress addr, uint8_t offset, uint32_t val) {
    outl(CONFIG_ADDR, pci_make_addr(addr, offset));
    outl(CONFIG_DATA, val);
}

uint16_t pci_read_vendor(PciAddress addr) {
    return (uint16_t)pci_read_config(addr, 0);
}

uint16_t pci_read_device(PciAddress addr) {
    return (uint16_t)(pci_read_config(addr, 0) >> 16);
}

uint16_t pci_read_class(PciAddress addr) {
    return (uint16_t)(pci_read_config(addr, CLASS_OFFSET) >> 16);
}

uint32_t pci_read_bar(PciAddress addr, int bar) {
    return pci_read_config(addr, BAR0_OFFSET + bar * 4);
}

void pci_write_command(PciAddress addr, uint16_t val) {
    pci_write_config(addr, COMMAND_OFFSET, val);
}

uint16_t pci_read_command(PciAddress addr) {
    return (uint16_t)pci_read_config(addr, COMMAND_OFFSET);
}

uint8_t pci_read_cap_ptr(PciAddress addr) {
    return (uint8_t)(pci_read_config(addr, CAP_PTR_OFFSET) & 0xFF);
}

void pci_enable_bus_master(PciAddress addr) {
    uint16_t cmd = pci_read_command(addr);
    cmd |= (1U << 2);
    pci_write_command(addr, cmd);
}

struct PciScanCtx {
    int (*cb)(PciAddress, void *);
    void *ctx;
};

static int pci_scan_bus(struct PciScanCtx *sc) {
    int count = 0;
    for (int bus = 0; bus < 256; ++bus) {
        for (int slot = 0; slot < 32; ++slot) {
            for (int func = 0; func < 8; ++func) {
                PciAddress addr = { .bus = bus, .slot = slot, .func = func };
                uint16_t vendor = pci_read_vendor(addr);
                if (vendor == PCI_VENDOR_INVALID) {
                    if (func == 0) break;
                    continue;
                }
                ++count;
                if (sc->cb != NULL) {
                    int ret = sc->cb(addr, sc->ctx);
                    if (ret != 0) return ret;
                }
            }
        }
    }
    return count;
}

int pci_scan(int (*cb)(PciAddress addr, void *ctx), void *ctx) {
    struct PciScanCtx sc = { .cb = cb, .ctx = ctx };
    return pci_scan_bus(&sc);
}

static int pci_print_cb(PciAddress addr, void *ctx) {
    (void)ctx;
    uint16_t vendor = pci_read_vendor(addr);
    uint16_t device = pci_read_device(addr);
    uint16_t class_rev = pci_read_class(addr);
    uint8_t class_code = (uint8_t)(class_rev >> 8);
    uint8_t subclass = (uint8_t)(class_rev >> 16);
    uint8_t prog_if = (uint8_t)(class_rev >> 0);
    kprint("  %04x:%02x:%02x.%x  vendor=%04x device=%04x class=%02x/%02x/%02x\n",
           (unsigned int)0,
           (unsigned int)addr.bus,
           (unsigned int)addr.slot,
           (unsigned int)addr.func,
           (unsigned int)vendor,
           (unsigned int)device,
           (unsigned int)class_code,
           (unsigned int)subclass,
           (unsigned int)prog_if);
    return 0;
}

void pci_print_all(void) {
    pci_scan(pci_print_cb, NULL);
}
