#define _POSIX_C_SOURCE 200809L

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "rr_xbe.h"

#define IMAGE_SIZE 0x2000u
#define CERT 0x180u
#define SECTION_TABLE 0x2A0u
#define NAME_TEXT 0x320u
#define NAME_RDATA 0x330u
#define LIBS 0x340u
#define THUNKS 0x370u

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

static void put_utf16(uint8_t *p, size_t units, const char *s)
{
    size_t i;
    int done = 0;
    for (i = 0; i < units; i++) {
        uint16_t c = 0;
        if (!done) {
            if (s == NULL || s[i] == '\0') {
                done = 1;
            } else {
                c = (uint16_t)(unsigned char)s[i];
            }
        }
        put16(p + i * 2, c);
    }
}

static void build_xbe(uint8_t *buf)
{
    const uint32_t base = 0x00010000u;

    memset(buf, 0, IMAGE_SIZE);
    memcpy(buf, "XBEH", 4);
    put32(buf + 0x104, base);
    put32(buf + 0x108, 0x400);
    put32(buf + 0x10C, 0x3000);
    put32(buf + 0x110, 0x180);
    put32(buf + 0x118, base + CERT);
    put32(buf + 0x11C, 2);
    put32(buf + 0x120, base + SECTION_TABLE);
    put32(buf + 0x128, 0x00011040u ^ 0xA8FC57ABu);
    put32(buf + 0x158, (base + THUNKS) ^ 0x5B6D40B6u);
    put32(buf + 0x160, 2);
    put32(buf + 0x164, base + LIBS);

    put32(buf + CERT + 0x00, 0x118);
    put32(buf + CERT + 0x08, 0x45410017u);
    put_utf16(buf + CERT + 0x0C, 40, "Test Title");
    put32(buf + CERT + 0x9C, 0x2);
    put32(buf + CERT + 0xA0, 0x1);

    memcpy(buf + LIBS, "D3D\0\0\0\0\0", 8);
    put16(buf + LIBS + 0x08, 1);
    put16(buf + LIBS + 0x0C, 4034);
    memcpy(buf + LIBS + 0x10, "DSOUND\0\0", 8);
    put16(buf + LIBS + 0x18, 1);
    put16(buf + LIBS + 0x1C, 3936);

    put32(buf + THUNKS, 0x80000001u);
    put32(buf + THUNKS + 4, 0x80000002u);
    put32(buf + THUNKS + 8, 0x80000003u);
    put32(buf + THUNKS + 12, 0);

    put32(buf + SECTION_TABLE + 0x00, 0x6);
    put32(buf + SECTION_TABLE + 0x04, 0x00011000u);
    put32(buf + SECTION_TABLE + 0x08, 0x200);
    put32(buf + SECTION_TABLE + 0x0C, 0x1000);
    put32(buf + SECTION_TABLE + 0x10, 0x200);
    put32(buf + SECTION_TABLE + 0x14, base + NAME_TEXT);
    put32(buf + SECTION_TABLE + 0x38 + 0x00, 0x2);
    put32(buf + SECTION_TABLE + 0x38 + 0x04, 0x00012000u);
    put32(buf + SECTION_TABLE + 0x38 + 0x08, 0x100);
    put32(buf + SECTION_TABLE + 0x38 + 0x0C, 0x1200);
    put32(buf + SECTION_TABLE + 0x38 + 0x10, 0x100);
    put32(buf + SECTION_TABLE + 0x38 + 0x14, base + NAME_RDATA);

    memcpy(buf + NAME_TEXT, ".text\0", 6);
    memcpy(buf + NAME_RDATA, ".rdata\0", 7);
    memset(buf + 0x1000, 0x90, 0x200);
    memset(buf + 0x1200, 0xCC, 0x100);
}

static int write_file(const char *path, const uint8_t *buf, size_t len)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return -1;
    }
    if (fwrite(buf, 1, len, f) != len) {
        (void)fclose(f);
        return -1;
    }
    return fclose(f) == 0 ? 0 : -1;
}

int main(void)
{
    uint8_t buf[IMAGE_SIZE];
    char path[128];
    char err[256];
    rr_xbe xbe;

    (void)snprintf(path, sizeof(path), "/tmp/rr_test_%ld.xbe", (long)getpid());
    build_xbe(buf);
    assert(write_file(path, buf, sizeof(buf)) == 0);

    assert(rr_xbe_read(path, &xbe, err, sizeof(err)) == 0);
    assert(xbe.base == 0x00010000u);
    assert(xbe.image_size == 0x3000u);
    assert(xbe.entry == 0x00011040u);
    assert(xbe.entry_used_debug_key == 0);
    assert(xbe.sections_total == 2);
    assert(strcmp(xbe.sections[0].name, ".text") == 0);
    assert(xbe.sections[0].va == 0x00011000u);
    assert((xbe.sections[0].flags & RR_SEC_EXECUTABLE) != 0);
    assert(strcmp(xbe.sections[1].name, ".rdata") == 0);
    assert(xbe.text_size == 0x200u);
    assert(strcmp(xbe.title, "Test Title") == 0);
    assert(xbe.title_id == 0x45410017u);
    assert(xbe.media == 0x2u);
    assert(xbe.region == 0x1u);
    assert(xbe.libs_total == 2);
    assert(strcmp(xbe.libs[0].name, "D3D") == 0);
    assert(xbe.libs[0].build == 4034);
    assert(strcmp(xbe.libs[1].name, "DSOUND") == 0);
    assert(xbe.libs[1].build == 3936);
    assert(xbe.thunks_total == 3);
    assert(xbe.thunks[0] == 1 && xbe.thunks[1] == 2 && xbe.thunks[2] == 3);

    memcpy(buf, "NOPE", 4);
    assert(write_file(path, buf, sizeof(buf)) == 0);
    assert(rr_xbe_read(path, &xbe, err, sizeof(err)) == -1);
    assert(strstr(err, "magic") != NULL);

    assert(write_file(path, buf, 100) == 0);
    assert(rr_xbe_read(path, &xbe, err, sizeof(err)) == -1);

    assert(rr_xbe_read("/tmp/rr_does_not_exist.xbe", &xbe, err, sizeof(err)) == -1);

    (void)remove(path);
    printf("test_xbe: all tests passed\n");
    return 0;
}
