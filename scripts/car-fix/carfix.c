/* carfix <new copy of levels.o6tail> <edits.bin>
 * For every block listed: unpack it, apply the listed changes, and pack it again to exactly the size it had,
 * so nothing else in the file moves or is written.
 * edits.bin: u32 unpacked size, zlib data: "DFX2", u32 blocks,
 *   { u64 position, u32 packed, u32 unpacked, u32 mode, u32 damage edits, u32 patches }, then per block:
 *   damage edits, varints (distance from the previous one / 2) * 2 + (1: 65535, 0: 0), then
 *   patches, varint distance from the previous one, varint length, bytes.
 * mode 0: zlib block; 1: not compressed; 2: the one patch replaces the packed block itself. */

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "zlib.h"
#include "libdeflate.h"
typedef struct { unsigned long long pos; unsigned packed, unpacked, mode, edits, patches; } Block;
static Block *blocks; static const unsigned char **at; static LONG count, next, done, failed; static const wchar_t *path;
static unsigned long long var(const unsigned char **p) { unsigned long long v = 0; int s = 0; do { v |= (unsigned long long)(**p & 127) << s; s += 7; } while (*(*p)++ & 128); return v; }
static int pack(const unsigned char *in, unsigned n, unsigned char *out, unsigned size) {
    static const int levels[] = {6, 7, 8, 9};
    for (int i = 0; i < 4; i++) {
        z_stream z = {0}; if (deflateInit(&z, levels[i]) != Z_OK) return 0;
        z.next_in = (Bytef *)in; z.avail_in = n; z.next_out = out; z.avail_out = size;
        int r = deflate(&z, Z_SYNC_FLUSH), full = r != Z_OK || z.avail_in || !z.avail_out; unsigned got = size - z.avail_out; deflateEnd(&z);
        if (full || size < got + 9) continue;
        unsigned pad = size - got - 9; if (pad && pad < 20) continue;
        unsigned six = pad % 5, five = (pad - 6 * six) / 5; unsigned char *p = out + got;
        while (six--) { memcpy(p, "\2\0\0\0\xff\xff", 6); p += 6; }   /* empty blocks */
        while (five--) { memcpy(p, "\0\0\0\xff\xff", 5); p += 5; }
        memcpy(p, "\1\0\0\xff\xff", 5); p += 5;
        unsigned long a = adler32(1, in, n); *p++ = a >> 24; *p++ = a >> 16; *p++ = a >> 8; *p++ = a; return 1;
    }
    /* too big for zlib by a hair: a stronger packer, with the empty blocks in front to reach the exact size */
    for (int level = 9; level <= 12; level += 3) {
        struct libdeflate_compressor *c = libdeflate_alloc_compressor(level); if (!c) return 0;
        unsigned char *t = malloc(size); size_t g = t ? libdeflate_zlib_compress(c, in, n, t, size) : 0; libdeflate_free_compressor(c);
        unsigned pad = size - (unsigned)g; int good = g && (!pad || pad >= 20);
        if (good) {
            unsigned six = pad % 5, five = (pad - 6 * six) / 5; unsigned char *p = out; memcpy(p, t, 2); p += 2;
            while (six--) { memcpy(p, "\2\0\0\0\xff\xff", 6); p += 6; }
            while (five--) { memcpy(p, "\0\0\0\xff\xff", 5); p += 5; }
            memcpy(p, t + 2, g - 2);
        }
        free(t); if (good) return 1;
    }
    return 0;
}
static int io(HANDLE f, int write, unsigned long long pos, unsigned char *b, unsigned n) {
    OVERLAPPED o = {0}; o.Offset = (DWORD)pos; o.OffsetHigh = (DWORD)(pos >> 32); DWORD g = 0;
    return (write ? WriteFile(f, b, n, &g, &o) : ReadFile(f, b, n, &g, &o)) && g == n;
}
static DWORD WINAPI work(void *x) {
    HANDLE f = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    for (;;) {
        LONG i = InterlockedIncrement(&next) - 1; if (i >= count) break;
        Block *b = &blocks[i]; unsigned char *in = malloc(b->packed), *raw = malloc(b->unpacked + 1); uLongf n = b->unpacked; int ok = f != INVALID_HANDLE_VALUE && in && raw;
        const unsigned char *p = at[i]; unsigned long long o = 0;
        if (ok && b->mode == 2) { o = var(&p); unsigned long long l = var(&p); ok = !o && l == b->packed && io(f, 1, b->pos, (unsigned char *)p, b->packed); }
        else {
            ok = ok && io(f, 0, b->pos, b->mode ? raw : in, b->packed) && (b->mode ? b->packed == n : uncompress(raw, &n, in, b->packed) == Z_OK && n == b->unpacked);
            for (unsigned k = 0; k < b->edits && ok; k++) { unsigned long long v = var(&p); o += (v >> 1) * 2; if (o + 2 > n) ok = 0; else memset(raw + o, (v & 1) ? 0xff : 0, 2); }
            o = 0;
            for (unsigned k = 0; k < b->patches && ok; k++) { o += var(&p); unsigned long long l = var(&p); if (o + l > n) ok = 0; else memcpy(raw + o, p, l); p += l; }
            ok = ok && (b->mode || pack(raw, b->unpacked, in, b->packed)) && io(f, 1, b->pos, b->mode ? raw : in, b->packed);
        }
        free(in); free(raw); if (!ok) { InterlockedIncrement(&failed); printf("\nblock %ld at %llu failed\n", i, b->pos); }
        LONG d = InterlockedIncrement(&done); printf("\r  %ld of %ld parts", d, count); fflush(stdout);
    }
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    return 0;
}
int wmain(int c, wchar_t **v) {
    if (c < 3) return 2;
    path = v[1]; FILE *e = _wfopen(v[2], L"rb"); if (!e) return 2;
    fseek(e, 0, SEEK_END); long l = ftell(e); rewind(e); unsigned char *z = malloc(l); if (l < 8 || fread(z, 1, l, e) != (size_t)l) return 2; fclose(e);
    uLongf n = *(unsigned *)z; unsigned char *d = malloc(n); if (uncompress(d, &n, z + 4, l - 4) != Z_OK || memcmp(d, "DFX2", 4)) return 2;
    memcpy(&count, d + 4, 4); blocks = calloc(count, sizeof *blocks); at = calloc(count, sizeof *at); unsigned char *p = d + 8;
    for (LONG i = 0; i < count; i++, p += 28) { memcpy(&blocks[i].pos, p, 8); memcpy(&blocks[i].packed, p + 8, 4); memcpy(&blocks[i].unpacked, p + 12, 4); memcpy(&blocks[i].mode, p + 16, 4); memcpy(&blocks[i].edits, p + 20, 4); memcpy(&blocks[i].patches, p + 24, 4); }
    for (LONG i = 0; i < count; i++) { const unsigned char *q = p; at[i] = q; for (unsigned k = 0; k < blocks[i].edits; k++) var(&q); for (unsigned k = 0; k < blocks[i].patches; k++) { var(&q); unsigned long long l = var(&q); q += l; } p = (unsigned char *)q; }
    SYSTEM_INFO si; GetSystemInfo(&si); int t = si.dwNumberOfProcessors; if (t > 12) t = 12; if (t < 1) t = 1; HANDLE h[12];
    for (int i = 0; i < t; i++) h[i] = CreateThread(0, 0, work, 0, 0, 0);
    WaitForMultipleObjects(t, h, TRUE, INFINITE); printf("\n"); return failed ? 1 : 0;
}
