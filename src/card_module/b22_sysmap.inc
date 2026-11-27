/* B22 (2026-11-27, -DB22_SYSMAP, readout only): system map from RAM only, no peripheral register is read.
 *
 * At "save log" (diag_write, after the file is open, as A57 / B6 do) the record's event-ring part 0x4000 .. 0x10000 is
 * replaced by:
 *   0x4000  header 'B22M': version, ms, SCTLR, TTBCR, TTBR0, TTBR1, DACR, MPIDR, record count, records dropped,
 *           L2 tables walked, L2 tables skipped (not identity mapped), status
 *   0x4100  GIC / platform variables: 0xC18EB360 .. 0xC18EB3F0 (36 words: [+4] GICC, [+8] GICD, [+0xC] tick IRQ,
 *           [+0x10] IRQ count, [+0x64 / +0x68] IRQ enter / exit hooks ...), then the platform block 0xC2A20954
 *           (12 words, filled by 0x100202F4 from CBAR)
 *   0x4200  first-level IRQ table 0xC2A20504 (256 words; the IRQ entry 0x10035198 jumps through it)
 *   0x4600  registered IRQ handlers 0xC2A3C5E0 (256 words; the common entry 0x10038CFC calls through it), then the
 *           per-core IRQ nesting counters 0xC2A20914 (4 words) at 0x4A00
 *   0x5000  page-table records up to 0x10000, 16 bytes each: VA | kind (kind in bits 0-3: 0 L1 fault, 1 section,
 *           2 supersection, 3 small page, 4 large page, 5 L2 fault, 6 L1 table not identity mapped, 7 reserved),
 *           number of 4 KiB units, first raw descriptor, the L1 table descriptor (for L2 kinds) or 0.
 *           Consecutive units merge when kind, attributes and (for mapped kinds) physical contiguity match.
 * TTBR0's table and each L2 table are read through their virtual address only after ATS1CPR shows it maps to the
 * same physical address (the firmware maps RAM 1:1); otherwise that table is skipped and counted.
 * decode: research/qemu/decode_b22.py. camera_verified: false. */
#define B22_OFF      0x4000u
#define B22_REC_OFF  0x5000u
#ifdef B23_PERIPH
#define B22_REC_END  0x7F80u          /* B23 uses 0x7F80 (reader code) .. 0x10000 */
#else
#define B22_REC_END  0x10000u
#endif
#define B22_FN __attribute__((section(".z5img.cm"), noinline, used, optimize("no-tree-loop-distribute-patterns", \
                              "no-jump-tables", "no-tree-switch-conversion")))

typedef struct { u32 *rec; u32 n, max, drop; u32 va, kind, units, desc, l1, pa_next, attr; } b22_walk_t;

B22_FN static u32 b22_par(u32 va)
{
    u32 saved, par, cpsr;
    __asm__ volatile ("mrs %0, cpsr\ncpsid if" : "=r"(cpsr) :: "memory", "cc");
    __asm__ volatile ("mrc p15, 0, %0, c7, c4, 0" : "=r"(saved));
    __asm__ volatile ("mcr p15, 0, %0, c7, c8, 0" :: "r"(va) : "memory");
    __asm__ volatile ("isb\nmrc p15, 0, %0, c7, c4, 0" : "=r"(par) :: "memory");
    __asm__ volatile ("mcr p15, 0, %0, c7, c4, 0\nisb\nmsr cpsr_c, %1" :: "r"(saved), "r"(cpsr) : "memory", "cc");
    return par;
}

B22_FN static u32 b22_identity(u32 pa)            /* the 1 KiB / 16 KiB table at PA can be read at VA == PA */
{
    u32 par = b22_par(pa);
    return !(par & 1u) && (par & 0xFFFFF000u) == (pa & 0xFFFFF000u);
}

B22_FN static void b22_flush(b22_walk_t *w)
{
    if (!w->units) return;
    if (w->n < w->max) {
        u32 *r = w->rec + w->n * 4u;
        r[0] = w->va | w->kind; r[1] = w->units; r[2] = w->desc; r[3] = w->l1;
        w->n++;
    } else {
        w->drop++;
    }
    w->units = 0u;
}

/* One 4 KiB-granular unit (or a run of `units`) with physical address pa (0 for faults) and attribute key attr. */
B22_FN static void b22_add(b22_walk_t *w, u32 va, u32 kind, u32 units, u32 desc, u32 l1, u32 pa, u32 attr)
{
    u32 mapped = kind != 0u && kind != 5u && kind != 6u && kind != 7u;
    if (w->units && w->kind == kind && w->l1 == l1 && w->attr == attr && w->va + w->units * 0x1000u == va &&
        (!mapped || w->pa_next == pa)) {
        w->units += units;
        w->pa_next = pa + units * 0x1000u;
        return;
    }
    b22_flush(w);
    w->va = va; w->kind = kind; w->units = units; w->desc = desc; w->l1 = l1; w->attr = attr;
    w->pa_next = pa + units * 0x1000u;
}

B22_FN static void b22_snapshot(u32 *b)
{
    volatile u32 *h = (volatile u32 *)(b + B22_OFF / 4u);
    b22_walk_t w;
    u32 i, j, v, ttbr0, l1base, l2ok = 0u, l2skip = 0u;
    for (i = 0; i < (B22_REC_END - B22_OFF) / 4u; i++) b[B22_OFF / 4u + i] = 0u;
    h[0] = 0x4D323242u;                             /* 'B22M' */
    h[1] = 1u;
    h[2] = *(volatile u32 *)CM_MS_CLOCK;
    __asm__ volatile ("mrc p15, 0, %0, c1, c0, 0" : "=r"(v)); h[3] = v;
    __asm__ volatile ("mrc p15, 0, %0, c2, c0, 2" : "=r"(v)); h[4] = v;
    __asm__ volatile ("mrc p15, 0, %0, c2, c0, 0" : "=r"(ttbr0)); h[5] = ttbr0;
    __asm__ volatile ("mrc p15, 0, %0, c2, c0, 1" : "=r"(v)); h[6] = v;
    __asm__ volatile ("mrc p15, 0, %0, c3, c0, 0" : "=r"(v)); h[7] = v;
    __asm__ volatile ("mrc p15, 0, %0, c0, c0, 5" : "=r"(v)); h[8] = v;
    for (i = 0; i < 36u; i++) b[0x4100u / 4u + i] = ((const volatile u32 *)0xC18EB360u)[i];
    for (i = 0; i < 12u; i++) b[0x4190u / 4u + i] = ((const volatile u32 *)0xC2A20954u)[i];
    for (i = 0; i < 256u; i++) b[0x4200u / 4u + i] = ((const volatile u32 *)0xC2A20504u)[i];
    for (i = 0; i < 256u; i++) b[0x4600u / 4u + i] = ((const volatile u32 *)0xC2A3C5E0u)[i];
    for (i = 0; i < 4u; i++) b[0x4A00u / 4u + i] = ((const volatile u32 *)0xC2A20914u)[i];
    w.rec = b + B22_REC_OFF / 4u; w.n = 0u; w.max = (B22_REC_END - B22_REC_OFF) / 16u; w.drop = 0u; w.units = 0u;
    w.va = 0u; w.kind = 0u; w.desc = 0u; w.l1 = 0u; w.pa_next = 0u; w.attr = 0u;
    h[15] = 0u;
    if ((h[4] & 7u) != 0u) { h[15] = 1u; goto done; }          /* TTBCR.N != 0: TTBR0 covers less than 4 GiB */
    l1base = ttbr0 & 0xFFFFC000u;
    if (!b22_identity(l1base) || !b22_identity(l1base + 0x3000u)) { h[15] = 2u; goto done; }
    for (i = 0; i < 4096u; i++) {
        u32 d = ((const volatile u32 *)l1base)[i], va = i << 20, t = d & 3u;
        if (t == 0u) {
            b22_add(&w, va, 0u, 256u, d, 0u, 0u, 0u);
        } else if (t == 2u && !(d & (1u << 18))) {  /* section: base 31:20, attributes 19:0 */
            b22_add(&w, va, 1u, 256u, d, 0u, d & 0xFFF00000u, d & 0x000FFFFFu);
        } else if (t == 2u) {                       /* supersection: base 31:24, 16 entries */
            b22_add(&w, va, 2u, 256u, d, 0u, (d & 0xFF000000u) | ((i & 15u) << 20), d & 0x00FFFFFFu & ~0x00F00000u);
        } else if (t == 1u) {                       /* page table: base 31:10; domain, NS, PXN in the L1 word */
            u32 l2 = d & 0xFFFFFC00u, l1key = d & 0x3FFu;
            if (!b22_identity(l2)) {
                l2skip++;
                b22_add(&w, va, 6u, 256u, d, d, 0u, 0u);
                continue;
            }
            l2ok++;
            for (j = 0; j < 256u; j++) {
                u32 e = ((const volatile u32 *)l2)[j], pva = va | (j << 12);
                if ((e & 3u) == 0u) b22_add(&w, pva, 5u, 1u, e, l1key, 0u, 0u);
                else if ((e & 3u) == 1u)            /* large page 64 KiB: base 31:16 */
                    b22_add(&w, pva, 4u, 1u, e, l1key, (e & 0xFFFF0000u) | ((j & 15u) << 12), e & 0xFFFFu);
                else                                /* small page 4 KiB: base 31:12, attributes 11:0 */
                    b22_add(&w, pva, 3u, 1u, e, l1key, e & 0xFFFFF000u, e & 0xFFFu);
            }
        } else {
            b22_add(&w, va, 7u, 256u, d, 0u, 0u, d);
        }
    }
    b22_flush(&w);
done:
    h[9] = w.n; h[10] = w.drop; h[11] = l2ok; h[12] = l2skip;
    h[13] = *(volatile u32 *)CM_MS_CLOCK;
}
