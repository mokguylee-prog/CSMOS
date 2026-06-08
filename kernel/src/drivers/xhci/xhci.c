#include "smos/drivers/xhci.h"
#include "smos/drivers/pci.h"
#include "smos/memory/dma.h"
#include "smos/io.h"
#include "smos/kernel.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PCI_CLASS_XHCI   0x0C0330U
#define RING_SZ          64
#define TRB_SZ           16

#define CMD_ENABLE_SLOT    0x09
#define CMD_ADDRESS_DEVICE 0x0A
#define CMD_CONFIGURE_EP   0x0B

#define TC_CMD     (6U << 10)
#define TC_XFER    (1U << 10)
#define IOC        (1U << 5)
#define IDT        (1U << 2)
#define DIR_IN     (1U << 6)
#define TRT_SETUP  (3U << 0)
#define CHAIN      (1U << 4)
#define SS_IN      (3U << 1)
#define SS_OUT     (1U << 1)
#define LINK       (TC_XFER | (2U << 12))
#define LINK_CMD   (TC_CMD | (2U << 12))

#define R2H  0x80
#define H2D  0x00
#define STD  0x00
#define CLS  0x20
#define DEV  0x00
#define IF   0x01
#define GD   0x06
#define SC   0x09
#define SI   0x0A
#define SP   0x0B
#define DD   0x01
#define DC   0x02
#define DH   0x21

#pragma pack(push, 1)
typedef struct { uint64_t p; uint32_t s; uint32_t c; } Trb;
#pragma pack(pop)

static volatile uint32_t *mmio;
static uint32_t caplen, max_slots, max_ports, nscratch, ctx_sz, db_off, rt_off;

#define OP(n)     (mmio + (caplen + (n)) / 4)
#define PORT(n)   (mmio + (caplen + 0x400 + (n) * 0x10) / 4)
#define DB(n)     ((volatile uint32_t *)((uint8_t *)mmio + db_off + (n) * 4))
#define ERST(n)   (mmio + (rt_off + 0x20 + (n) * 4) / 4)
#define ERDP(n)   (mmio + (rt_off + 0x30 + (n) * 4) / 4)

static void wr(volatile uint32_t *r, uint32_t v) { *r = v; __sync_synchronize(); }
static uint32_t rd(volatile uint32_t *r) { __sync_synchronize(); return *r; }

static void *x_alloc(unsigned sz) { uint64_t ph; return dma_alloc_contiguous(sz, &ph); }
static void x_cpy(void *d, const void *s, unsigned n) { for (unsigned i = 0; i < n; i++) ((uint8_t *)d)[i] = ((const uint8_t *)s)[i]; }
static void x_set(void *d, int c, unsigned n) { for (unsigned i = 0; i < n; i++) ((uint8_t *)d)[i] = (uint8_t)c; }

static Trb cmd_ring[RING_SZ] __attribute__((aligned(64)));
static Trb evt_ring[RING_SZ] __attribute__((aligned(64)));
static uint64_t dcbaa[256] __attribute__((aligned(64)));
static char sp_pool[256 * 4096];

static Trb *cmd_enq = cmd_ring;
static Trb *evt_deq = evt_ring;
static int cmd_cyc = 1;

static Trb *xfer_rings[32 * 31];
static int xfer_cyc[32 * 31];

static int kbd_slot, kbd_ep;
static uint8_t kbd_buf[8];

static int find_ctl(void) {
    for (int b = 0; b < 256; b++) for (int s = 0; s < 32; s++) for (int f = 0; f < 8; f++) {
        PciAddress a = {b, s, f};
        uint16_t v = pci_read_vendor(a);
        if (v == PCI_VENDOR_INVALID) { if (f == 0) break; continue; }
        if ((pci_read_class(a) & 0xFFFF) != PCI_CLASS_XHCI) continue;

        pci_enable_bus_master(a);
        uint32_t bar = pci_read_bar(a, 0);
        if (!(bar & 1)) continue;
        uintptr_t base = (uintptr_t)(bar & ~0xFULL);
        kprint("xHCI: %02x:%02x.%x MMIO=0x%lx\n", b, s, f, (unsigned long)base);

        mmio = (volatile uint32_t *)mmio_map_uncached(base, 0x10000);
        if (!mmio) continue;
        caplen = rd(mmio) & 0xFF;
        uint32_t h1 = rd(mmio + 0x04 / 4), h2 = rd(mmio + 0x10 / 4);
        max_slots = h1 & 0xFF; max_ports = (h1 >> 24) & 0xFF;
        nscratch = ((h1 >> 27) & 0x1F) | ((h1 >> 21) & 0x1E0);
        ctx_sz = (h2 & 4) ? 64 : 32;
        db_off = rd(mmio + 0x14 / 4); rt_off = rd(mmio + 0x18 / 4);
        return 0;
    }
    return -1;
}

static void reset(void) {
    wr(OP(0x00), 1U << 1);
    while (!(rd(OP(0x04)) & 1)) cpu_relax();
    wr(OP(0x00), 0);
    while (rd(OP(0x04)) & (1U << 11)) cpu_relax();
}

static void setup_rings(void) {
    x_set(cmd_ring, 0, sizeof(cmd_ring));
    x_set(evt_ring, 0, sizeof(evt_ring));
    wr(OP(0x30) + 0, (uint32_t)(uintptr_t)dcbaa);
    wr(OP(0x30) + 1, (uint32_t)((uintptr_t)dcbaa >> 32));
    wr(OP(0x38), max_slots);

    cmd_ring[RING_SZ - 1].p = (uint64_t)(uintptr_t)cmd_ring;
    cmd_ring[RING_SZ - 1].c = LINK_CMD | cmd_cyc;
    uint64_t cr = (uint64_t)(uintptr_t)cmd_ring;
    wr(OP(0x18) + 0, (uint32_t)cr); wr(OP(0x18) + 1, (uint32_t)(cr >> 32) | 1);

    static struct { uint64_t a; uint32_t sz; uint32_t r; } erst __attribute__((aligned(64)));
    erst.a = (uint64_t)(uintptr_t)evt_ring; erst.sz = RING_SZ; erst.r = 0;
    wr(ERST(0), 0); wr(ERST(1), 1);
    uint64_t ea = (uint64_t)(uintptr_t)&erst;
    wr(ERST(0) + 2, (uint32_t)ea); wr(ERST(0) + 3, (uint32_t)(ea >> 32));
    uint64_t erdp = (uint64_t)(uintptr_t)evt_ring;
    wr(ERDP(0) + 0, (uint32_t)erdp); wr(ERDP(0) + 1, (uint32_t)(erdp >> 32));
}

static void start(void) {
    x_set(sp_pool, 0, sizeof(sp_pool));
    if (nscratch && nscratch < 256) {
        uint64_t *spa = (uint64_t *)sp_pool;
        for (uint32_t i = 0; i < nscratch; i++)
            spa[i] = (uint64_t)(uintptr_t)&sp_pool[(i + 1) * 4096];
        dcbaa[0] = (uint64_t)(uintptr_t)spa;
    }
    wr(OP(0x30) + 0, (uint32_t)(uintptr_t)dcbaa);
    wr(OP(0x30) + 1, (uint32_t)((uintptr_t)dcbaa >> 32));
    wr(OP(0x00), 1);
    while (rd(OP(0x04)) & (1U << 11)) cpu_relax();
}

static int poll_evt(void) {
    for (int i = 0; i < 1000000; i++) {
        if (evt_deq->c & 1) { __sync_synchronize(); return 0; }
        cpu_relax();
    }
    return -1;
}

static void adv_evt(void) {
    evt_deq++;
    if ((uint8_t *)evt_deq >= (uint8_t *)evt_ring + sizeof(evt_ring))
        evt_deq = evt_ring;
    uint64_t erdp = (uint64_t)(uintptr_t)evt_deq;
    wr(ERDP(0) + 0, (uint32_t)erdp | (1U << 3));
    wr(ERDP(0) + 1, (uint32_t)(erdp >> 32));
}

static int do_cmd(Trb *t) {
    t->c |= cmd_cyc ? 1 : 0;
    Trb *nxt = cmd_enq + 1;
    if (nxt >= cmd_ring + RING_SZ - 1) {
        cmd_ring[RING_SZ - 1].c = LINK_CMD | (cmd_cyc ? 1 : 0);
        nxt = cmd_ring; cmd_cyc ^= 1;
    }
    x_cpy(cmd_enq, t, TRB_SZ);
    __sync_synchronize();
    cmd_enq = nxt;
    wr(DB(0), 0);
    if (poll_evt() < 0) return -1;
    int r = evt_deq->c & 0xFF;
    adv_evt();
    return r;
}

static int enable_slot(void) {
    Trb t; x_set(&t, 0, sizeof(t));
    t.c = TC_CMD | (CMD_ENABLE_SLOT << 10) | 1;
    return do_cmd(&t);
}

static int addr_dev(int slot, void *ictx) {
    Trb t; x_set(&t, 0, sizeof(t));
    t.p = (uint64_t)(uintptr_t)ictx;
    t.c = TC_CMD | (CMD_ADDRESS_DEVICE << 10) | 1 | (1U << 9) | (slot << 24);
    return do_cmd(&t);
}

static int cfg_ep(int slot, void *ictx) {
    Trb t; x_set(&t, 0, sizeof(t));
    t.p = (uint64_t)(uintptr_t)ictx;
    t.c = TC_CMD | (CMD_CONFIGURE_EP << 10) | 1 | (slot << 24);
    return do_cmd(&t);
}

static void ep0_xfer(int slot, uint8_t brt, uint8_t breq, uint16_t wv,
                     uint16_t wi, uint16_t wl, void *data, int in)
{
    uint8_t setup[8] = {brt, breq, (uint8_t)wv, (uint8_t)(wv >> 8),
                        (uint8_t)wi, (uint8_t)(wi >> 8), (uint8_t)wl, (uint8_t)(wl >> 8)};
    int ei = slot * 31 + 1;
    Trb *ring = xfer_rings[ei];
    if (!ring) {
        ring = (Trb *)x_alloc(RING_SZ * TRB_SZ);
        x_set(ring, 0, RING_SZ * TRB_SZ);
        xfer_rings[ei] = ring;
        xfer_cyc[ei] = 1;
    }
    int cyc = xfer_cyc[ei];
    ring[0].p = *(uint64_t *)setup;
    ring[0].s = ((uint32_t)setup[6] << 16) | ((uint32_t)setup[7] << 24);
    ring[0].c = TC_XFER | TRT_SETUP | IOC | IDT | (cyc);

    ring[1].p = (uint64_t)(uintptr_t)data;
    ring[1].s = wl;
    ring[1].c = TC_XFER | IOC | (in ? DIR_IN : 0) | CHAIN | (cyc);

    ring[2].p = 0;
    ring[2].s = 0;
    ring[2].c = TC_XFER | IOC | (in ? SS_OUT : SS_IN) | (cyc);

    ring[RING_SZ - 1].p = (uint64_t)(uintptr_t)ring;
    ring[RING_SZ - 1].c = LINK | cyc;

    __sync_synchronize();
    wr(DB(slot), 1);
    poll_evt();
    adv_evt();
}

static int enumerate(void) {
    int slot = enable_slot();
    if (slot <= 0) return -1;
    kprint("xHCI: slot=%d\n", slot);

    int cs = ctx_sz;
    uint8_t *ictx = (uint8_t *)x_alloc(cs * 3 + 16);
    x_set(ictx, 0, cs * 3 + 16);
    ((uint32_t *)ictx)[1] = 3;

    uint8_t *sctx = ictx + 16;
    uint8_t *ep0c = sctx + cs;
    ep0c[1] = 4; ep0c[2] = 8; ep0c[4] = 8;

    uint8_t *octx = (uint8_t *)x_alloc(cs * 32);
    x_set(octx, 0, cs * 32);
    dcbaa[slot] = (uint64_t)(uintptr_t)octx;

    if (addr_dev(slot, ictx) < 0) return -1;

    uint8_t dd[18];
    ep0_xfer(slot, R2H | STD | DEV, GD, DD << 8, 0, 18, dd, 1);
    int mps = dd[7];

    uint8_t ch[9];
    ep0_xfer(slot, R2H | STD | DEV, GD, DC << 8, 0, 9, ch, 1);
    int ct = ch[3] | ((int)ch[4] << 8);
    if (ct > 512) ct = 512;

    uint8_t cd[512];
    ep0_xfer(slot, R2H | STD | DEV, GD, DC << 8, 0, ct, cd, 1);

    uint8_t *p = cd, *e = p + ct;
    int ep = -1, mp = 0, ik = 0, hi = -1;
    while (p < e && p[0]) {
        if (p[1] == 4) {
            if (p[5] == 3 && p[6] == 1) { ik = 1; hi = p[2]; } else ik = 0;
        }
        if (p[1] == 5 && ik && (p[3] & 0x80)) { ep = p[2]; mp = p[4] | ((int)p[5] << 8); }
        p += p[0];
    }
    if (ep < 0) return -1;
    kprint("xHCI: kbd ep=0x%02x maxp=%d\n", ep, mp);

    if (dd[14] == 0) {
        ep0_xfer(slot, H2D | CLS | IF, SP, 0, hi, 0, NULL, 0);
        ep0_xfer(slot, H2D | CLS | IF, SI, 0, hi, 0, NULL, 0);
    }
    ep0_xfer(slot, H2D | STD | DEV, SC, cd[5], 0, 0, NULL, 0);

    x_set(ictx, 0, cs * 3 + 16);
    ((uint32_t *)ictx)[1] = (1 << 2) | 1;
    sctx = ictx + 16; ep0c = sctx + cs;
    uint8_t *ep1c = ep0c + cs;
    sctx[3] = 1;
    ep0c[1] = 4; ep0c[2] = mps; ep0c[4] = 8;
    ep1c[1] = 5; ep1c[2] = mp; ep1c[4] = 4;

    int eii = slot * 31 + (ep | 1);
    Trb *ir = (Trb *)x_alloc(RING_SZ * TRB_SZ);
    x_set(ir, 0, RING_SZ * TRB_SZ);
    xfer_rings[eii] = ir; xfer_cyc[eii] = 1;
    ir[RING_SZ - 1].p = (uint64_t)(uintptr_t)ir;
    ir[RING_SZ - 1].c = LINK | 1;

    uint64_t pa = (uint64_t)(uintptr_t)ir;
    ep1c[0] = (uint32_t)pa; ep1c[1] = (uint32_t)(pa >> 32);

    if (cfg_ep(slot, ictx) < 0) return -1;

    kbd_slot = slot; kbd_ep = ep | 1;
    ir[0].p = (uint64_t)(uintptr_t)kbd_buf;
    ir[0].s = mp;
    ir[0].c = TC_XFER | DIR_IN | IOC | 1;
    __sync_synchronize();
    wr(DB(kbd_slot), kbd_ep);
    return 0;
}

static uint8_t kbd_map[256];
static uint8_t kbd_shift[256];
static int map_rdy;

static void build_map(void) {
    static const uint8_t lo[] = "abcdefghijklmnopqrstuvwxyz1234567890\n\033\b\t -=[]\\#;'`,./";
    static const uint8_t hi[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\n\033\b\t _+{}|#:\"~<>?";
    for (int i = 0; i < 256; i++) { kbd_map[i] = 0; kbd_shift[i] = 0; }
    for (int i = 4; i <= 0x38 && i - 4 < (int)sizeof(lo); i++) {
        kbd_map[i] = lo[i - 4];
        kbd_shift[i] = hi[i - 4];
    }
    map_rdy = 1;
}

bool xhci_init(void) {
    if (find_ctl() < 0) return false;
    reset();
    setup_rings();
    start();

    int port = -1;
    for (int t = 0; t < 2000 && port < 0; t++) {
        for (uint32_t i = 0; i < max_ports; i++)
            if (rd(PORT(i)) & 1) { port = (int)i; break; }
        cpu_relax();
    }
    if (port < 0) { kprint("xHCI: no device\n"); return false; }
    kprint("xHCI: port %d connected\n", port);

    uint32_t ps = rd(PORT(port));
    wr(PORT(port), ps | (1U << 1));
    for (int t = 0; t < 5000; t++) {
        if (!(rd(PORT(port)) & (1U << 1))) break;
        cpu_relax();
    }

    if (enumerate() < 0) { kprint("xHCI: enum failed\n"); return false; }
    build_map();
    kprint("xHCI: ready\n");
    return true;
}

int xhci_read_keyboard(void) {
    if (!kbd_slot) return -1;
    if (!(evt_deq->c & 1)) return -1;
    __sync_synchronize();
    uint32_t len = (evt_deq->s >> 24);
    adv_evt();

    uint8_t code = 0;
    for (uint32_t i = 2; i < len && i < 8; i++)
        if (kbd_buf[i]) { code = kbd_buf[i]; break; }

    int ei = kbd_slot * 31 + kbd_ep;
    Trb *ring = xfer_rings[ei];
    if (ring) {
        ring[0].p = (uint64_t)(uintptr_t)kbd_buf;
        ring[0].s = 8;
        ring[0].c = TC_XFER | DIR_IN | IOC | 1;
        __sync_synchronize();
        wr(DB(kbd_slot), kbd_ep);
    }

    if (!code) return -1;
    if (!map_rdy) build_map();
    int shift = (kbd_buf[0] & 0x22) != 0;
    uint8_t ch = shift ? kbd_shift[code] : kbd_map[code];
    return ch ? (int)ch : -1;
}
