#!/usr/bin/env python3
"""Exercise the production B51 date stamp configuration codec."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = r'''
#include <assert.h>
#include <stdint.h>
#include <string.h>
typedef uint32_t u32;
typedef uint8_t u8;
#define IMG_FN
#include "stamp_settings.inc"

static u32 decode(const char *s)
{
    return stamp_settings_decode((const u8 *)s, strlen(s));
}

int main(void)
{
    u8 data[4];
    assert(decode("200") == 2);
    assert(decode("200\r\n") == 2);
    assert(decode("231\n") == (2 | 24 | 32));
    assert(decode("2000") == (2 | STAMP_DISABLED));
    assert(decode("2000\r\n") == (2 | STAMP_DISABLED));
    assert(decode("2001") == 2);
    assert(!decode("000"));
    assert(!decode("241"));
    assert(!decode("2021"));
    assert(!decode("2002"));
    assert(!decode("200\r"));
    assert(!decode("20010"));
    for (u32 format = 1; format <= 5; ++format)
        for (u32 color = 0; color < 4; ++color)
            for (u32 glow = 0; glow < 2; ++glow)
                for (u32 off = 0; off < 2; ++off) {
                    u32 value = format | (color << 3) | (glow << 5) | (off << 6);
                    stamp_settings_encode(value, data);
                    assert(stamp_settings_decode(data, sizeof(data)) == value);
                }
    return 0;
}
'''

with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp)
    (temp / 'check.c').write_text(SOURCE, encoding='ascii')
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror',
                    '-I', str(ROOT / 'src/card_module'), str(temp / 'check.c'),
                    '-o', str(temp / 'check')], check=True)
    subprocess.run([str(temp / 'check')], check=True)
print('PASS: legacy records, disabled state, invalid data and all settings combinations')
