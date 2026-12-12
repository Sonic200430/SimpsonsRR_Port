/* Minimal, read-only XBE (original Xbox executable) header reader.
 *
 * It reads only what the bring-up probe needs: the certificate, the section
 * table, the statically linked library versions and the kernel import thunks.
 * It never loads the image or executes code.
 *
 * Format references:
 *   https://xboxdevwiki.net/Xbe
 *   https://github.com/sp00nznet/xboxrecomp/blob/main/docs/formats/xbe.md
 */
#ifndef RR_XBE_H
#define RR_XBE_H

#include <stddef.h>
#include <stdint.h>

#define RR_XBE_MAX_SECTIONS 64
#define RR_XBE_MAX_LIBS 64
#define RR_XBE_MAX_THUNKS 512
#define RR_XBE_NAME_MAX 24

/* Section header flags (XBE). */
#define RR_SEC_WRITABLE 0x00000001u
#define RR_SEC_PRELOAD 0x00000002u
#define RR_SEC_EXECUTABLE 0x00000004u

typedef struct {
    uint32_t flags;
    uint32_t va;
    uint32_t vsize;
    uint32_t raw_off;
    uint32_t raw_size;
    char name[RR_XBE_NAME_MAX];
} rr_section;

typedef struct {
    char name[9];
    uint16_t major;
    uint16_t minor;
    uint16_t build;
    uint16_t flags;
} rr_lib;

typedef struct {
    char title[64];
    uint32_t title_id;
    uint32_t base;
    uint32_t image_size;
    uint32_t header_size;
    uint32_t entry;
    int entry_used_debug_key;

    uint32_t sections_total;
    rr_section sections[RR_XBE_MAX_SECTIONS];

    uint32_t libs_total;
    rr_lib libs[RR_XBE_MAX_LIBS];

    uint32_t thunks_total;
    uint16_t thunks[RR_XBE_MAX_THUNKS];

    uint32_t media;
    uint32_t region;
    uint64_t file_size;
    uint64_t text_size;
} rr_xbe;

/* Read and parse an XBE. Returns 0 on success, -1 on error and writes a short
 * message to err. Never allocates more than the struct itself. */
int rr_xbe_read(const char *path, rr_xbe *out, char *err, size_t err_len);

#endif /* RR_XBE_H */
