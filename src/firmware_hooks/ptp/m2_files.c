/* PTP direct link M2: stateless file operations on the SD card (slot 1, drive A:), Z5 C 1.50 MAIN append.
 *
 * Linked into the firmware append next to m2_ptp.S; each function is the first callback of its operation record and
 * does the whole transaction (respond, then return 0), like the M1 read operations. Nothing is kept between calls:
 * the host tracks progress and every step is checked by sizes and CRC-32, so no RAM of our own is needed.
 *
 *   0x9FF2 TmpCreate()                      create / truncate A:\Z5PTP.TMP
 *   0x9FF3 TmpAppend(offset)     data-out   append the data phase; refused unless the temp size == offset
 *                                           response param: new temp size
 *   0x9FF4 FileCrc(t, off, len, prev)       CRC-32 (zlib, chained by prev) of [off, off+len) of target t (len <= 8 MiB)
 *                                           response params: crc, file size
 *   0x9FF5 Install(t, size, crc)            temp must be exactly `size` bytes with CRC-32 `crc` (size <= 4 MiB);
 *                                           then delete target t and rename the temp to it. Targets 1 and 2 only.
 *   0x9FF6 TmpDelete()                      delete the temp file
 *   0x9FF7 FileRead(t, off, len) data-in    read up to 0x40000 bytes; response params: file size
 *
 * Targets: 1 A:\Z5APP.BIN, 2 A:\SAPP.BIN, 0x11..0x24 A:\Z5LOG\DIAG01..20.BIN (read only), 0xFF the temp file.
 * Responses: 0x2001 OK; 0x201D invalid parameter / precondition (param 1 = reason, see R_*); 0x2002 file service
 * failure (param 1 = reason, param 2 = raw result); 0x2007 data phase incomplete (FileRead).
 * Firmware functions: research/ptp/m0-z5-ptp-addresses-2026-11-29.md and the release module (camera-proven FS calls).
 * camera_verified: false. */
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;

#define F(t, a) ((t)((a) | 1u))
#define GETBUF   F(u8 *(*)(void), 0x10448FB4u)
#define RXCONT   F(u32 *(*)(void), 0x10448FFEu)                 /* received container: [0] = length incl. 12 */
#define SEND     F(int (*)(void *, void *, u32, u32), 0x104491D4u)
#define RESPOND  F(void (*)(void *, u32, u32, const u32 *, u32), 0x1044912Eu)
#define CLEAN    F(void (*)(void *, u32), 0x10213816u)
#define BIND     F(int (*)(void *, const char *), 0x1033A82Au)
#define OPEN     F(int (*)(void *, u32, u32), 0x1033A82Eu)
#define CLOSE    F(int (*)(void *), 0x1033A8BAu)
#define READAT   F(int (*)(void *, void *, u32, u32), 0x1020B0DEu)
#define WRITE    F(int (*)(u32, const void *, u32, u32 *), 0x102CB162u)
#define SEEK     F(int (*)(u32, u32, u32, u32 *), 0x102CB190u)
#define DELETE   F(u32 (*)(const char *), 0x1033A9ECu)
#define RENAME   F(u32 (*)(const char *, const char *), 0x1033AA82u)

#define FS_OK        0x043A0080u
#define OPEN_CREATE  0x301u   /* create or truncate (stock 0x1020D042; Z30). The SDK's 0x30A does not create:
                                 B44 on camera returned 0x043A0084 for a new file. 0x101 = create new,
                                 0x0A = open existing for append (stock 0x1033F2F8 chooses by existence). */
#define OPEN_APPEND  0x0Au
#define OPEN_READ    0x000u
#define FS_CHUNK     512u
#define READ_MAX     0x40000u
#define CRC_MAX      0x800000u
#define INSTALL_MAX  0x400000u

#define OK          0x2001u
#define GENERAL     0x2002u
#define INCOMPLETE  0x2007u
#define INVALID     0x201Du

/* reasons (response param 1) */
#define R_PARAMS     1u   /* parameter count */
#define R_TARGET     2u   /* target not allowed for this operation */
#define R_OPEN       3u
#define R_SEEK       4u
#define R_OFFSET     5u   /* TmpAppend offset != temp size (param 2 = temp size) */
#define R_WRITE      6u
#define R_READ       7u
#define R_RANGE      8u   /* offset / length outside the file or above the limit */
#define R_SIZE       9u   /* Install: temp size != size (param 2 = temp size) */
#define R_CRC       10u   /* Install: CRC differs (param 2 = temp CRC) */
#define R_RENAME    11u
#define R_DELETE    12u

extern const u32 crc_table[256];

static const char P_TMP[] = "A:\\Z5PTP.TMP";
static const char P_APP[] = "A:\\Z5APP.BIN";
static const char P_SAPP[] = "A:\\SAPP.BIN";
static const char P_DIAG[] = "A:\\Z5LOG\\DIAG00.BIN";

typedef struct { u32 w[16]; } fobj_t;   /* 0x40-byte file object; handle at +8 */
typedef struct { char s[24]; } path_t;

static void zero(fobj_t *f)
{
    for (u32 i = 0; i < 16u; i++) ((volatile u32 *)f->w)[i] = 0u;
}

static u32 nparams(const u8 *req)
{
    u32 len = *(const u32 *)req;
    return len >= 12u ? (len - 12u) >> 2 : 0u;
}

static u32 param(const u8 *req, u32 i)
{
    return ((const u32 *)(req + 12))[i];
}

static void respond(void *req, u32 code, u32 a, u32 b, u32 n, u32 flag)
{
    u32 p[2];
    p[0] = a;
    p[1] = b;
    RESPOND(req, code, n, p, flag);
}

/* Path of target t, or 0. `write` limits the choice to installable targets. */
static const char *target(u32 t, path_t *buf, int write)
{
    if (t == 1u) return P_APP;
    if (t == 2u) return P_SAPP;
    if (write) return 0;
    if (t == 0xFFu) return P_TMP;
    if (t >= 0x11u && t <= 0x24u) {
        u32 n = t - 0x10u, i = 0;
        for (; P_DIAG[i]; i++) buf->s[i] = P_DIAG[i];
        buf->s[i] = 0;
        buf->s[13] = (char)('0' + n / 10u);
        buf->s[14] = (char)('0' + n % 10u);
        return buf->s;
    }
    return 0;
}

static u32 fopen_path(fobj_t *f, const char *path, u32 mode)
{
    zero(f);
    BIND(f, path);
    return (u32)OPEN(f, mode, 0u);
}

/* File size of an open file object (seek to end); 0xFFFFFFFF on failure. */
static u32 fsize(fobj_t *f)
{
    u32 len = 0u;
    return SEEK(f->w[2], 0u, 2u, &len) == 1 ? len : 0xFFFFFFFFu;
}

static u32 crc_update(u32 crc, const u8 *p, u32 n)
{
    for (u32 i = 0; i < n; i++) crc = crc_table[(crc ^ p[i]) & 0xFFu] ^ (crc >> 8);
    return crc;
}

/* CRC-32 of [off, off+len) of an open file, chained from `prev` (zlib crc32 semantics). 1 on success. */
static int fcrc(fobj_t *f, u32 off, u32 len, u32 prev, u32 *out)
{
    u8 *buf = GETBUF();
    u32 crc = ~prev;
    while (len) {
        u32 n = len > FS_CHUNK ? FS_CHUNK : len;
        if (READAT(f, buf, off, n) != 1) return 0;
        crc = crc_update(crc, buf, n);
        off += n;
        len -= n;
    }
    *out = ~crc;
    return 1;
}

int op_tmp_create(void *ctx, u8 *req)
{
    fobj_t f;
    (void)ctx;
    u32 rc = fopen_path(&f, P_TMP, OPEN_CREATE);
    if (rc != FS_OK) { respond(req, GENERAL, R_OPEN, rc, 2u, 0u); return 0; }
    CLOSE(&f);
    respond(req, OK, 0u, 0u, 0u, 0u);
    return 0;
}

int op_tmp_append(void *ctx, u8 *req)
{
    fobj_t f;
    (void)ctx;
    if (nparams(req) < 1u) { respond(req, INVALID, R_PARAMS, 0u, 1u, 0u); return 0; }
    u32 want = param(req, 0);
    u8 *data = GETBUF();
    u32 total = RXCONT()[0];
    u32 len = total >= 12u ? total - 12u : 0u;
    u32 rc = fopen_path(&f, P_TMP, OPEN_APPEND);
    if (rc != FS_OK) { respond(req, GENERAL, R_OPEN, rc, 2u, 0u); return 0; }
    u32 size = fsize(&f);
    if (size == 0xFFFFFFFFu) { CLOSE(&f); respond(req, GENERAL, R_SEEK, 0u, 1u, 0u); return 0; }
    if (size != want) { CLOSE(&f); respond(req, INVALID, R_OFFSET, size, 2u, 0u); return 0; }
    u32 off = 0u;
    while (off < len) {
        u32 n = len - off, out = 0u;
        if (n > FS_CHUNK) n = FS_CHUNK;
        WRITE(f.w[2], data + off, n, &out);
        if (out != n) { CLOSE(&f); respond(req, GENERAL, R_WRITE, size + off + out, 2u, 0u); return 0; }
        off += n;
    }
    CLOSE(&f);
    respond(req, OK, size + len, 0u, 1u, 0u);
    return 0;
}

int op_file_crc(void *ctx, u8 *req)
{
    fobj_t f;
    path_t pb;
    (void)ctx;
    if (nparams(req) < 4u) { respond(req, INVALID, R_PARAMS, 0u, 1u, 0u); return 0; }
    const char *path = target(param(req, 0), &pb, 0);
    u32 off = param(req, 1), len = param(req, 2), prev = param(req, 3), crc = 0u;
    if (!path) { respond(req, INVALID, R_TARGET, 0u, 1u, 0u); return 0; }
    u32 rc = fopen_path(&f, path, OPEN_READ);
    if (rc != FS_OK) { respond(req, GENERAL, R_OPEN, rc, 2u, 0u); return 0; }
    u32 size = fsize(&f);
    if (size == 0xFFFFFFFFu) { CLOSE(&f); respond(req, GENERAL, R_SEEK, 0u, 1u, 0u); return 0; }
    if (len > CRC_MAX || off > size || len > size - off) {
        CLOSE(&f); respond(req, INVALID, R_RANGE, size, 2u, 0u); return 0;
    }
    int ok = fcrc(&f, off, len, prev, &crc);
    CLOSE(&f);
    if (!ok) { respond(req, GENERAL, R_READ, 0u, 1u, 0u); return 0; }
    respond(req, OK, crc, size, 2u, 0u);
    return 0;
}

int op_install(void *ctx, u8 *req)
{
    fobj_t f;
    path_t pb;
    (void)ctx;
    if (nparams(req) < 3u) { respond(req, INVALID, R_PARAMS, 0u, 1u, 0u); return 0; }
    const char *path = target(param(req, 0), &pb, 1);
    u32 want = param(req, 1), want_crc = param(req, 2), crc = 0u;
    if (!path) { respond(req, INVALID, R_TARGET, 0u, 1u, 0u); return 0; }
    if (want == 0u || want > INSTALL_MAX) { respond(req, INVALID, R_RANGE, 0u, 1u, 0u); return 0; }
    u32 rc = fopen_path(&f, P_TMP, OPEN_READ);
    if (rc != FS_OK) { respond(req, GENERAL, R_OPEN, rc, 2u, 0u); return 0; }
    u32 size = fsize(&f);
    if (size != want) { CLOSE(&f); respond(req, INVALID, R_SIZE, size, 2u, 0u); return 0; }
    int ok = fcrc(&f, 0u, size, 0u, &crc);
    CLOSE(&f);
    if (!ok) { respond(req, GENERAL, R_READ, 0u, 1u, 0u); return 0; }
    if (crc != want_crc) { respond(req, INVALID, R_CRC, crc, 2u, 0u); return 0; }
    u32 del = DELETE(path);                 /* a missing target is fine; the rename decides */
    rc = RENAME(P_TMP, path);
    if (rc != FS_OK) { respond(req, GENERAL, R_RENAME, rc, 2u, 0u); return 0; }
    respond(req, OK, del, 0u, 1u, 0u);
    return 0;
}

int op_tmp_delete(void *ctx, u8 *req)
{
    (void)ctx;
    u32 rc = DELETE(P_TMP);
    respond(req, rc == FS_OK ? OK : GENERAL, R_DELETE, rc, 2u, 0u);
    return 0;
}

int op_file_read(void *ctx, u8 *req)
{
    fobj_t f;
    path_t pb;
    (void)ctx;
    if (nparams(req) < 3u) { respond(req, INVALID, R_PARAMS, 0u, 1u, 2u); return 0; }
    const char *path = target(param(req, 0), &pb, 0);
    u32 off = param(req, 1), len = param(req, 2);
    if (!path) { respond(req, INVALID, R_TARGET, 0u, 1u, 2u); return 0; }
    u32 rc = fopen_path(&f, path, OPEN_READ);
    if (rc != FS_OK) { respond(req, GENERAL, R_OPEN, rc, 2u, 2u); return 0; }
    u32 size = fsize(&f);
    if (size == 0xFFFFFFFFu) { CLOSE(&f); respond(req, GENERAL, R_SEEK, 0u, 1u, 2u); return 0; }
    if (off > size) { CLOSE(&f); respond(req, INVALID, R_RANGE, size, 2u, 2u); return 0; }
    if (len > size - off) len = size - off;
    if (len > READ_MAX) len = READ_MAX;
    u8 *buf = GETBUF();
    for (u32 done = 0u; done < len;) {
        u32 n = len - done > FS_CHUNK ? FS_CHUNK : len - done;
        if (READAT(&f, buf + done, off + done, n) != 1) {
            CLOSE(&f); respond(req, GENERAL, R_READ, off + done, 2u, 2u); return 0;
        }
        done += n;
    }
    CLOSE(&f);
    if (len) CLEAN(buf, len);
    if (!SEND(req, buf, len, 5000u)) { respond(req, INCOMPLETE, size, 0u, 1u, 1u); return 0; }
    respond(req, OK, size, 0u, 1u, 0u);
    return 0;
}
