#include "stamp_settings.inc"

enum { B51_PORTRAIT, B51_DISPLAY, B51_FILM, B51_DATE, B51_FORMAT, B51_COLOR };
enum { B51_ENABLE = 4, B51_FMT_ROW, B51_CLR_ROW, B51_GLOW, B51_FIRST_FORMAT, B51_FIRST_COLOR = 13 };
#define B51_FIRST_SLOT 287u
#define B51_CHOICE_SLOT 295u
#define B51_FIRST_ID   0x2FA0u
#define B51_OPEN_NEW   0x101u  /* proven create-new flag; does not truncate an existing file */

IMG_FN static u32 b51_read_stamp(const char *path)
{
    u32 file[16], length = 0u, value = 0u;
    u8 data[6];
    zero_words(file, 16u);
    FW(bind_fn, FW_BIND)(file, path);
    if ((u32)FW(open_fn, FW_OPEN)(file, 0u, 0u) != FS_OPEN_OK) return 0u;
    if (FW(seek_fn, FW_SEEK)(file[2], 0u, 2u, &length) == 1 &&
        length >= 3u && length <= sizeof(data) &&
        FW(readat_fn, FW_READAT)(file, data, 0u, length) == 1)
        value = stamp_settings_decode(data, length);
    FW(close_fn, FW_CLOSE)(file);
    return value;
}

IMG_FN static u32 b51_save_stamp(const char *path, u32 value)
{
    u32 file[16], length = 0u, position = ~0u, written = 0u;
    u8 data[6];
    stamp_settings_encode(value, data);
    data[4] = '\r'; data[5] = '\n';
    zero_words(file, 16u);
    FW(bind_fn, FW_BIND)(file, path);
    if ((u32)FW(open_fn, FW_OPEN)(file, FS_WRITE_EXISTING, 0u) != FS_OPEN_OK) {
        zero_words(file, 16u);
        FW(bind_fn, FW_BIND)(file, path);
        if ((u32)FW(open_fn, FW_OPEN)(file, B51_OPEN_NEW, 0u) != FS_OPEN_OK) return 0u;
    }
    if (FW(seek_fn, FW_SEEK)(file[2], 0u, 2u, &length) == 1 && length <= sizeof(data) &&
        FW(seek_fn, FW_SEEK)(file[2], 0u, 0u, &position) == 1 && !position)
        FW(write_fn, FW_WRITE)(file[2], data, sizeof(data), &written);
    FW(close_fn, FW_CLOSE)(file);
    return written == sizeof(data) && b51_read_stamp(path) == value;
}

IMG_FN static void b51_label(cm_t *c, const custom_disp_state *s, u32 slot,
                            u32 key, u32 value, u32 show_error)
{
    u32 n = 0;
    if (c->hans) {
        u16 out[25];
        const u16 *p = s->b51_hz[key];
        while (*p) out[n++] = *p++;
        if (value) {
            out[n++] = 0xFF1Au;
            p = value == 1u ? c->hz_on : value == 2u ? c->hz_off : s->b51_hz[value - 3u];
            while (*p) out[n++] = *p++;
        }
        if (show_error) out[n++] = '!';
        out[n] = 0u;
        FW(set_fn, UTF16_SET)(out, slot, HANS_STYLE);
        *(volatile u8 *)RUNTIME_STYLE = HANS_FONT;
    } else {
        char out[51];
        const char *p = s->b51_en[key];
        while (*p) out[n++] = *p++;
        if (value) {
            out[n++] = ':'; out[n++] = ' ';
            p = value == 1u ? c->en_on : value == 2u ? c->en_off : s->b51_en[value - 3u];
            while (*p) out[n++] = *p++;
        }
        if (show_error) out[n++] = '!';
        out[n] = 0;
        FW(set_fn, ASCII_SET)(out, slot, 0u);
    }
}

IMG_FN static void b51_labels(cm_t *c)
{
    custom_disp_state *s = (custom_disp_state *)c->custom_state;
    if (!s || !s->b51_hdr[B51_DATE]) return;
    for (u32 i = 0; i < 6u; ++i) a44_kind(c, s->b51_hdr[i]);
    const u32 switches[] = {c->vui_hdr, c->touch_hdr, c->zebra_hdr, c->focal_hdr, c->bat_hdr};
    for (u32 i = 0; i < sizeof(switches) / sizeof(*switches); ++i) a44_kind(c, switches[i]);
    if (c->hans) {
        FW(set_fn, UTF16_SET)(c->hz_on, SLOT_Z_ON, HANS_STYLE);
        FW(set_fn, UTF16_SET)(c->hz_off, SLOT_Z_OFF, HANS_STYLE);
    } else {
        FW(set_fn, ASCII_SET)(c->en_on, SLOT_Z_ON, 0u);
        FW(set_fn, ASCII_SET)(c->en_off, SLOT_Z_OFF, 0u);
    }
    for (u32 i = 0; i < 4u; ++i) b51_label(c, s, B51_FIRST_SLOT + i, i, 0u, 0u);
    u32 style = c->date_stamp_style;
    b51_label(c, s, B51_FIRST_SLOT + B51_ENABLE, B51_ENABLE, (style & STAMP_DISABLED) ? 2u : 1u,
              s->b51_save_error);
    b51_label(c, s, B51_FIRST_SLOT + B51_FMT_ROW, B51_FMT_ROW, 2u + B51_FIRST_FORMAT + (style & 7u), 0u);
    b51_label(c, s, B51_FIRST_SLOT + B51_CLR_ROW, B51_CLR_ROW, 3u + B51_FIRST_COLOR + ((style >> 3) & 3u), 0u);
    b51_label(c, s, B51_FIRST_SLOT + B51_GLOW, B51_GLOW, (style & 32u) ? 1u : 2u, 0u);
}

IMG_FN static void b51_open(cm_t *c, u32 page)
{
    custom_disp_state *s = (custom_disp_state *)c->custom_state;
    if (!s || !s->b51_hdr[page]) { hub_open(c); return; }
    b51_labels(c);
    if (page >= B51_FORMAT) {
        u32 format = page == B51_FORMAT;
        for (u32 i = 0; i < (format ? 5u : 4u); ++i)
            b51_label(c, s, B51_CHOICE_SLOT + i, (format ? B51_FIRST_FORMAT : B51_FIRST_COLOR) + i, 0u, 0u);
    }
    u32 title = page == B51_FORMAT ? B51_FMT_ROW : page == B51_COLOR ? B51_CLR_ROW : page;
    b51_label(c, s, SLOT_TITLE_V, title, 0u, 0u);
    c->title_slot = SLOT_TITLE_V;
    ((volatile u32 *)PAGE0)[10] = s->b51_hdr[page];
    FW(page_fn, OPEN_PAGE)(2u, OWN_INDEX);
}

IMG_FN static void b51_change_stamp(cm_t *c, u32 style)
{
    custom_disp_state *s = (custom_disp_state *)c->custom_state;
    if (!s || !s->b51_hdr[B51_DATE]) return;
    s->b51_save_error = style != c->date_stamp_style && !b51_save_stamp(s->b51_stamp_path, style);
    if (!s->b51_save_error) c->date_stamp_style = (u8)style;
    b51_open(c, B51_DATE);
}

#define B51_ENTRY(name, page) \
    IMG_FN static u32 name(u32 a, u32 b, u32 d, u32 e) { \
        (void)a; (void)b; (void)d; (void)e; cm_t *c = cm_get(); \
        if (c) b51_open(c, page); \
        return 0u; \
    }
B51_ENTRY(b51_portrait, B51_PORTRAIT)
B51_ENTRY(b51_display, B51_DISPLAY)
B51_ENTRY(b51_film, B51_FILM)
B51_ENTRY(b51_date, B51_DATE)
B51_ENTRY(b51_format, B51_FORMAT)
B51_ENTRY(b51_color, B51_COLOR)
#undef B51_ENTRY

IMG_FN static u32 b51_back_root(u32 a, u32 b, u32 d, u32 e)
{
    (void)a; (void)b; (void)d; (void)e; cm_t *c = cm_get();
    if (c) hub_open(c);
    return 0u;
}

#define B51_SETTING(name, expression) \
    IMG_FN static u32 name(u32 a, u32 b, u32 d, u32 e) { \
        (void)a; (void)b; (void)d; (void)e; cm_t *c = cm_get(); \
        if (c) b51_change_stamp(c, (expression)); \
        return 0u; \
    }
B51_SETTING(b51_toggle, c->date_stamp_style ^ STAMP_DISABLED)
B51_SETTING(b51_glow, c->date_stamp_style ^ 32u)
B51_SETTING(b51_format1, (c->date_stamp_style & ~7u) | 1u)
B51_SETTING(b51_format2, (c->date_stamp_style & ~7u) | 2u)
B51_SETTING(b51_format3, (c->date_stamp_style & ~7u) | 3u)
B51_SETTING(b51_format4, (c->date_stamp_style & ~7u) | 4u)
B51_SETTING(b51_format5, (c->date_stamp_style & ~7u) | 5u)
B51_SETTING(b51_color0, c->date_stamp_style & ~24u)
B51_SETTING(b51_color1, (c->date_stamp_style & ~24u) | 8u)
B51_SETTING(b51_color2, (c->date_stamp_style & ~24u) | 16u)
B51_SETTING(b51_color3, (c->date_stamp_style & ~24u) | 24u)
#undef B51_SETTING
