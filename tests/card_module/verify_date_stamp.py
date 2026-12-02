"""Run the actual date-stamp pixel routines as Thumb code on synthetic planes."""

import struct
import subprocess
import tempfile
from pathlib import Path

from unicorn import UC_ARCH_ARM, UC_MODE_THUMB, Uc
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_SP

SOURCE = Path(__file__).resolve().parents[2] / 'src/card_module'
ENTRY = 0x10000
STOP = 0x1F000
ARGS = 0x20000
LUMA = 0x30000
WIDTH, HEIGHT = 700, 480
PITCH = 704
CHROMA = LUMA + 0x60000

HARNESS = r"""
#include <stdint.h>
typedef uint32_t u32;
typedef uint8_t u8;
#define IMG_FN __attribute__((noinline))
#include "date_stamp_pixels.inc"
struct request {
    u32 y, c, width, height, pitch, date, time, orientation, style;
};
__attribute__((section(".entry")))
u32 run(const struct request *r)
{
    stamp_layout_t layout;
    if (!stamp_layout(&layout, r->width, r->height, r->date, r->time,
                      r->orientation, r->style))
        return 0;
    stamp_render((u8 *)r->y, (u8 *)r->c, r->pitch, r->pitch, &layout);
    return 1;
}
"""

CAPTURE_HARNESS = r"""
#include <stdint.h>
typedef uint32_t u32;
typedef uint8_t u8;
#define IMG_FN __attribute__((noinline))
#define RAM_LO 0xC1800000u
#define RAM_HI 0xC8700000u
#define A42_S1 0x100AE75Bu
#define A42_S3 0x100AEAF5u
#define A42_S4 0x100AEC69u
#define A42_S5 0x100AEE01u
#define A42_JPEG_KIND 0x20020u
static u32 a42_short_mmu(void) { return *(volatile u32 *)0x20024u; }
static u32 jpeg_translate(u32 va, u32 write)
{
    if (va == *(volatile u32 *)0x20028u) return 1;
    return va;
}
#include "date_stamp_capture.inc"
__attribute__((section(".entry")))
u32 run(const u32 *r)
{
    stamp_capture(r[0], (const u8 *)r[1], r[2], r[3]);
    return 1;
}
"""


def build(harness):
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        c, elf, binary = (tmp / name for name in ('test.c', 'test.elf', 'test.bin'))
        c.write_text(harness, encoding='ascii')
        link = tmp / 'test.ld'
        link.write_text('SECTIONS { . = 0x10000; .text : { *(.entry) *(.text*) *(.rodata*) } }',
                        encoding='ascii')
        subprocess.run(['arm-none-eabi-gcc', '-mthumb', '-march=armv7-a', '-Os', '-nostdlib',
                        '-ffreestanding', '-Wall', '-Werror', '-Wno-unused-parameter',
                        '-I', str(SOURCE),
                        '-Wl,-e,run', '-T', str(link), str(c), '-o', str(elf)], check=True)
        subprocess.run(['arm-none-eabi-objcopy', '-O', 'binary', str(elf), str(binary)], check=True)
        return binary.read_bytes()


def draw(code, style=2, orientation=0, width=WIDTH, height=HEIGHT, year=2026, month=12,
         day=2, background=10):
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    uc.mem_map(ENTRY, 0x100000)
    uc.mem_write(ENTRY, code)
    luma = bytes([background]) * (PITCH * HEIGHT)
    chroma = bytes([128]) * (PITCH * HEIGHT)
    uc.mem_write(LUMA, luma)
    uc.mem_write(CHROMA, chroma)
    uc.mem_write(ARGS, struct.pack('<9I', LUMA, CHROMA, width, height, PITCH,
                                  year | month << 16 | day << 24, 14 | 5 << 8,
                                  orientation, style))

    def run():
        uc.reg_write(UC_ARM_REG_SP, 0x2FFF0)
        uc.reg_write(UC_ARM_REG_R0, ARGS)
        uc.reg_write(UC_ARM_REG_LR, STOP | 1)
        uc.emu_start(ENTRY | 1, STOP, count=8_000_000)
        assert uc.reg_read(UC_ARM_REG_PC) == STOP, 'instruction limit hit'
        return (uc.reg_read(UC_ARM_REG_R0),
                bytes(uc.mem_read(LUMA, len(luma))),
                bytes(uc.mem_read(CHROMA, len(chroma))))

    result = run()
    assert run() == result, 'drawing twice changed the planes'
    if not result[0]:
        assert result[1:] == (luma, chroma), 'refusal wrote pixels'
    return result


def capture(code, *, style=2, quality=3, call=0x100AEC69, format=1,
            date=2026 | 12 << 16 | 2 << 24, mmu=1, fault=False, overlap=False,
            main=None, preview=None):
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    uc.mem_map(ENTRY, 0x20000)
    uc.mem_write(ENTRY, code)
    info, desc = 0xC1800000, 0x20100
    uc.mem_map(info, 0x3000)
    uc.mem_write(info + 0x261C, struct.pack('<IBBB', date, 14, 5, 0)[:7])
    if main:
        w, h = main
        ys = w
        y, c = 0xF4C7D000, 0xF639F000
    elif preview:
        w, h, ys = preview
        y = 0xCEA00000
        c = (y + ys * h + 4095) & ~4095
    else:
        w, h, ys, y, c = 640, 424, 640, 0xCEA00000, 0xCEA44000
    length = ys * h
    mapped = (length + 4095) & ~4095
    uc.mem_map(y, mapped)
    if not overlap:
        if c & 4095:
            uc.mem_map(c & ~4095, mapped + 4096)
        else:
            uc.mem_map(c, mapped)
    else:
        c = y
    uc.mem_write(y, b'\x10' * length)
    if not overlap:
        uc.mem_write(c, b'\x80' * length)
    raw = bytearray(0x20)
    raw[0] = format
    struct.pack_into('<HH', raw, 2, ys, ys)
    struct.pack_into('<HH', raw, 0xA, w, h)
    struct.pack_into('<II', raw, 0x14, y, c)
    uc.mem_write(desc, bytes(raw))
    uc.mem_write(ARGS, struct.pack('<4I', style, desc, call, info))
    denied_page = (c + (h - 10) * ys) & ~4095
    uc.mem_write(0x20020, struct.pack('<3I', quality, mmu, denied_page if fault else 0))
    uc.reg_write(UC_ARM_REG_SP, 0x2FFF0)
    uc.reg_write(UC_ARM_REG_R0, ARGS)
    uc.reg_write(UC_ARM_REG_LR, STOP | 1)
    uc.emu_start(ENTRY | 1, STOP, count=60_000_000)
    assert uc.reg_read(UC_ARM_REG_PC) == STOP
    return (uc.mem_read(y, length).count(16) != length,
            not overlap and uc.mem_read(c, length).count(128) != length)


def main():
    code = build(HARNESS)
    for style in (0, 6, 0x82):
        assert not draw(code, style)[0]
    for year, month, day in ((1999, 12, 2), (2026, 2, 29), (2026, 4, 31), (2026, 0, 2)):
        assert not draw(code, year=year, month=month, day=day)[0]
    assert draw(code, year=2024, month=2, day=29)[0]
    assert not draw(code, width=80, height=30)[0]
    frames = [draw(code, style)[1] for style in range(1, 6)]
    assert len(set(frames)) == 5
    assert draw(code, 2, background=180) == draw(code, 2 | 32, background=180)
    baseline = None
    for orientation in (0, 1, 2):
        for color in range(4):
            style = 2 | color << 3
            result, y, c = draw(code, style, orientation)
            glow = draw(code, style | 32, orientation)
            assert result == glow[0] == 1
            assert sum(v > 10 for v in glow[1]) > sum(v > 10 for v in y)
            assert any(v != 128 for v in c) == (color != 3)
            xy = [(i % PITCH, i // PITCH) for i, v in enumerate(y) if v != 10]
            assert xy and all(x < WIDTH for x, _ in xy)
            upright = [(x, yy) if orientation == 0 else
                       ((yy, WIDTH - 1 - x) if orientation == 1 else
                        (HEIGHT - 1 - yy, x)) for x, yy in xy]
            uw, uh = (WIDTH, HEIGHT) if orientation == 0 else (HEIGHT, WIDTH)
            assert min(x for x, _ in upright) > uw // 2
            assert min(yy for _, yy in upright) > uh // 2
            left = min(x for x, _ in upright)
            top = min(yy for _, yy in upright)
            normalized = {(x - left, yy - top) for x, yy in upright}
            if baseline is None:
                baseline = normalized
            assert normalized == baseline
            assert all(c[row * PITCH + WIDTH:(row + 1) * PITCH] == bytes([128]) * 4
                       for row in range(HEIGHT))
    print('PASS: 5 formats, 4 colors, 3 orientations, glow, repeated drawing and refusal')
    gate = build(CAPTURE_HARNESS)
    assert capture(gate) == (True, True)
    assert capture(gate, quality=0, call=0x100AEE01, preview=(1620, 1080, 1664)) == (True, True)
    assert capture(gate, call=0x100AEE01, preview=(1440, 1080, 1472)) == (True, True)
    assert capture(gate, call=0x100AEE01, preview=(1350, 1080, 1360)) == (True, True)
    assert capture(gate, call=0x100AEE01, preview=(1620, 696, 1664)) == (True, True)
    assert capture(gate, call=0x100AEC69, preview=(640, 272, 640)) == (True, True)
    assert capture(gate, call=0x100AEE01, preview=(1620, 540, 1664)) == (True, True)
    assert capture(gate, main=(3008, 1000), call=0x100AE75B, quality=0) == (True, True)
    assert capture(gate, main=(3008, 1288), call=0x100AE75B, quality=0) == (True, True)
    assert capture(gate, main=(6016, 4016), call=0x100AE75B, style=2 | 32) == (True, True)
    for case in (dict(style=0), dict(quality=1), dict(call=0x100AE8B9),
                 dict(format=2), dict(date=0), dict(mmu=0), dict(fault=True), dict(overlap=True)):
        assert capture(gate, **case) == (False, False), case
    print('PASS: JPEG and RAW+JPEG main+preview (3:2/4:3/5:4/2.33:1/3:1), descriptor/MMU rejection')


if __name__ == '__main__':
    main()
