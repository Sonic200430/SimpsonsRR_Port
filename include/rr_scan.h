/* Bounded directory scan for an extracted Xbox disc. */
#ifndef RR_SCAN_H
#define RR_SCAN_H

#include <stddef.h>
#include <stdint.h>

enum {
    RR_EXT_XBE = 0,
    RR_EXT_RCF,
    RR_EXT_BIK,
    RR_EXT_P3D,
    RR_EXT_XMV,
    RR_EXT_WAV,
    RR_EXT_DDS,
    RR_EXT_TGA,
    RR_EXT_OTHER,
    RR_EXT_COUNT
};

typedef struct {
    uint64_t files;
    uint64_t bytes;
    uint64_t ext[RR_EXT_COUNT];
    int truncated;
    int found_xbe;
    char xbe_path[1024];
} rr_scan;

void rr_scan_init(rr_scan *s);

/* Walk dir. Returns 0 on success, -1 if the top directory cannot be read. */
int rr_scan_tree(const char *dir, rr_scan *s, char *err, size_t err_len);

const char *rr_ext_name(int index);

#endif /* RR_SCAN_H */
