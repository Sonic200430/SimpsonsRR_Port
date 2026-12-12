#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64

#include "rr_xbe.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define XBE_HEADER_SIZE 0x180u
#define XBE_ENTRY_RETAIL 0xA8FC57ABu
#define XBE_ENTRY_DEBUG 0x94859D4Bu
#define XBE_THUNK_RETAIL 0x5B6D40B6u
#define XBE_THUNK_DEBUG 0xEFB1F152u
#define XBE_CERT_SIZE 0x118u
#define XBE_SECTION_SIZE 0x38u
#define XBE_LIB_SIZE 0x10u

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static int fail(char *err, size_t err_len, const char *fmt, ...)
{
    if (err != NULL && err_len > 0) {
        va_list ap;
        va_start(ap, fmt);
        (void)vsnprintf(err, err_len, fmt, ap);
        va_end(ap);
    }
    return -1;
}

static int read_at(FILE *f, uint64_t off, void *buf, size_t len, uint64_t file_size)
{
    if (off > file_size || len > file_size - off) {
        return -1;
    }
    if (fseeko(f, (off_t)off, SEEK_SET) != 0) {
        return -1;
    }
    return fread(buf, 1, len, f) == len ? 0 : -1;
}

static int va_to_off(uint32_t va, uint32_t base, uint64_t file_size, uint64_t *out)
{
    if (va < base) {
        return -1;
    }
    uint64_t off = (uint64_t)(va - base);
    if (off >= file_size) {
        return -1;
    }
    *out = off;
    return 0;
}

/* Resolve a virtual address to a file offset. Sections can be stored at a file
 * offset that differs from va - base, so look in the section table first. */
static int va_to_file(const rr_xbe *x, uint32_t va, uint64_t file_size, uint64_t *out)
{
    uint32_t i;
    for (i = 0; i < x->sections_total && i < RR_XBE_MAX_SECTIONS; i++) {
        const rr_section *s = &x->sections[i];
        uint64_t delta;
        if (va < s->va) {
            continue;
        }
        delta = (uint64_t)(va - s->va);
        if (delta >= s->vsize) {
            continue;
        }
        if (delta >= s->raw_size) {
            return -1; /* zero-filled part of the section */
        }
        uint64_t off = (uint64_t)s->raw_off + delta;
        if (off >= file_size) {
            return -1;
        }
        *out = off;
        return 0;
    }
    return va_to_off(va, x->base, file_size, out);
}

static void copy_name(char *dst, size_t dst_len, const uint8_t *src, size_t src_len)
{
    size_t i = 0;
    for (; i + 1 < dst_len && i < src_len && src[i] != 0; i++) {
        uint8_t c = src[i];
        dst[i] = (c >= 0x20 && c < 0x7F) ? (char)c : '?';
    }
    dst[i] = '\0';
    while (i > 0 && dst[i - 1] == ' ') {
        dst[--i] = '\0';
    }
}

static int read_utf16le(char *dst, size_t dst_len, const uint8_t *src, size_t units)
{
    size_t i = 0;
    for (; i + 1 < dst_len && i < units; i++) {
        uint16_t c = (uint16_t)(src[i * 2] | (src[i * 2 + 1] << 8));
        if (c == 0) {
            break;
        }
        dst[i] = (c >= 0x20 && c < 0x7F) ? (char)c : '?';
    }
    dst[i] = '\0';
    return (int)i;
}

static int section_has_code(const rr_xbe *x, uint32_t va)
{
    uint32_t i;
    for (i = 0; i < x->sections_total && i < RR_XBE_MAX_SECTIONS; i++) {
        const rr_section *s = &x->sections[i];
        if ((s->flags & RR_SEC_EXECUTABLE) == 0) {
            continue;
        }
        if (va >= s->va && (uint64_t)va < (uint64_t)s->va + s->vsize) {
            return 1;
        }
    }
    return 0;
}

int rr_xbe_read(const char *path, rr_xbe *out, char *err, size_t err_len)
{
    uint8_t hdr[XBE_HEADER_SIZE];
    FILE *f;
    uint64_t file_size;
    uint32_t i;

    if (out == NULL) {
        return fail(err, err_len, "no output buffer");
    }
    memset(out, 0, sizeof(*out));

    f = fopen(path, "rb");
    if (f == NULL) {
        return fail(err, err_len, "cannot open %s", path);
    }
    if (fseeko(f, 0, SEEK_END) != 0) {
        (void)fclose(f);
        return fail(err, err_len, "cannot seek %s", path);
    }
    off_t end = ftello(f);
    if (end < 0) {
        (void)fclose(f);
        return fail(err, err_len, "cannot measure %s", path);
    }
    file_size = (uint64_t)end;
    out->file_size = file_size;

    if (read_at(f, 0, hdr, sizeof(hdr), file_size) != 0) {
        (void)fclose(f);
        return fail(err, err_len, "file is too short for an XBE header (%llu bytes)",
                    (unsigned long long)file_size);
    }
    if (memcmp(hdr, "XBEH", 4) != 0) {
        (void)fclose(f);
        return fail(err, err_len, "bad XBE magic (expected XBEH)");
    }

    out->base = rd32(hdr + 0x104);
    out->header_size = rd32(hdr + 0x108);
    out->image_size = rd32(hdr + 0x10C);
    uint32_t cert_va = rd32(hdr + 0x118);
    out->sections_total = rd32(hdr + 0x11C);
    uint32_t sections_va = rd32(hdr + 0x120);
    uint32_t entry_encoded = rd32(hdr + 0x128);
    uint32_t thunk_encoded = rd32(hdr + 0x158);
    out->libs_total = rd32(hdr + 0x160);
    uint32_t libs_va = rd32(hdr + 0x164);

    if (out->base == 0) {
        out->base = 0x00010000u; /* all retail XBEs use this base */
    }

    /* Certificate: title ID and UTF-16 title name. */
    {
        uint8_t cert[XBE_CERT_SIZE];
        uint64_t off;
        if (va_to_off(cert_va, out->base, file_size, &off) == 0 &&
            read_at(f, off, cert, sizeof(cert), file_size) == 0) {
            out->title_id = rd32(cert + 0x08);
            (void)read_utf16le(out->title, sizeof(out->title), cert + 0x0C, 40);
            out->media = rd32(cert + 0x9C);
            out->region = rd32(cert + 0xA0);
        }
    }
    if (out->title[0] == '\0') {
        (void)snprintf(out->title, sizeof(out->title), "%s", "unknown");
    }

    /* Section table. */
    {
        uint64_t sec_off;
        uint32_t count = out->sections_total;
        if (count > RR_XBE_MAX_SECTIONS) {
            count = RR_XBE_MAX_SECTIONS;
        }
        if (count > 0 && va_to_off(sections_va, out->base, file_size, &sec_off) == 0) {
            for (i = 0; i < count; i++) {
                uint8_t sh[XBE_SECTION_SIZE];
                rr_section *s = &out->sections[i];
                if (read_at(f, sec_off + (uint64_t)i * XBE_SECTION_SIZE, sh,
                            sizeof(sh), file_size) != 0) {
                    break;
                }
                s->flags = rd32(sh + 0x00);
                s->va = rd32(sh + 0x04);
                s->vsize = rd32(sh + 0x08);
                s->raw_off = rd32(sh + 0x0C);
                s->raw_size = rd32(sh + 0x10);
                uint32_t name_va = rd32(sh + 0x14);
                uint64_t name_off;
                if (va_to_off(name_va, out->base, file_size, &name_off) == 0) {
                    uint8_t name[RR_XBE_NAME_MAX];
                    size_t n = sizeof(name) - 1;
                    if (name_off + n > file_size) {
                        n = (size_t)(file_size - name_off);
                    }
                    if (n > 0 && read_at(f, name_off, name, n, file_size) == 0) {
                        copy_name(s->name, sizeof(s->name), name, n);
                    }
                }
                if (s->name[0] == '\0') {
                    (void)snprintf(s->name, sizeof(s->name), "section%u", i);
                }
                if (strcmp(s->name, ".text") == 0) {
                    out->text_size = s->vsize;
                }
            }
        }
    }
    if (out->text_size == 0) {
        for (i = 0; i < out->sections_total && i < RR_XBE_MAX_SECTIONS; i++) {
            if ((out->sections[i].flags & RR_SEC_EXECUTABLE) != 0) {
                out->text_size = out->sections[i].vsize;
                break;
            }
        }
    }

    /* Entry point: try retail, then debug, and require it to land in code. */
    {
        uint32_t retail = entry_encoded ^ XBE_ENTRY_RETAIL;
        uint32_t debug = entry_encoded ^ XBE_ENTRY_DEBUG;
        if (section_has_code(out, retail)) {
            out->entry = retail;
        } else if (section_has_code(out, debug)) {
            out->entry = debug;
            out->entry_used_debug_key = 1;
        } else {
            out->entry = retail;
        }
    }

    /* Library versions (XDK libraries linked into the executable). */
    {
        uint64_t libs_off;
        uint32_t count = out->libs_total;
        if (count > RR_XBE_MAX_LIBS) {
            count = RR_XBE_MAX_LIBS;
        }
        if (count > 0 && va_to_off(libs_va, out->base, file_size, &libs_off) == 0) {
            for (i = 0; i < count; i++) {
                uint8_t lb[XBE_LIB_SIZE];
                if (read_at(f, libs_off + (uint64_t)i * XBE_LIB_SIZE, lb,
                            sizeof(lb), file_size) != 0) {
                    break;
                }
                copy_name(out->libs[i].name, sizeof(out->libs[i].name), lb, 8);
                out->libs[i].major = (uint16_t)(lb[8] | (lb[9] << 8));
                out->libs[i].minor = (uint16_t)(lb[10] | (lb[11] << 8));
                out->libs[i].build = (uint16_t)(lb[12] | (lb[13] << 8));
                out->libs[i].flags = (uint16_t)(lb[14] | (lb[15] << 8));
            }
        }
    }

    /* Kernel thunk table: 4-byte slots, each holding ordinal | 0x80000000,
     * terminated by a zero slot. The kernel replaces each slot with the
     * resolved function address; the game calls through the slot. */
    {
        uint32_t thunk_va = thunk_encoded ^ XBE_THUNK_RETAIL;
        uint64_t thunk_off;
        if (va_to_file(out, thunk_va, file_size, &thunk_off) != 0) {
            thunk_va = thunk_encoded ^ XBE_THUNK_DEBUG;
            if (va_to_file(out, thunk_va, file_size, &thunk_off) != 0) {
                thunk_off = 0;
            }
        }
        if (thunk_off != 0) {
            for (i = 0; i < RR_XBE_MAX_THUNKS; i++) {
                uint8_t e[4];
                if (read_at(f, thunk_off + (uint64_t)i * 4, e, sizeof(e), file_size) != 0) {
                    break;
                }
                uint32_t ordinal = rd32(e);
                if ((ordinal & 0x80000000u) == 0) {
                    break;
                }
                out->thunks[i] = (uint16_t)(ordinal & 0x7FFFFFFFu);
                out->thunks_total++;
            }
        }
    }

    (void)fclose(f);
    return 0;
}
