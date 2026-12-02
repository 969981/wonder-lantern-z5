typedef struct { u32 slot, id, callback; } b51_row;

static void b51_set_back(u32 hdr, u32 back)
{
    if (!hdr) return;
    const u32 *h = (const u32 *)hdr;
    for (u32 i = 0; i < (h[5] & 0xFFFFu); ++i) {
        u32 *map = (u32 *)((const u32 *)h[4])[i];
        for (; map[0] != EV_END; map += 4u) {
            if (map[3] != BACK) continue;
            map[1] = back;
            map[2] = 0u;
            map[3] = STAY;
        }
    }
}

static u32 b51_build_page(cm_t *c, u32 *title, u32 first_map, const b51_row *entries,
                          u32 count, u32 back)
{
    const u32 *th = (const u32 *)TEMPLATE_HDR;
    const u32 *layout = (const u32 *)LAYOUTS_2ROW;
    if (count != 2u) {
        layout = 0;
        for (u32 i = 0; i < 8u; ++i) {
            const u32 *candidate = (const u32 *)(th[1] + i * 0x10u);
            if (candidate[0] == count) { layout = candidate; break; }
        }
    }
    if (!layout || layout[0] != count) return 0u;
    u32 *rows = z5_alloc(count * ROW_SIZE, 0);
    u32 *maps = z5_alloc(count * sizeof(u32), 0);
    u32 *h = z5_alloc(7u * sizeof(u32), 0);
    if (!rows || !maps || !h) return 0u;
    for (u32 i = 0; i < count; ++i) {
        u32 *r = rows + i * ROW_WORDS;
        copy_words(r, (const u32 *)SETUP_ROWS + (STOCK_ROWS - 1u) * ROW_WORDS, ROW_WORDS);
        r[0] = entries[i].slot;
        r[4] = ENTRY_FLAGS | (c->hans ? F_UTF16 : F_ASCII);
        r[6] = entries[i].id;
        maps[i] = build_map(first_map, entries[i].callback, STAY);
        if (!maps[i]) return 0u;
    }
    h[0] = th[0]; h[1] = (u32)layout; h[2] = (u32)title; h[3] = (u32)rows;
    h[4] = (u32)maps; h[5] = (count << 16) | count; h[6] = th[6];
    if (back) b51_set_back((u32)h, back);
    return (u32)h;
}

static u32 install_b51_menu(cm_t *c, u32 *title, u32 first_map)
{
    custom_disp_state *s = (custom_disp_state *)c->custom_state;
    if (!s || !c->vui_hdr || !c->touch_hdr || !c->zebra_hdr ||
        !c->focal_hdr || !c->bat_hdr || !c->dg_buf || !A44_LOG(c)[8])
        return 0u;
    /* Copy literals at install time. Static pointer tables contain link-time
     * offsets in this position-independent module and are unavailable at runtime. */
#define B51_TEXT(i, hz, en) \
    copy_u16(s->b51_hz[i], 12u, (const u16 *)hz); copy_str(s->b51_en[i], 24u, en)
    B51_TEXT(B51_PORTRAIT, u"竖拍功能", "Portrait features");
    B51_TEXT(B51_DISPLAY, u"显示功能", "Display features");
    B51_TEXT(B51_FILM, u"胶片功能", "Film features");
    B51_TEXT(B51_DATE, u"胶片日期", "Film date stamp");
    B51_TEXT(B51_ENABLE, u"日期水印", "Date stamp");
    B51_TEXT(B51_FMT_ROW, u"格式", "Format");
    B51_TEXT(B51_CLR_ROW, u"颜色", "Color");
    B51_TEXT(B51_GLOW, u"光晕", "Glow");
    B51_TEXT(B51_FIRST_FORMAT, u"年 月 日", "Year Month Day");
    B51_TEXT(B51_FIRST_FORMAT + 1, u"年 月 日 时:分", "Year Month Day Time");
    B51_TEXT(B51_FIRST_FORMAT + 2, u"月 日 年", "Month Day Year");
    B51_TEXT(B51_FIRST_FORMAT + 3, u"日 月 年", "Day Month Year");
    B51_TEXT(B51_FIRST_FORMAT + 4, u"日 时:分", "Day Time");
    B51_TEXT(B51_FIRST_COLOR, u"橙色", "Orange");
    B51_TEXT(B51_FIRST_COLOR + 1, u"红色", "Red");
    B51_TEXT(B51_FIRST_COLOR + 2, u"黄色", "Yellow");
    B51_TEXT(B51_FIRST_COLOR + 3, u"白色", "White");
#undef B51_TEXT
    copy_str(s->b51_stamp_path, sizeof(s->b51_stamp_path), "A:\\SHUTTER\\Z5STAMP.CFG");
    s->b51_stamp_path[0] = (char)c->date_stamp_drive;

#define B51_ROW(slot, id, fn) {slot, id, img_addr(c, fn)}
#define B51_NEW(key, fn) B51_ROW(B51_FIRST_SLOT + (key), B51_FIRST_ID + (key), fn)
#define B51_CHOICE(i, id, fn) B51_ROW(B51_CHOICE_SLOT + (i), B51_FIRST_ID + (id), fn)
    const b51_row portrait[] = {
        B51_ROW(SLOT_V_ENTRY, ID_V_ENTRY, vui_entry_ok), B51_ROW(SLOT_T_ENTRY, ID_T_ENTRY, touch_entry_ok)
    };
    const b51_row display[] = {
        B51_ROW(SLOT_Z_ENTRY, ID_Z_ENTRY, zebra_entry_ok), B51_ROW(SLOT_F_ENTRY, ID_F_ENTRY, focal_entry_ok),
        B51_ROW(SLOT_B_ENTRY, ID_B_ENTRY, bat_entry_ok)
    };
    const b51_row film[] = {
        B51_ROW(A44_ENTRY_SLOT, A44_ENTRY_ID, a44_entry), B51_NEW(B51_DATE, b51_date)
    };
    const b51_row date[] = {
        B51_NEW(B51_ENABLE, b51_toggle), B51_NEW(B51_FMT_ROW, b51_format),
        B51_NEW(B51_CLR_ROW, b51_color), B51_NEW(B51_GLOW, b51_glow)
    };
    const b51_row formats[] = {
        B51_CHOICE(0u, 8u, b51_format1), B51_CHOICE(1u, 9u, b51_format2),
        B51_CHOICE(2u, 10u, b51_format3), B51_CHOICE(3u, 11u, b51_format4),
        B51_CHOICE(4u, 12u, b51_format5)
    };
    const b51_row colors[] = {
        B51_CHOICE(0u, 13u, b51_color0), B51_CHOICE(1u, 14u, b51_color1),
        B51_CHOICE(2u, 15u, b51_color2), B51_CHOICE(3u, 16u, b51_color3)
    };
    const b51_row root[] = {
        B51_ROW(SLOT_SOUND, ID_SOUND, sound_entry_ok), B51_NEW(B51_PORTRAIT, b51_portrait),
        B51_NEW(B51_DISPLAY, b51_display), B51_NEW(B51_FILM, b51_film),
        B51_ROW(253u, 0x2FD0u, custom_entry_ok)
    };
#undef B51_CHOICE
#undef B51_NEW
#undef B51_ROW
#define B51_BUILD(rows, back) b51_build_page(c, title, first_map, rows, sizeof(rows) / sizeof(*rows), back)
    u32 home = img_addr(c, b51_back_root);
    u32 headers[6];
    headers[B51_PORTRAIT] = B51_BUILD(portrait, home);
    headers[B51_DISPLAY] = B51_BUILD(display, home);
    headers[B51_FILM] = B51_BUILD(film, home);
    headers[B51_DATE] = B51_BUILD(date, img_addr(c, b51_film));
    headers[B51_FORMAT] = B51_BUILD(formats, img_addr(c, b51_date));
    headers[B51_COLOR] = B51_BUILD(colors, img_addr(c, b51_date));
    u32 hub = B51_BUILD(root, 0u);
#undef B51_BUILD
    if (!hub) return 0u;
    for (u32 i = 0; i < 6u; ++i) if (!headers[i]) return 0u;
    copy_words(s->b51_hdr, headers, 6u);
    b51_set_back(c->vui_hdr, img_addr(c, b51_portrait));
    b51_set_back(c->touch_hdr, img_addr(c, b51_portrait));
    b51_set_back(c->zebra_hdr, img_addr(c, b51_display));
    b51_set_back(c->focal_hdr, img_addr(c, b51_display));
    b51_set_back(c->bat_hdr, img_addr(c, b51_display));
    c->hub_hdr = hub;
    c->hub_rows = ((const u32 *)hub)[3];
    c->hub_n = sizeof(root) / sizeof(*root);
    return 1u;
}
