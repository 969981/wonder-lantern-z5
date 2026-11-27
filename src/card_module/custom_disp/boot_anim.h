/* B25: Matrix green digital rain -> "WonderLantern" boot animation (card-module only).
 * Runs in custom_disp_image on APPLV LCD/EVF OSD; any physical button or dial stops it immediately.
 * Z5 OSD surfaces are bottom-up (y=0 is bottom row); boot_anim_row_y() maps top-down screen Y.
 * All static data lives inside .z5img.custom_disp_image (no .rodata, no VFP/NEON, no libgcc division). */
#ifdef BOOT_ANIM

#define BOOT_ANIM_DONE        0u
#define BOOT_ANIM_ARMED       1u
#define BOOT_ANIM_RUN         2u
#define BOOT_ANIM_CLEAN       3u

#define BOOT_ANIM_COLS        80u
#define BOOT_ANIM_ROWS        34u
#define BOOT_ANIM_DURATION_MS 3800u
#define BOOT_ANIM_STEP_MS     45u

#define BOOT_ANIM_SW_SNAPSHOT 0x101ED79Fu

/* Premultiplied RGBA8888 in little-endian memory: 0xAABBGGRR. */
#define BA_RGBA(r, g, b, a) (((u32)(a) << 24) | ((u32)(b) << 16) | ((u32)(g) << 8) | (u32)(r))
#define BA_BG        BA_RGBA(0x03, 0x1A, 0x18, 0xFF)
#define BA_HEAD      BA_RGBA(0xE0, 0xFF, 0xE8, 0xFF)
#define BA_BRIGHT    BA_RGBA(0x36, 0xFA, 0x74, 0xFF)
#define BA_MID       BA_RGBA(0x14, 0xB8, 0x48, 0xFF)
#define BA_DIM       BA_RGBA(0x08, 0x5E, 0x2A, 0xFF)
#define BA_LOGO_BG   BA_RGBA(0x0C, 0x42, 0x2C, 0xFF)
#define BA_LOGO_CORE BA_RGBA(0xEC, 0xFF, 0xF0, 0xFF)
#define BA_LOGO_GLOW BA_RGBA(0x70, 0xFF, 0x98, 0xFF)
#define BA_TEXT      BA_RGBA(0xB8, 0xFF, 0xCA, 0xFF)

typedef struct {
    volatile u32 state;
    u32 start_tick, last_step_tick, frame, prng;
    u32 sw_valid;
    u32 base_sw[4];
    u16 base_enc[6];
    u32 owned[4];
    u32 owned_w[4];
    u32 owned_h[4];
    signed short col_y[BOOT_ANIM_COLS];
    u8  col_len[BOOT_ANIM_COLS];
    u8  col_spd[BOOT_ANIM_COLS];
    u8  col_acc[BOOT_ANIM_COLS];
    u8  col_seed[BOOT_ANIM_COLS];
    u8  logo_lit[BOOT_ANIM_COLS];
} boot_anim_state;

/* In-image read-only tables (336 bytes):
 *   [0..209]   42 glyphs x 5 columns (5x7 font: 0-9, A-Z, /, :, +, -, =, space)
 *   [210..299] "WonderLantern" mask: 9 rows x 10 bytes (77 cols, bit = col & 7)
 *   [300..320] "Z5MOD / WONDERLANTERN" (21 glyph indices)
 *   [321..333] "ANY KEY: SKIP" (13 glyph indices) */
Z5_IMAGE(custom_disp_image) __attribute__((naked, noinline, used, aligned(4)))
static const u8 *boot_anim_tables(void)
{
    __asm__ volatile (
        "adr r0, 1f\n"
        "bx lr\n"
        ".balign 4\n"
        "1:\n"
        "  .byte 0x3e, 0x51, 0x49, 0x45, 0x3e, 0x00, 0x42, 0x7f, 0x40, 0x00, 0x42, 0x61, 0x51, 0x49, 0x46, 0x21\n"
        "  .byte 0x41, 0x45, 0x4b, 0x31, 0x18, 0x14, 0x12, 0x7f, 0x10, 0x27, 0x45, 0x45, 0x45, 0x39, 0x3c, 0x4a\n"
        "  .byte 0x49, 0x49, 0x30, 0x01, 0x71, 0x09, 0x05, 0x03, 0x36, 0x49, 0x49, 0x49, 0x36, 0x06, 0x49, 0x49\n"
        "  .byte 0x29, 0x1e, 0x7e, 0x11, 0x11, 0x11, 0x7e, 0x7f, 0x49, 0x49, 0x49, 0x36, 0x3e, 0x41, 0x41, 0x41\n"
        "  .byte 0x22, 0x7f, 0x41, 0x41, 0x22, 0x1c, 0x7f, 0x49, 0x49, 0x49, 0x41, 0x7f, 0x09, 0x09, 0x09, 0x01\n"
        "  .byte 0x3e, 0x41, 0x49, 0x49, 0x7a, 0x7f, 0x08, 0x08, 0x08, 0x7f, 0x00, 0x41, 0x7f, 0x41, 0x00, 0x20\n"
        "  .byte 0x40, 0x41, 0x3f, 0x01, 0x7f, 0x08, 0x14, 0x22, 0x41, 0x7f, 0x40, 0x40, 0x40, 0x40, 0x7f, 0x02\n"
        "  .byte 0x0c, 0x02, 0x7f, 0x7f, 0x04, 0x08, 0x10, 0x7f, 0x3e, 0x41, 0x41, 0x41, 0x3e, 0x7f, 0x09, 0x09\n"
        "  .byte 0x09, 0x06, 0x3e, 0x41, 0x51, 0x21, 0x5e, 0x7f, 0x09, 0x19, 0x29, 0x46, 0x46, 0x49, 0x49, 0x49\n"
        "  .byte 0x31, 0x01, 0x01, 0x7f, 0x01, 0x01, 0x3f, 0x40, 0x40, 0x40, 0x3f, 0x1f, 0x20, 0x40, 0x20, 0x1f\n"
        "  .byte 0x3f, 0x40, 0x38, 0x40, 0x3f, 0x63, 0x14, 0x08, 0x14, 0x63, 0x07, 0x08, 0x70, 0x08, 0x07, 0x61\n"
        "  .byte 0x51, 0x49, 0x45, 0x43, 0x20, 0x10, 0x08, 0x04, 0x02, 0x00, 0x36, 0x36, 0x00, 0x00, 0x08, 0x08\n"
        "  .byte 0x3e, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x14, 0x14, 0x14, 0x14, 0x14, 0x00, 0x00, 0x00\n"
        "  .byte 0x00, 0x00, 0x11, 0x00, 0x40, 0x00, 0x10, 0x00, 0x00, 0x01, 0x00, 0x00, 0x11, 0x00, 0x40, 0x00\n"
        "  .byte 0x10, 0x00, 0x00, 0x01, 0x00, 0x00, 0x11, 0x00, 0x40, 0x00, 0x10, 0x00, 0x00, 0x01, 0x00, 0x00\n"
        "  .byte 0x91, 0xf3, 0x78, 0x4e, 0x17, 0x38, 0xcf, 0xe7, 0x74, 0x0f, 0x55, 0x14, 0x45, 0xd1, 0x14, 0x40\n"
        "  .byte 0x11, 0x11, 0x4d, 0x11, 0x55, 0x14, 0x45, 0x5f, 0x10, 0x78, 0x11, 0xf1, 0x05, 0x11, 0x5b, 0x14\n"
        "  .byte 0x45, 0x41, 0x10, 0x44, 0x11, 0x11, 0x04, 0x11, 0x5b, 0x14, 0x45, 0x51, 0x10, 0x44, 0x11, 0x15\n"
        "  .byte 0x05, 0x11, 0x8a, 0x13, 0x79, 0x4e, 0xf0, 0x79, 0x11, 0xe2, 0x04, 0x11, 0x23, 0x05, 0x16, 0x18\n"
        "  .byte 0x0d, 0x29, 0x24, 0x29, 0x20, 0x18, 0x17, 0x0d, 0x0e, 0x1b, 0x15, 0x0a, 0x17, 0x1d, 0x0e, 0x1b\n"
        "  .byte 0x17, 0x0a, 0x17, 0x22, 0x29, 0x14, 0x0e, 0x22, 0x25, 0x29, 0x1c, 0x14, 0x12, 0x19, 0x00, 0x00\n"
    );
}

Z5_IMAGE(custom_disp_image) static boot_anim_state *boot_anim_data(void)
{
    u32 p = overlay_data()->boot_anim;
    return p ? (boot_anim_state *)p : 0;
}

Z5_IMAGE(custom_disp_image) static u32 boot_anim_active(void)
{
    boot_anim_state *a = boot_anim_data();
    return a && a->state != BOOT_ANIM_DONE;
}

Z5_IMAGE(custom_disp_image) static u32 boot_anim_rng(boot_anim_state *a)
{
    u32 x = a->prng;
    if (!x) x = 0x5A351501u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    a->prng = x;
    return x;
}

Z5_IMAGE(custom_disp_image) static u32 boot_anim_sw_ptr(void)
{
    u32 p = ((u32 (*)(void))BOOT_ANIM_SW_SNAPSHOT)();
    if ((p & 3u) || p < 0xC1800000u || p > 0xCD800000u - 0x9Cu) return 0u;
    return p;
}

Z5_IMAGE(custom_disp_image) static void boot_anim_capture_keys(boot_anim_state *a)
{
    u32 p = boot_anim_sw_ptr();
    if (!p) { a->sw_valid = 0u; return; }
    a->base_sw[0] = *(volatile const u32 *)(p + 0x04u);
    a->base_sw[1] = *(volatile const u32 *)(p + 0x18u);
    a->base_sw[2] = *(volatile const u32 *)(p + 0x2Cu);
    a->base_sw[3] = *(volatile const u32 *)(p + 0x40u);
    a->base_enc[0] = *(volatile const u16 *)(p + 0x64u);
    a->base_enc[1] = *(volatile const u16 *)(p + 0x6Cu);
    a->base_enc[2] = *(volatile const u16 *)(p + 0x74u);
    a->base_enc[3] = *(volatile const u16 *)(p + 0x7Cu);
    a->base_enc[4] = *(volatile const u16 *)(p + 0x84u);
    a->base_enc[5] = *(volatile const u16 *)(p + 0x8Cu);
    a->sw_valid = 1u;
}

Z5_IMAGE(custom_disp_image) static u32 boot_anim_key_pressed(boot_anim_state *a)
{
    if (!a->sw_valid) return 0u;
    u32 p = boot_anim_sw_ptr();
    if (!p) return 0u;
    if ((*(volatile const u32 *)(p + 0x04u) & ~a->base_sw[0]) ||
        (*(volatile const u32 *)(p + 0x18u) & ~a->base_sw[1]) ||
        (*(volatile const u32 *)(p + 0x2Cu) & ~a->base_sw[2]) ||
        (*(volatile const u32 *)(p + 0x40u) & ~a->base_sw[3])) return 1u;
    if (*(volatile const u16 *)(p + 0x64u) != a->base_enc[0] ||
        *(volatile const u16 *)(p + 0x6Cu) != a->base_enc[1] ||
        *(volatile const u16 *)(p + 0x74u) != a->base_enc[2] ||
        *(volatile const u16 *)(p + 0x7Cu) != a->base_enc[3] ||
        *(volatile const u16 *)(p + 0x84u) != a->base_enc[4] ||
        *(volatile const u16 *)(p + 0x8Cu) != a->base_enc[5]) return 1u;
    return 0u;
}

Z5_IMAGE(custom_disp_image) static void boot_anim_abort(boot_anim_state *a)
{
    if (a->state == BOOT_ANIM_ARMED) {
        a->state = BOOT_ANIM_DONE;
        return;
    }
    if (a->state == BOOT_ANIM_RUN) {
        u32 any = 0u;
        for (u32 i = 0u; i < 4u; i++) if (a->owned[i]) any = 1u;
        a->state = any ? BOOT_ANIM_CLEAN : BOOT_ANIM_DONE;
    }
}

/* Called from disp_drive (every 16ms), disp_prepare, and overlay_source_paint_impl. */
Z5_IMAGE(custom_disp_image) static u32 boot_anim_poll(void)
{
    boot_anim_state *a = boot_anim_data();
    if (!a || a->state != BOOT_ANIM_RUN) return 0u;
    u32 now = Z5_FULL_TICK;
    if (boot_anim_key_pressed(a) || (now - a->start_tick >= BOOT_ANIM_DURATION_MS) ||
        (!disp_output() && (!Z5_CUSTOM_DISP_SHOOTING_PAGE() || Z5_GUI_UI_MODE() != 0u))) {
        boot_anim_abort(a);
        return 1u;
    }
    return 0u;
}

Z5_IMAGE(custom_disp_image) static void boot_anim_init_rain(boot_anim_state *a)
{
    u32 now = Z5_FULL_TICK;
    a->start_tick = now;
    a->last_step_tick = now;
    a->frame = 0u;
    a->prng = now ^ 0xA5C35A19u;
    for (u32 c = 0u; c < BOOT_ANIM_COLS; c++) {
        u32 r = boot_anim_rng(a);
        /* Stagger streams across -4..+27 so frame 0 already has lush falling rain. */
        s32 y = (s32)(r & 31u) - 4;
        a->col_y[c] = (signed short)y;
        a->col_len[c] = (u8)(10u + ((r >> 5) & 15u));
        a->col_spd[c] = (u8)(1u + ((r >> 10) & 1u));
        a->col_acc[c] = (u8)((r >> 12) & 1u);
        a->col_seed[c] = (u8)(r >> 16);
        a->logo_lit[c] = 9u;
    }
    boot_anim_capture_keys(a);
    a->state = BOOT_ANIM_RUN;
}

Z5_IMAGE(custom_disp_image) static void boot_anim_step(boot_anim_state *a)
{
    a->frame++;
    u32 elapsed = Z5_FULL_TICK - a->start_tick;
    for (u32 c = 0u; c < BOOT_ANIM_COLS; c++) {
        if (++a->col_acc[c] < a->col_spd[c]) continue;
        a->col_acc[c] = 0u;
        a->col_y[c]++;
        if (a->col_y[c] >= 12) {
            u32 lit = (u32)(a->col_y[c] - 11);
            if (lit > 9u) lit = 9u;
            if (lit > a->logo_lit[c]) a->logo_lit[c] = (u8)lit;
        }
        if (elapsed >= 600u) a->logo_lit[c] = 9u;
        if (a->col_y[c] - (s32)a->col_len[c] > (s32)BOOT_ANIM_ROWS + 2) {
            u32 r = boot_anim_rng(a);
            a->col_y[c] = (signed short)-((s32)(r & 15u));
            a->col_len[c] = (u8)(10u + ((r >> 4) & 15u));
            a->col_seed[c] = (u8)(r >> 16);
        }
    }
}

/* Draw a 5x7 glyph at top-down screen coordinates (x0, y0) onto bottom-up Z5 OSD surface. */
Z5_IMAGE(custom_disp_image) static void boot_anim_glyph(
    volatile u32 *px, u32 width, u32 height, u32 x0, u32 y0, u32 glyph_idx, u32 fg, u32 bg)
{
    const u8 *g = boot_anim_tables() + glyph_idx * 5u;
    for (u32 r = 0u; r < 7u; r++) {
        u32 fb_y = height - 1u - (y0 + r);
        volatile u32 *row = px + fb_y * width + x0;
        u32 bit = 1u << r;
        row[0] = (g[0] & bit) ? fg : bg;
        row[1] = (g[1] & bit) ? fg : bg;
        row[2] = (g[2] & bit) ? fg : bg;
        row[3] = (g[3] & bit) ? fg : bg;
        row[4] = (g[4] & bit) ? fg : bg;
    }
}

/* Overlay 1px bold stroke for WonderLantern glyphs without overwriting bg. */
Z5_IMAGE(custom_disp_image) static void boot_anim_glyph_bold(
    volatile u32 *px, u32 width, u32 height, u32 x0, u32 y0, u32 glyph_idx, u32 fg)
{
    const u8 *g = boot_anim_tables() + glyph_idx * 5u;
    for (u32 r = 0u; r < 7u; r++) {
        u32 fb_y = height - 1u - (y0 + r);
        volatile u32 *row = px + fb_y * width + x0;
        u32 bit = 1u << r;
        if (g[0] & bit) row[1] = fg;
        if (g[1] & bit) row[2] = fg;
        if (g[2] & bit) row[3] = fg;
        if (g[3] & bit) row[4] = fg;
        if (g[4] & bit) row[5] = fg;
    }
}

Z5_IMAGE(custom_disp_image) static void boot_anim_fill_all(
    u32 surface, u32 width, u32 height, u32 color)
{
    volatile u32 *px = (volatile u32 *)surface;
    for (u32 y = 0u; y < height; y++) {
        volatile u32 *row = px + y * width;
        for (u32 x = 0u; x < width; x++) row[x] = color;
        level_sparse_mark(surface, y * width, width, height);
        level_sparse_mark(surface, y * width + width - 1u, width, height);
    }
}

Z5_IMAGE(custom_disp_image) static u32 boot_anim_logo_hit(const u8 *tbl, u32 col, u32 row)
{
    if (col < 1u || col >= 78u || row < 12u || row >= 21u) return 0u;
    u32 lc = col - 1u, lr = row - 12u;
    return (tbl[210u + lr * 10u + (lc >> 3)] >> (lc & 7u)) & 1u;
}

/* Clear any owned surface bank back to transparent (0) before native painters run. */
Z5_IMAGE(custom_disp_image) static void boot_anim_clean_surface(u32 surface, u32 width, u32 height)
{
    boot_anim_state *a = boot_anim_data();
    if (!a || a->state != BOOT_ANIM_CLEAN) return;
    u32 rem = 0u;
    for (u32 i = 0u; i < 4u; i++) {
        if (a->owned[i] == surface) {
            boot_anim_fill_all(surface, width, height, 0u);
            a->owned[i] = 0u;
            a->owned_w[i] = 0u;
            a->owned_h[i] = 0u;
        }
        if (a->owned[i]) rem = 1u;
    }
    if (!rem) a->state = BOOT_ANIM_DONE;
    *(volatile u32 *)(disp_canvas(disp_output()) + 0x44u) = 1u;
    if (Z5_HBASE_DIRTY <= 1u) Z5_HBASE_DIRTY = 1u;
}

Z5_IMAGE(custom_disp_image) static void boot_anim_paint(u32 surface, u32 width, u32 height)
{
    boot_anim_state *a = boot_anim_data();
    if (!a || a->state == BOOT_ANIM_DONE) return;
    if (width < 720u || height < 480u) return;

    if (a->state == BOOT_ANIM_ARMED) {
        boot_anim_init_rain(a);
    }
    if (a->state == BOOT_ANIM_RUN) {
        boot_anim_poll();
    }
    if (a->state == BOOT_ANIM_CLEAN) {
        boot_anim_clean_surface(surface, width, height);
        return;
    }
    if (a->state != BOOT_ANIM_RUN) return;

    /* Track rotating OSD surface banks. */
    u32 slot = 4u;
    for (u32 i = 0u; i < 4u; i++) {
        if (a->owned[i] == surface) { slot = i; break; }
    }
    if (slot == 4u) {
        for (u32 i = 0u; i < 4u; i++) {
            if (!a->owned[i]) { slot = i; break; }
        }
        if (slot == 4u) slot = 0u;
        a->owned[slot] = surface;
        a->owned_w[slot] = width;
        a->owned_h[slot] = height;
    }

    u32 now = Z5_FULL_TICK;
    for (u32 steps = 0u; steps < 4u && now - a->last_step_tick >= BOOT_ANIM_STEP_MS; steps++) {
        a->last_step_tick += BOOT_ANIM_STEP_MS;
        boot_anim_step(a);
    }
    if (now - a->last_step_tick >= BOOT_ANIM_STEP_MS * 4u) a->last_step_tick = now;

    /* Full opaque background fill every frame so native icons never poke through. */
    boot_anim_fill_all(surface, width, height, BA_BG);

    volatile u32 *px = (volatile u32 *)surface;
    const u8 *tbl = boot_anim_tables();
    u32 ox = (width - 720u) >> 1;
    u32 oy = (height - 480u) >> 1;

    /* Header (top-left): "Z5MOD / WONDERLANTERN" */
    for (u32 i = 0u; i < 21u; i++) {
        boot_anim_glyph(px, width, height, ox + 40u + i * 7u, oy + 16u, tbl[300u + i], BA_TEXT, BA_BG);
    }
    /* Countdown (top-right): "4 S" .. "1 S" */
    u32 elapsed = now - a->start_tick;
    u32 rem = elapsed < BOOT_ANIM_DURATION_MS ? BOOT_ANIM_DURATION_MS - elapsed : 0u;
    u32 sec = rem > 3000u ? 4u : rem > 2000u ? 3u : rem > 1000u ? 2u : 1u;
    boot_anim_glyph(px, width, height, ox + 656u, oy + 16u, sec, BA_BRIGHT, BA_BG);
    boot_anim_glyph(px, width, height, ox + 668u, oy + 16u, 28u /* 'S' */, BA_BRIGHT, BA_BG);

    /* Footer (bottom-right): "ANY KEY: SKIP" */
    for (u32 i = 0u; i < 13u; i++) {
        boot_anim_glyph(px, width, height, ox + 586u + i * 7u, oy + 458u, tbl[321u + i], BA_TEXT, BA_BG);
    }

    /* 80 x 34 Matrix rain + crisp glowing "WonderLantern" centerpiece */
    u32 f = a->frame;
    for (u32 c = 0u; c < BOOT_ANIM_COLS; c++) {
        s32 head = a->col_y[c];
        s32 len = (s32)a->col_len[c];
        u32 gx = ox + 40u + c * 8u;
        u32 seed = a->col_seed[c];
        u32 lit = a->logo_lit[c];
        for (u32 r = 0u; r < BOOT_ANIM_ROWS; r++) {
            u32 gy = oy + 36u + r * 12u;
            u32 in_logo = (lit && r >= 12u && r < 12u + lit) ? boot_anim_logo_hit(tbl, c, r) : 0u;
            s32 dy = head - (s32)r;
            u32 fg = 0u;
            if (in_logo) {
                fg = (((f + c + r) & 3u) == 0u) ? BA_LOGO_GLOW : BA_LOGO_CORE;
            } else if (r >= 11u && r <= 21u) {
                /* Keep gaps between WonderLantern letters dark/dim so every letter reads crisply. */
                if (dy >= 0 && dy <= len && ((c + r) & 1u)) fg = BA_DIM;
            } else if (dy == 0) {
                fg = BA_HEAD;
            } else if (dy > 0 && dy <= 3) {
                fg = BA_BRIGHT;
            } else if (dy > 3 && dy <= 10 && dy <= len) {
                fg = BA_MID;
            } else if (dy > 10 && dy <= len) {
                fg = BA_DIM;
            }
            if (fg) {
                u32 ch = (seed + r * 7u + ((f >> 1) & 31u)) & 31u;
                if (in_logo) {
                    /* Dense, bold characters inside WonderLantern strokes for maximum legibility. */
                    if (ch == 1u || ch == 18u || ch == 29u) ch = 8u;
                }
                boot_anim_glyph(px, width, height, gx, gy, ch, fg, BA_BG);
                if (in_logo) {
                    /* Subtle 1px horizontal boldening makes WonderLantern pop like a glowing neon sign. */
                    boot_anim_glyph_bold(px, width, height, gx, gy, ch, fg);
                }
            }
        }
    }
}

#endif /* BOOT_ANIM */
