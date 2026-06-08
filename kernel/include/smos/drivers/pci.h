#ifndef SMOS_DRIVERS_PCI_H
#define SMOS_DRIVERS_PCI_H

#include <stdint.h>

#define PCI_VENDOR_INVALID 0xFFFF

typedef struct {
    uint8_t bus;
    uint8_t slot;
    uint8_t func;
} PciAddress;

uint16_t pci_read_vendor(PciAddress addr);
uint16_t pci_read_device(PciAddress addr);
uint16_t pci_read_class(PciAddress addr);
uint32_t pci_read_bar(PciAddress addr, int bar);
void pci_write_command(PciAddress addr, uint16_t val);
uint16_t pci_read_command(PciAddress addr);
uint8_t pci_read_cap_ptr(PciAddress addr);
void pci_enable_bus_master(PciAddress addr);
int pci_scan(int (*cb)(PciAddress addr, void *ctx), void *ctx);
void pci_print_all(void);

#endif
