/* JPEG date stamp rasterizer. Coordinates are in the EXIF-upright image. */
typedef struct {
    u32 width, height, orientation, style, scale, count;
    int left, top;
    u8 text[15];
} stamp_layout_t;

typedef struct {
    int x0, y0, x1, y1;
} stamp_rect_t;

IMG_FN static void stamp_two(u8 *text, u32 value)
{
    text[0] = '0' + value / 10u;
    text[1] = '0' + value % 10u;
}

IMG_FN static u32 stamp_layout(stamp_layout_t *p, u32 w, u32 h, u32 date, u32 time,
                               u32 orientation, u32 style)
{
    u32 format = style & 7u, year = date & 65535u, month = (date >> 16) & 255u;
    u32 day = date >> 24, hour = time & 255u, minute = (time >> 8) & 255u;
    if (!format || format > 5u || style >> 6 || year < 2000u || year > 2099u ||
        !month || month > 12u || !day || hour > 23u || minute > 59u ||
        (time >> 16) > 59u || w < 16u || h < 16u || w > 8192u || h > 8192u)
        return 0u;
    u32 days = month == 2u ? 28u + ((year & 3u) == 0u) :
        30u + ((0xAD5u >> (month - 1u)) & 1u);
    if (day > days) return 0u;

    u8 *out = p->text;
    if (format < 3u) {
        out[0] = '\'';
        stamp_two(out + 1, year - 2000u);
        out[3] = ' ';
        stamp_two(out + 4, month);
        out[6] = ' ';
        stamp_two(out + 7, day);
        out += 9;
    } else if (format < 5u) {
        stamp_two(out, format == 3u ? month : day);
        out[2] = ' ';
        stamp_two(out + 3, format == 3u ? day : month);
        out[5] = ' ';
        out[6] = '\'';
        stamp_two(out + 7, year - 2000u);
        out += 9;
    } else {
        stamp_two(out, day);
        out += 2;
    }
    if (format == 2u || format == 5u) {
        out[0] = ' ';
        stamp_two(out + 1, hour);
        out[3] = ':';
        stamp_two(out + 4, minute);
        out += 6;
    }

    if (orientation > 2u) orientation = 0u; /* stock EXIF fallback */
    u32 uw = orientation ? h : w, uh = orientation ? w : h;
    u32 scale = (w + 699u) / 700u;
    u32 margin = 5u * scale, text_w = (u32)(out - p->text) * 14u * scale;
    if (text_w + 2u * margin > uw || 14u * scale + 2u * margin > uh)
        return 0u;
    p->width = w; p->height = h; p->orientation = orientation;
    p->style = style; p->scale = scale; p->count = (u32)(out - p->text);
    p->left = (int)(uw - text_w - margin);
    p->top = (int)(uh - 14u * scale - margin);
    return 1u;
}

IMG_FN static void stamp_raw_rect(stamp_rect_t *r, const stamp_layout_t *p,
                                  int left, int right)
{
    int pad = 2 * (int)p->scale, top = p->top - pad;
    int bottom = p->top + 14 * (int)p->scale + pad;
    if (p->orientation == 1u) {
        r->x0 = (int)p->width - bottom; r->x1 = (int)p->width - top;
        r->y0 = left; r->y1 = right;
    } else if (p->orientation == 2u) {
        r->x0 = top; r->x1 = bottom;
        r->y0 = (int)p->height - right; r->y1 = (int)p->height - left;
    } else {
        r->x0 = left; r->x1 = right;
        r->y0 = top; r->y1 = bottom;
    }
    r->x0 &= ~1;
    r->x1 = (r->x1 + 1) & ~1; /* complete 4:2:2 pairs */
}

static inline __attribute__((always_inline)) int stamp_segment(int x, int y, int len,
                                                                int scale, int pad)
{
    if (y < -pad || y >= 2 * scale + pad) return 0;
    int bevel = y < scale ? scale - 1 - y : y - scale;
    return x >= bevel - 2 * pad && x < len - bevel + 2 * pad;
}

IMG_FN static u32 stamp_ink(u32 mask, int x, int y, int s, int pad)
{
    x -= (14 * s - y) >> 3; /* lean right at the top */
    if (y < -pad || y >= 14*s + pad || x < -pad || x >= 9*s + pad) return 0u;
    if (mask == 128u) return x >= 4*s - pad && x < 6*s + pad && y >= -pad && y < 4*s + pad;
    if (mask == 256u) return x >= 4*s - pad && x < 6*s + pad &&
        ((y >= 4*s - pad && y < 6*s + pad) || (y >= 8*s - pad && y < 10*s + pad));
    if ((mask & 1u) && stamp_segment(x, y, 9*s, s, pad)) return 1u;
    if ((mask & 64u) && stamp_segment(x, y - 6*s, 9*s, s, pad)) return 1u;
    if ((mask & 8u) && stamp_segment(x, y - 12*s, 9*s, s, pad)) return 1u;
    if (y < 7*s + pad &&
        (((mask & 2u) && stamp_segment(y - s, x - 7*s, 6*s, s, pad)) ||
         ((mask & 32u) && stamp_segment(y - s, x, 6*s, s, pad))))
        return 1u;
    return y >= 7*s - 2*pad &&
           (((mask & 4u) && stamp_segment(y - 7*s, x - 7*s, 6*s, s, pad)) ||
            ((mask & 16u) && stamp_segment(y - 7*s, x, 6*s, s, pad)));
}

IMG_FN static u32 stamp_pixel(volatile u8 *out, u32 mask, int x, int y,
                              const stamp_layout_t *p, u32 ink)
{
    int s = (int)p->scale;
    if (stamp_ink(mask, x, y, s, 0)) {
        *out = (u8)ink;
        return 2u;
    }
    if ((p->style & 32u) && stamp_ink(mask, x, y, s, s)) {
        u32 halo = stamp_ink(mask, x, y, s, (s + 1) / 2) ? ink * 2u / 5u : ink / 5u;
        if (*out < halo) {
            *out = (u8)halo;
            return 1u;
        }
    }
    return 0u;
}

IMG_FN static void stamp_render(volatile u8 *luma, volatile u8 *chroma, u32 ys, u32 cs,
                                const stamp_layout_t *p)
{
    /* Full-range Y, Cb, Cr. These are immediates in the retained image. */
    u32 color = (p->style >> 3) & 3u;
    u32 ycc = color == 0u ? 0xCC34ACu : color == 1u ? 0xE46463u :
              color == 2u ? 0xA51CCDu : 0x8080F2u;
    for (u32 i = 0; i < p->count; ++i) {
        u32 c = p->text[i] - '0', mask;
        if (c < 8u) mask = (0x077D6D664F5B063FULL >> (c * 8u)) & 255u;
        else if (c < 10u) mask = c == 8u ? 127u : 111u;
        else if (p->text[i] == '\'') mask = 128u;
        else if (p->text[i] == ':') mask = 256u;
        else continue;
        int left = p->left + (int)(i * 14u * p->scale);
        int pad = (int)p->scale;
        stamp_rect_t r;
        stamp_raw_rect(&r, p, left - pad, left + 13 * pad);
        for (int y = r.y0; y < r.y1; ++y) {
            volatile u8 *l = luma + (u32)y * ys;
            volatile u8 *ch = chroma + (u32)y * cs;
            for (int x = r.x0; x < r.x1; x += 2) {
                int u, v, du = 0, dv = 0;
                if (p->orientation == 1u) {
                    u = y - left; v = (int)p->width - 1 - x - p->top; dv = -1;
                } else if (p->orientation == 2u) {
                    u = (int)p->height - 1 - y - left; v = x - p->top; dv = 1;
                } else {
                    u = x - left; v = y - p->top; du = 1;
                }
                u32 a = stamp_pixel(l + x, mask, u, v, p, ycc & 255u);
                u32 b = stamp_pixel(l + x + 1, mask, u + du, v + dv, p, ycc & 255u);
                u32 coverage = a > b ? a : b;
                if (coverage) {
                    int cb = (ycc >> 8) & 255u, cr = ycc >> 16;
                    ch[x] = (u8)(coverage == 2u ? cb : (cb + 256) / 3);
                    ch[x + 1] = (u8)(coverage == 2u ? cr : (cr + 256) / 3);
                }
            }
        }
    }
}
