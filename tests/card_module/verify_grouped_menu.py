#!/usr/bin/env python3
"""Run the production B51 pages and date callbacks with UI/card services mocked."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
CODE = r'''
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
typedef uintptr_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
#define IMG_FN
#define ROW_WORDS 7u
#define ROW_SIZE (ROW_WORDS*sizeof(u32))
#define F_UTF16 2u
#define F_ASCII 4u
#define ENTRY_FLAGS 1u
#define STOCK_ROWS 1u
#define OWN_INDEX 0u
#define SLOT_TITLE_V 238u
#define HANS_STYLE 114u
#define HANS_FONT 2u
#define BACK 2u
#define STAY 3u
#define EV_END 255u
#define FS_OPEN_OK 1u
#define FS_WRITE_EXISTING 10u
#define SLOT_SOUND 251u
#define SLOT_Z_ON 240u
#define SLOT_Z_OFF 241u
#define SLOT_V_ENTRY 245u
#define SLOT_T_ENTRY 252u
#define SLOT_Z_ENTRY 242u
#define SLOT_F_ENTRY 237u
#define SLOT_B_ENTRY 236u
#define A44_ENTRY_SLOT 271u
#define ID_SOUND 1u
#define ID_V_ENTRY 2u
#define ID_T_ENTRY 3u
#define ID_Z_ENTRY 4u
#define ID_F_ENTRY 5u
#define ID_B_ENTRY 6u
#define A44_ENTRY_ID 7u

static u32 template[7], layouts[32], stock_rows[7], page0[11], font, two[4]={2}, film_log[16];
#define TEMPLATE_HDR ((u32)template)
#define SETUP_ROWS ((u32)stock_rows)
#define PAGE0 ((u32)page0)
#define LAYOUTS_2ROW ((u32)two)
#define RUNTIME_STYLE ((u32)&font)
#define A44_LOG(c) film_log

typedef struct {
    u32 b51_hdr[6], b51_save_error;
    u16 b51_hz[17][12];
    char b51_en[17][24], b51_stamp_path[24];
} custom_disp_state;
typedef struct {
    u32 custom_state, vui_hdr, touch_hdr, zebra_hdr, focal_hdr, bat_hdr, dg_buf;
    u32 hub_hdr, hub_rows, hub_n, title_slot, hans;
    u8 date_stamp_style, date_stamp_drive;
    u16 hz_on[2], hz_off[2];
    char en_on[4], en_off[4];
} cm_t;
static custom_disp_state state;
static cm_t camera;
static cm_t *cm_get(void) { return &camera; }
static void *z5_alloc(u32 n, u32 ignored) { (void)ignored; return calloc(1,n); }
static void zero_words(u32 *p, u32 n) { memset(p,0,n*sizeof(*p)); }
static void copy_words(u32 *p,const u32 *q,u32 n) { memcpy(p,q,n*sizeof(*p)); }
static void copy_str(char *p,u32 n,const char *q) { assert(strlen(q)<n); strcpy(p,q); }
static void copy_u16(u16 *p,u32 n,const u16 *q) {
    for(u32 i=0;i<n;++i) { p[i]=q[i]; if(!q[i]) return; }
    abort();
}
static u32 img_addr(cm_t *c, u32 (*fn)(u32,u32,u32,u32)) { (void)c; return (u32)fn; }
static u32 build_map(u32 ignored, u32 callback, u32 mode) {
    (void)ignored;
    u32 *m=calloc(12,sizeof(*m));
    m[0]=1; m[1]=callback; m[3]=mode;
    m[4]=2; m[7]=BACK; m[8]=EV_END;
    return (u32)m;
}
static u16 hz[300][25];
static char en[300][51];
static void utf(const u16 *t,u32 slot,u32 style) { (void)style; assert(slot<300); copy_u16(hz[slot],25,t); }
static void ascii(const char *t,u32 slot,u32 style) { (void)style; assert(slot<300); copy_str(en[slot],51,t); }
static void open_page(u32 kind,u32 id) { assert(kind==2&&id==0); }
static void hub_open(cm_t *c) { page0[10]=c->hub_hdr; }
static void a44_kind(cm_t *c,u32 header) {
    if(!header) return;
    u32 *h=(u32 *)header, *rows=(u32 *)h[3];
    for(u32 i=0;i<(h[5]&0xffff);++i) rows[i*7+4]=c->hans?F_UTF16:F_ASCII;
}

static u8 disk[8];
static u32 size, exists, writes, refuse_seek, refuse_open;
static void bind(u32 *file,const char *path) { assert(!strcmp(path,"A:\\SHUTTER\\Z5STAMP.CFG")); file[2]=1; }
static u32 open_file(u32 *file,u32 mode,u32 unused) {
    (void)file; (void)unused;
    if(refuse_open) return 0;
    if(mode==0x101 && !exists) { exists=1; return 1; }
    return mode!=0x101 && exists;
}
static void close_file(u32 *file) { (void)file; }
static u32 seek(u32 handle,u32 by,u32 mode,u32 *at) {
    assert(handle==1&&by==0);
    if(refuse_seek) return 0;
    *at=mode==2?size:0; return 1;
}
static u32 read_at(u32 *file, u8 *out,u32 offset,u32 length) {
    assert(file[2]==1&&offset==0&&length==size);
    memcpy(out,disk,length); return 1;
}
static void write_data(u32 handle,const u8 *data,u32 length,u32 *written) {
    assert(handle==1&&length<=sizeof(disk)); memcpy(disk,data,length); size=length; *written=length; ++writes;
}
#define FW(type,name) name
#define FW_BIND bind
#define FW_OPEN open_file
#define FW_CLOSE close_file
#define FW_SEEK seek
#define FW_READAT read_at
#define FW_WRITE write_data
#define UTF16_SET utf
#define ASCII_SET ascii
#define OPEN_PAGE open_page

#define LEAF(name, field) static u32 name(u32 a,u32 b,u32 c,u32 d) { \
    (void)a;(void)b;(void)c;(void)d; page0[10]=(field); return 0; }
LEAF(sound_entry_ok,0)
LEAF(custom_entry_ok,0)
LEAF(vui_entry_ok,camera.vui_hdr)
LEAF(touch_entry_ok,camera.touch_hdr)
LEAF(zebra_entry_ok,camera.zebra_hdr)
LEAF(focal_entry_ok,camera.focal_hdr)
LEAF(bat_entry_ok,camera.bat_hdr)
LEAF(a44_entry,film_log[8])
#include "b51_menu.inc"
#include "b51_menu_install.inc"

static void run(u32 row, u32 back)
{
    u32 *h=(u32 *)page0[10];
    assert(row<(h[5]&0xffff));
    u32 *map=(u32 *)((u32 *)h[4])[row];
    u32 (*fn)(u32,u32,u32,u32)=(void *)map[back?5:1];
    assert(fn);
    fn(0,0,0,0);
}

int main(void)
{
    template[1]=(u32)layouts; layouts[0]=3; layouts[2]=4; layouts[4]=5;
    camera.custom_state=(u32)&state; camera.hans=1; camera.dg_buf=1;
    camera.date_stamp_style=2|STAMP_DISABLED; camera.date_stamp_drive='A';
    camera.hz_on[0]=0x5f00; camera.hz_off[0]=0x5173;
    strcpy(camera.en_on,"On"); strcpy(camera.en_off,"Off");
    b51_row leaf_rows[2]={{1,1,0},{2,2,0}};
    camera.vui_hdr=b51_build_page(&camera,template,0,leaf_rows,2,0);
    camera.touch_hdr=b51_build_page(&camera,template,0,leaf_rows,2,0);
    camera.zebra_hdr=b51_build_page(&camera,template,0,leaf_rows,2,0);
    camera.focal_hdr=b51_build_page(&camera,template,0,leaf_rows,2,0);
    camera.bat_hdr=b51_build_page(&camera,template,0,leaf_rows,2,0);
    film_log[8]=b51_build_page(&camera,template,0,leaf_rows,2,0);
    assert(install_b51_menu(&camera,template,0));
    b51_labels(&camera);
    assert(!memcmp(hz[287],u"竖拍功能",sizeof(u"竖拍功能")));
    hub_open(&camera);
    assert(camera.hub_n==5);
    run(1,0); assert(page0[10]==state.b51_hdr[B51_PORTRAIT]);
    run(1,0); assert(page0[10]==camera.touch_hdr);
    run(0,1); assert(page0[10]==state.b51_hdr[B51_PORTRAIT]);
    run(1,1); assert(page0[10]==camera.hub_hdr);
    run(2,0); run(2,0); assert(page0[10]==camera.bat_hdr);
    run(1,1); assert(page0[10]==state.b51_hdr[B51_DISPLAY]);
    run(2,1); assert(page0[10]==camera.hub_hdr);
    run(3,0); run(0,0); assert(page0[10]==film_log[8]); b51_film(0,0,0,0);
    run(1,0); assert(page0[10]==state.b51_hdr[B51_DATE]);
    run(0,0); assert(camera.date_stamp_style==2&&exists&&writes==1);
    run(1,0); run(4,0); assert(camera.date_stamp_style==5);
    run(2,0); run(2,0); assert(camera.date_stamp_style==21);
    run(3,0); assert(camera.date_stamp_style==53);
    run(0,0); assert(camera.date_stamp_style==(53|STAMP_DISABLED));
    assert(b51_read_stamp("A:\\SHUTTER\\Z5STAMP.CFG")==camera.date_stamp_style);
    refuse_seek=1; run(0,0);
    assert(state.b51_save_error&&camera.date_stamp_style==(53|STAMP_DISABLED)&&writes==5);
    refuse_seek=0; run(0,0);
    assert(!state.b51_save_error&&camera.date_stamp_style==53);
    camera.hans=0;
    b51_date(0,0,0,0);
    assert(!strcmp(en[292],"Format: Day Time"));
    assert(!strcmp(en[293],"Color: Yellow"));
    assert(!strcmp(en[SLOT_Z_ON],"On")&&!strcmp(en[SLOT_Z_OFF],"Off"));
    run(2,0); assert(!strcmp(en[295],"Orange")); run(0,1);
    run(1,0); assert(!strcmp(en[299],"Day Time")); run(0,1);
    run(0,1); assert(page0[10]==state.b51_hdr[B51_FILM]);
    run(0,1); assert(page0[10]==camera.hub_hdr);
    return 0;
}
'''

with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp)
    (temp / 'menu.c').write_text(CODE, encoding='utf-8')
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-fsanitize=undefined,bounds',
                    '-I', str(ROOT / 'src/card_module'), str(temp / 'menu.c'),
                    '-o', str(temp / 'menu')], check=True)
    subprocess.run([str(temp / 'menu')], check=True)
print('PASS: grouped pages, Back routing, bilingual labels, date choices, persistence and write refusal')
