#define _POSIX_C_SOURCE 200809L

#include "rr_scan.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define RR_SCAN_MAX_FILES 200000u
#define RR_SCAN_MAX_DEPTH 12

static const char *const k_ext_names[RR_EXT_COUNT] = {
    "xbe", "rcf", "bik", "p3d", "xmv", "wav", "dds", "tga", "other"};

void rr_scan_init(rr_scan *s)
{
    memset(s, 0, sizeof(*s));
}

const char *rr_ext_name(int index)
{
    if (index < 0 || index >= RR_EXT_COUNT) {
        return "other";
    }
    return k_ext_names[index];
}

static int classify(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (dot == NULL || dot[1] == '\0') {
        return RR_EXT_OTHER;
    }
    const char *ext = dot + 1;
    if (strcasecmp(ext, "xbe") == 0) return RR_EXT_XBE;
    if (strcasecmp(ext, "rcf") == 0) return RR_EXT_RCF;
    if (strcasecmp(ext, "bik") == 0) return RR_EXT_BIK;
    if (strcasecmp(ext, "p3d") == 0) return RR_EXT_P3D;
    if (strcasecmp(ext, "xmv") == 0) return RR_EXT_XMV;
    if (strcasecmp(ext, "wav") == 0) return RR_EXT_WAV;
    if (strcasecmp(ext, "dds") == 0) return RR_EXT_DDS;
    if (strcasecmp(ext, "tga") == 0) return RR_EXT_TGA;
    return RR_EXT_OTHER;
}

static void walk(const char *dir, rr_scan *s, int depth)
{
    DIR *d;
    struct dirent *de;

    if (depth > RR_SCAN_MAX_DEPTH) {
        s->truncated = 1;
        return;
    }
    d = opendir(dir);
    if (d == NULL) {
        if (depth == 0) {
            s->truncated = 1;
        }
        return;
    }
    while ((de = readdir(d)) != NULL) {
        char path[1024];
        struct stat st;
        int n;

        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) {
            continue;
        }
        if (s->files >= RR_SCAN_MAX_FILES) {
            s->truncated = 1;
            break;
        }
        n = snprintf(path, sizeof(path), "%s/%s", dir, de->d_name);
        if (n < 0 || (size_t)n >= sizeof(path)) {
            s->truncated = 1;
            continue;
        }
        if (lstat(path, &st) != 0) {
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            walk(path, s, depth + 1);
            continue;
        }
        if (!S_ISREG(st.st_mode)) {
            continue;
        }
        s->files++;
        if (st.st_size > 0) {
            s->bytes += (uint64_t)st.st_size;
        }
        s->ext[classify(de->d_name)]++;
        if (strcasecmp(de->d_name, "default.xbe") == 0 && !s->found_xbe) {
            s->found_xbe = 1;
            (void)snprintf(s->xbe_path, sizeof(s->xbe_path), "%s", path);
        }
    }
    (void)closedir(d);
}

int rr_scan_tree(const char *dir, rr_scan *s, char *err, size_t err_len)
{
    DIR *d;

    if (dir == NULL || s == NULL) {
        if (err != NULL && err_len > 0) {
            (void)snprintf(err, err_len, "no directory");
        }
        return -1;
    }
    d = opendir(dir);
    if (d == NULL) {
        if (err != NULL && err_len > 0) {
            (void)snprintf(err, err_len, "cannot open %s", dir);
        }
        return -1;
    }
    (void)closedir(d);
    walk(dir, s, 0);
    return 0;
}
