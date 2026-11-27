/* B21 (2026-11-27, -DB21_PROBE): read-only hardware probe for the QEMU calibration (docs/handoff-b19-bench-qemu-
 * 2026-11-27.md in the research tree; numbered B21 because B19/B20 went to the battery font and the load_clip fix).
 *
 * The module task (burst_task, every 50 ms) runs one step per tick from 8 s after power-on and writes binary results
 * into the record at DIAG 0x37D40 .. 0x38000 (unused until now); "save log" writes them to Z5LOG/DIAGnn.BIN and
 * research/qemu/decode_b21.py prints the report. The module already runs privileged (A42 reads SCTLR / TTBCR and
 * does ATS1CPR), so CP15 reads are allowed. What it does NOT do: no SCR read (UNDEF in Non-secure), no VBAR change,
 * no peripheral register read (only ATS1CPR address translations), no write that stays: CSSELR, CPACR, PAR, PMCR and
 * PMCNTENSET are restored before interrupts come back on. Registers that only exist on some cores are gated:
 * generic timer (CNTFRQ / CNTPCT) on ID_PFR1, L2CTLR on a Cortex-A7 / A15 part number, PMU on ID_DFR0, VBAR on the
 * security extensions, FPU ID registers only when CPACR accepts cp10 / cp11. Branch-only code (B21_FN): no jump
 * tables or switch tables outside the heap image. camera_verified: false. */
#define B21_OFF    0x37D40u
#define B21_WORDS  ((0x38000u - B21_OFF) / 4u)      /* 176 */
#define B21_START_MS 8000u
#define B21_FN __attribute__((section(".z5img.cm"), noinline, used, optimize("no-tree-loop-distribute-patterns", \
                              "no-jump-tables", "no-tree-switch-conversion")))

/* Word map (decode_b21.py mirrors it). */
enum {
    B21_MAGIC = 0, B21_VER, B21_STEP, B21_MS0, B21_MS1, B21_CORES, B21_TICKS, B21_RSV7,
    B21_MIDR = 8, B21_CTR, B21_TCMTR, B21_TLBTR, B21_MPIDR, B21_REVIDR,
    B21_PFR0 = 14, B21_PFR1, B21_DFR0, B21_AFR0, B21_MMFR0, B21_MMFR1, B21_MMFR2, B21_MMFR3,
    B21_ISAR0 = 22, B21_ISAR1, B21_ISAR2, B21_ISAR3, B21_ISAR4, B21_ISAR5,
    B21_CLIDR = 28, B21_AIDR, B21_CSSELR, B21_CCSIDR0, B21_CCSIDR1, B21_CCSIDR2, B21_CCSIDR3, B21_CCSIDR4,
    B21_CBAR = 36, B21_L2CTLR, B21_CPSR, B21_SCTLR, B21_ACTLR, B21_CPACR, B21_NSACR, B21_TTBCR,
    B21_TTBR0 = 44, B21_TTBR1, B21_DACR, B21_VBAR, B21_PRRR, B21_NMRR, B21_CONTEXTIDR, B21_RSV51,
    B21_PAR0 = 52,                                  /* 8 ATS1CPR results: SP805, GIC, GICD, GICC, CBAR, CBAR+0x1000, SD0, display */
    B21_FPU = 60, B21_CPACR_RB, B21_FPSID, B21_MVFR0, B21_MVFR1, B21_FPEXC,
    B21_CNTFRQ = 66, B21_PMCR, B21_PMCNTEN, B21_PMUSERENR,
    B21_FREQ = 70,                                  /* 5 rounds x (ms, cycles, timer ticks, mpidr before | after << 16) */
    B21_BENCH = 90,                                 /* 8 benches x (iterations / bytes, best cycles, best ticks, runs) */
    B21_END = 122
};

typedef char b21_fits[(B21_END <= B21_WORDS) ? 1 : -1];

B21_FN static u32 b21_irq_off(void)
{
    u32 cpsr;
    __asm__ volatile ("mrs %0, cpsr\ncpsid if" : "=r"(cpsr) :: "memory", "cc");
    return cpsr;
}

B21_FN static void b21_irq_restore(u32 cpsr)
{
    __asm__ volatile ("msr cpsr_c, %0" :: "r"(cpsr) : "memory", "cc");
}

B21_FN static u32 b21_mpidr(void)
{
    u32 v;
    __asm__ volatile ("mrc p15, 0, %0, c0, c0, 5" : "=r"(v));
    return v;
}

B21_FN static u32 b21_pmccntr(void)
{
    u32 v;
    __asm__ volatile ("mrc p15, 0, %0, c9, c13, 0" : "=r"(v));
    return v;
}

B21_FN static u32 b21_cntpct(void)                 /* low word of CNTVCT (always readable at PL1, unlike CNTPCT
                                                    * under virtualization); only when the generic timer exists */
{
    u32 lo, hi;
    __asm__ volatile ("isb\nmrrc p15, 1, %0, %1, c14" : "=r"(lo), "=r"(hi));
    (void)hi;
    return lo;
}

B21_FN static u32 b21_has_timer(volatile u32 *b) { return ((b[B21_PFR1] >> 16) & 15u) != 0u; }
B21_FN static u32 b21_has_pmu(volatile u32 *b)
{
    u32 v = (b[B21_DFR0] >> 24) & 15u;
    return v != 0u && v != 15u;
}

B21_FN static u32 b21_ats1cpr(u32 va)
{
    u32 saved, par, cpsr = b21_irq_off();
    __asm__ volatile ("mrc p15, 0, %0, c7, c4, 0" : "=r"(saved));
    __asm__ volatile ("mcr p15, 0, %0, c7, c8, 0" :: "r"(va) : "memory");
    __asm__ volatile ("isb\nmrc p15, 0, %0, c7, c4, 0" : "=r"(par) :: "memory");
    __asm__ volatile ("mcr p15, 0, %0, c7, c4, 0\nisb" :: "r"(saved) : "memory");
    b21_irq_restore(cpsr);
    return par;
}

B21_FN static void b21_ids(volatile u32 *b)
{
    u32 v, cpsr, part;
#define B21_RD(i, op1, crn, crm, op2) do { __asm__ volatile ("mrc p15, " #op1 ", %0, " #crn ", " #crm ", " #op2 : "=r"(v)); \
                                           b[i] = v; } while (0)
    B21_RD(B21_MIDR, 0, c0, c0, 0); B21_RD(B21_CTR, 0, c0, c0, 1); B21_RD(B21_TCMTR, 0, c0, c0, 2);
    B21_RD(B21_TLBTR, 0, c0, c0, 3); B21_RD(B21_MPIDR, 0, c0, c0, 5); B21_RD(B21_REVIDR, 0, c0, c0, 6);
    B21_RD(B21_PFR0, 0, c0, c1, 0); B21_RD(B21_PFR1, 0, c0, c1, 1); B21_RD(B21_DFR0, 0, c0, c1, 2);
    B21_RD(B21_AFR0, 0, c0, c1, 3); B21_RD(B21_MMFR0, 0, c0, c1, 4); B21_RD(B21_MMFR1, 0, c0, c1, 5);
    B21_RD(B21_MMFR2, 0, c0, c1, 6); B21_RD(B21_MMFR3, 0, c0, c1, 7);
    B21_RD(B21_ISAR0, 0, c0, c2, 0); B21_RD(B21_ISAR1, 0, c0, c2, 1); B21_RD(B21_ISAR2, 0, c0, c2, 2);
    B21_RD(B21_ISAR3, 0, c0, c2, 3); B21_RD(B21_ISAR4, 0, c0, c2, 4); B21_RD(B21_ISAR5, 0, c0, c2, 5);
    B21_RD(B21_CLIDR, 1, c0, c0, 1); B21_RD(B21_AIDR, 1, c0, c0, 7);
    B21_RD(B21_CBAR, 4, c15, c0, 0);                /* the stock reset code reads it the same way (0x10020324) */
    B21_RD(B21_SCTLR, 0, c1, c0, 0); B21_RD(B21_ACTLR, 0, c1, c0, 1); B21_RD(B21_CPACR, 0, c1, c0, 2);
    B21_RD(B21_NSACR, 0, c1, c1, 2);
    B21_RD(B21_TTBR0, 0, c2, c0, 0); B21_RD(B21_TTBR1, 0, c2, c0, 1); B21_RD(B21_TTBCR, 0, c2, c0, 2);
    B21_RD(B21_DACR, 0, c3, c0, 0); B21_RD(B21_PRRR, 0, c10, c2, 0); B21_RD(B21_NMRR, 0, c10, c2, 1);
    B21_RD(B21_CONTEXTIDR, 0, c13, c0, 1);
    if (((b[B21_PFR1] >> 4) & 15u) != 0u) B21_RD(B21_VBAR, 0, c12, c0, 0);   /* security extensions */
    part = (b[B21_MIDR] >> 4) & 0xFFFu;
    if ((b[B21_MIDR] >> 24) == 0x41u && (part == 0xC07u || part == 0xC0Fu)) B21_RD(B21_L2CTLR, 1, c9, c0, 2);
    __asm__ volatile ("mrs %0, cpsr" : "=r"(v));
    b[B21_CPSR] = v;
    cpsr = b21_irq_off();                           /* CSSELR is shared with set/way cache maintenance */
    {
        u32 saved, lvl, ctype, k = 0u;
        __asm__ volatile ("mrc p15, 2, %0, c0, c0, 0" : "=r"(saved));
        b[B21_CSSELR] = saved;
        for (lvl = 0u; lvl < 3u && k < 5u; lvl++) {
            ctype = (b[B21_CLIDR] >> (lvl * 3u)) & 7u;
            if (ctype == 0u) break;
            if (ctype == 1u || ctype == 3u) {       /* instruction cache (alone or split) */
                __asm__ volatile ("mcr p15, 2, %1, c0, c0, 0\nisb\nmrc p15, 1, %0, c0, c0, 0"
                                  : "=r"(v) : "r"((lvl << 1) | 1u) : "memory");
                b[B21_RSV7] |= ((lvl + 1u) << 1 | 1u) << (k * 4u);   /* entry k: level << 1 | instruction */
                b[B21_CCSIDR0 + k++] = v;
            }
            if (ctype >= 2u && k < 5u) {            /* data or unified */
                __asm__ volatile ("mcr p15, 2, %1, c0, c0, 0\nisb\nmrc p15, 1, %0, c0, c0, 0"
                                  : "=r"(v) : "r"(lvl << 1) : "memory");
                b[B21_RSV7] |= ((lvl + 1u) << 1) << (k * 4u);
                b[B21_CCSIDR0 + k++] = v;
            }
        }
        __asm__ volatile ("mcr p15, 2, %0, c0, c0, 0\nisb" :: "r"(saved) : "memory");
    }
    b21_irq_restore(cpsr);
#undef B21_RD
}

/* Only after CPACR accepted cp10 / cp11: VMRS FPSID / MVFR0 / MVFR1 / FPEXC (encoded, the toolchain is soft-float). */
B21_FN static void b21_fpu_id(volatile u32 *b)
{
    register u32 r0 __asm__("r0");
    __asm__ volatile (".inst.w 0xEEF00A10" : "=r"(r0)); b[B21_FPSID] = r0;
    __asm__ volatile (".inst.w 0xEEF70A10" : "=r"(r0)); b[B21_MVFR0] = r0;
    __asm__ volatile (".inst.w 0xEEF60A10" : "=r"(r0)); b[B21_MVFR1] = r0;
    __asm__ volatile (".inst.w 0xEEF80A10" : "=r"(r0)); b[B21_FPEXC] = r0;
}

B21_FN static void b21_fpu(volatile u32 *b)
{
    u32 orig, rb, cpsr = b21_irq_off();
    __asm__ volatile ("mrc p15, 0, %0, c1, c0, 2" : "=r"(orig));
    __asm__ volatile ("mcr p15, 0, %0, c1, c0, 2\nisb" :: "r"(orig | 0x00F00000u) : "memory");
    __asm__ volatile ("mrc p15, 0, %0, c1, c0, 2" : "=r"(rb));
    b[B21_CPACR_RB] = rb;
    b[B21_FPU] = (rb & 0x00F00000u) == 0x00F00000u ? 1u : (rb & 0x00F00000u) ? 2u : 0u;   /* 1 full, 2 partial, 0 none */
#ifdef B21_FPU_UNDEF_TEST
    /* Emulator only (never on the camera): run the VMRS even without cp10/cp11, to check that the accurate QEMU
     * profile raises UNDEF like the camera would. Marker: RSV51 = 1 before, 2 after. */
    b[B21_RSV51] = 1u;
    b21_fpu_id(b);
    b[B21_RSV51] = 2u;
#else
    if (b[B21_FPU] == 1u) b21_fpu_id(b);
#endif
    __asm__ volatile ("mcr p15, 0, %0, c1, c0, 2\nisb" :: "r"(orig) : "memory");
    b21_irq_restore(cpsr);
}

B21_FN static void b21_pars(volatile u32 *b)
{
    u32 cbar = b[B21_CBAR] & ~0x7FFFu;
    b[B21_PAR0 + 0] = b21_ats1cpr(0x0426C000u);    /* SP805 watchdog (stock literals) */
    b[B21_PAR0 + 1] = b21_ats1cpr(0x04300000u);    /* GIC */
    b[B21_PAR0 + 2] = b21_ats1cpr(0x04301000u);    /* GICD */
    b[B21_PAR0 + 3] = b21_ats1cpr(0x04302000u);    /* GICC */
    b[B21_PAR0 + 4] = cbar ? b21_ats1cpr(cbar) : 0u;
    b[B21_PAR0 + 5] = cbar ? b21_ats1cpr(cbar + 0x1000u) : 0u;
    b[B21_PAR0 + 6] = b21_ats1cpr(0x2A100000u);    /* SD0 */
    b[B21_PAR0 + 7] = b21_ats1cpr(0x20140000u);    /* display */
}

/* PMU: enable the cycle counter (no /64, no reset), return the old PMCR / PMCNTENSET to restore. */
B21_FN static void b21_pmu_on(u32 *pmcr, u32 *en)
{
    __asm__ volatile ("mrc p15, 0, %0, c9, c12, 0" : "=r"(*pmcr));
    __asm__ volatile ("mrc p15, 0, %0, c9, c12, 1" : "=r"(*en));
    __asm__ volatile ("mcr p15, 0, %0, c9, c12, 0\nisb" :: "r"((*pmcr | 1u) & ~8u) : "memory");
    __asm__ volatile ("mcr p15, 0, %0, c9, c12, 1\nisb" :: "r"(0x80000000u) : "memory");
}

B21_FN static void b21_pmu_off(u32 pmcr, u32 en)
{
    if (!(en & 0x80000000u)) __asm__ volatile ("mcr p15, 0, %0, c9, c12, 2\nisb" :: "r"(0x80000000u) : "memory");
    __asm__ volatile ("mcr p15, 0, %0, c9, c12, 0\nisb" :: "r"(pmcr) : "memory");
}

/* One 10 ms window on the module's millisecond clock: cycles and timer ticks over it. */
B21_FN static void b21_freq(volatile u32 *b, u32 round)
{
    volatile u32 *f = b + B21_FREQ + round * 4u;
    u32 pmcr = 0u, en = 0u, m0, m1, c0 = 0u, c1 = 0u, t0 = 0u, t1 = 0u, a0 = b21_mpidr();
    u32 pmu = b21_has_pmu(b), tim = b21_has_timer(b);
    if (pmu) b21_pmu_on(&pmcr, &en);
    m0 = *(volatile u32 *)CM_MS_CLOCK;
    while (*(volatile u32 *)CM_MS_CLOCK == m0) {}  /* start on a tick edge */
    m0 = *(volatile u32 *)CM_MS_CLOCK;
    if (pmu) c0 = b21_pmccntr();
    if (tim) t0 = b21_cntpct();
    while ((u32)(*(volatile u32 *)CM_MS_CLOCK - m0) < 10u) {}
    if (pmu) c1 = b21_pmccntr();
    if (tim) t1 = b21_cntpct();
    m1 = *(volatile u32 *)CM_MS_CLOCK;
    if (pmu) b21_pmu_off(pmcr, en);
    f[0] = m1 - m0; f[1] = c1 - c0; f[2] = t1 - t0;
    f[3] = (a0 & 0xFFFFu) | (b21_mpidr() & 0xFFFFu) << 16;
}

/* Micro-benchmarks (inline asm, so nothing is folded away). k: 0 add chain, 1 mul chain, 2 four independent add
 * chains, 3 L1 read 16 KiB x 64, 4 read of the 256 KiB record x 4, 5 read of 4 MiB of MAIN code (0x10020000),
 * 6 pointer chase in the 16 KiB of record 0 .. 0x4000 left as is (read-only: follows the words as offsets). */
B21_FN static u32 b21_kernel(u32 k, u32 buf)
{
    u32 a = 1u, n, p, e, w = 3u;
    if (k == 0u) {
        n = 100000u;
        __asm__ volatile ("1: adds %0, %0, #1\nadds %0, %0, #1\nadds %0, %0, #1\nadds %0, %0, #1\n"
                          "adds %0, %0, #1\nadds %0, %0, #1\nadds %0, %0, #1\nadds %0, %0, #1\n"
                          "subs %1, %1, #1\nbne 1b" : "+r"(a), "+r"(n) :: "cc");
        return 800000u;
    }
    if (k == 1u) {
        n = 50000u;
        __asm__ volatile ("1: mul %0, %0, %2\nmul %0, %0, %2\nmul %0, %0, %2\nmul %0, %0, %2\n"
                          "mul %0, %0, %2\nmul %0, %0, %2\nmul %0, %0, %2\nmul %0, %0, %2\n"
                          "subs %1, %1, #1\nbne 1b" : "+r"(a), "+r"(n) : "r"(w) : "cc");
        return 400000u;
    }
    if (k == 2u) {
        u32 x = 0u, y = 0u, z = 0u;
        n = 100000u;
        __asm__ volatile ("1: adds %0, %0, #1\nadds %2, %2, #1\nadds %3, %3, #1\nadds %4, %4, #1\n"
                          "adds %0, %0, #1\nadds %2, %2, #1\nadds %3, %3, #1\nadds %4, %4, #1\n"
                          "subs %1, %1, #1\nbne 1b" : "+r"(a), "+r"(n), "+r"(x), "+r"(y), "+r"(z) :: "cc");
        return 800000u;
    }
    if (k == 6u) {                                  /* dependent loads: p = buf + (word at p & 0x3FFC) */
        n = 100000u; p = buf;
        __asm__ volatile ("1: ldr %2, [%0]\nand %2, %2, %4\nadd %0, %3, %2\nsubs %1, %1, #1\nbne 1b"
                          : "+r"(p), "+r"(n), "=&r"(e) : "r"(buf), "r"(0x3FFCu) : "cc", "memory");
        return 100000u;
    }
    if (k == 3u) { p = buf; e = buf + 0x4000u; n = 64u; }
    else if (k == 4u) { p = buf; e = buf + 0x40000u; n = 4u; }
    else { p = 0x10020000u; e = 0x10420000u; n = 1u; }
    {
        u32 bytes = (e - p) * n, q;
        for (; n; n--) {
            q = p;
            __asm__ volatile ("1: ldmia %0!, {r2, r3, r4, r5}\nldmia %0!, {r2, r3, r4, r5}\n"
                              "ldmia %0!, {r2, r3, r4, r5}\nldmia %0!, {r2, r3, r4, r5}\ncmp %0, %1\nblo 1b"
                              : "+r"(q) : "r"(e) : "r2", "r3", "r4", "r5", "cc", "memory");
        }
        return bytes;
    }
}

B21_FN static void b21_bench(volatile u32 *b, u32 k, u32 buf)
{
    volatile u32 *r = b + B21_BENCH + k * 4u;
    u32 pmcr = 0u, en = 0u, c0 = 0u, c1 = 0u, t0 = 0u, t1 = 0u, it;
    u32 pmu = b21_has_pmu(b), tim = b21_has_timer(b);
    if (pmu) b21_pmu_on(&pmcr, &en);
    if (pmu) c0 = b21_pmccntr();
    if (tim) t0 = b21_cntpct();
    it = b21_kernel(k, buf);
    if (pmu) c1 = b21_pmccntr();
    if (tim) t1 = b21_cntpct();
    if (pmu) b21_pmu_off(pmcr, en);
    r[0] = it;
    if (!r[3] || c1 - c0 < r[1]) { r[1] = c1 - c0; r[2] = t1 - t0; }   /* keep the fastest of the runs */
    r[3] += 1u;
}

B21_FN static void b21_step(cm_t *c)
{
    volatile u32 *b;
    u32 s, i;
    if (!c->dg_buf || *(volatile u32 *)CM_MS_CLOCK < B21_START_MS) return;
    b = (volatile u32 *)(c->dg_buf + B21_OFF);
    if (b[B21_MAGIC] != 0x50313242u) {              /* 'B21P' */
        for (i = 1u; i < B21_WORDS; i++) b[i] = 0u;
        b[B21_VER] = 1u;
        b[B21_MS0] = *(volatile u32 *)CM_MS_CLOCK;
        b[B21_MAGIC] = 0x50313242u;
    }
    b[B21_CORES] |= 1u << (b21_mpidr() & 15u);     /* cores this task ran on */
    s = b[B21_STEP];
    if (s & 0x80000000u) return;
    b[B21_TICKS] += 1u;
    if (s == 0u) b21_ids(b);
    else if (s == 1u) b21_fpu(b);
    else if (s == 2u) {
        b21_pars(b);
        if (b21_has_timer(b)) {
            __asm__ volatile ("mrc p15, 0, %0, c14, c0, 0" : "=r"(i));
            b[B21_CNTFRQ] = i;
        }
        if (b21_has_pmu(b)) {
            __asm__ volatile ("mrc p15, 0, %0, c9, c12, 0" : "=r"(i)); b[B21_PMCR] = i;
            __asm__ volatile ("mrc p15, 0, %0, c9, c12, 1" : "=r"(i)); b[B21_PMCNTEN] = i;
            __asm__ volatile ("mrc p15, 0, %0, c9, c14, 0" : "=r"(i)); b[B21_PMUSERENR] = i;
        }
    } else if (s < 8u) b21_freq(b, s - 3u);         /* steps 3-7 */
    else if (s < 8u + 7u * 3u) {                   /* steps 8-28: 7 kernels, 3 rounds (no division in card code) */
        u32 k = s - 8u;
        while (k >= 7u) k -= 7u;
        b21_bench(b, k, c->dg_buf);
    }
    if (s + 1u >= 8u + 7u * 3u) {
        b[B21_MS1] = *(volatile u32 *)CM_MS_CLOCK;
        b[B21_STEP] = 0x80000000u | (s + 1u);
    } else {
        b[B21_STEP] = s + 1u;
    }
}
