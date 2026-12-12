#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rr_report.h"
#include "rr_scan.h"
#include "rr_xbe.h"

#ifdef RR_PS5
/* The console's notification area shows this even when stdout is not captured. */
typedef struct {
    char unused[45];
    char message[3075];
} rr_notification;

extern int sceKernelSendNotificationRequest(int device, rr_notification *request,
                                            size_t size, int blocking);

static void notify(const char *text)
{
    rr_notification n;
    memset(&n, 0, sizeof(n));
    (void)snprintf(n.message, sizeof(n.message), "%s", text);
    (void)sceKernelSendNotificationRequest(0, &n, sizeof(n), 0);
}
#else
static void notify(const char *text)
{
    (void)text;
}
#endif

static void usage(FILE *out)
{
    fprintf(out,
            "rr_boot - read-only probe for an extracted Xbox disc\n"
            "\n"
            "usage: rr_boot [--data DIR] [--json] [--report FILE]\n"
            "\n"
            "  --data DIR     extracted disc folder (default: $RR_DATA or /data/roadrage)\n"
            "  --json         print JSON instead of text\n"
            "  --report FILE  also write the text report to FILE\n"
            "  --version      print the version and exit\n"
            "\n"
            "exit codes: 0 ok, 2 no default.xbe, 3 bad default.xbe, 4 no data folder\n");
}

static int write_report(const char *path, const char *data_dir, const rr_scan *scan,
                        const rr_xbe *xbe, rr_status st, const char *error)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        fprintf(stderr, "rr_boot: cannot write %s\n", path);
        return -1;
    }
    rr_report_text(f, data_dir, scan, xbe, st, error);
    if (fclose(f) != 0) {
        fprintf(stderr, "rr_boot: cannot close %s\n", path);
        return -1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    const char *data_dir = getenv("RR_DATA");
    const char *report_path = NULL;
    int as_json = 0;
    int i;
    rr_scan scan;
    rr_xbe xbe;
    rr_status st;
    char error[256];
    rr_xbe *xbe_out = NULL;

    if (data_dir == NULL || data_dir[0] == '\0') {
        data_dir = "/data/roadrage";
    }
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--data") == 0 || strcmp(argv[i], "-d") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                return 1;
            }
            data_dir = argv[++i];
        } else if (strcmp(argv[i], "--report") == 0) {
            if (i + 1 >= argc) {
                usage(stderr);
                return 1;
            }
            report_path = argv[++i];
        } else if (strcmp(argv[i], "--json") == 0) {
            as_json = 1;
        } else if (strcmp(argv[i], "--version") == 0) {
            printf("rr_boot 0.1.0\n");
            return 0;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            usage(stdout);
            return 0;
        } else {
            fprintf(stderr, "rr_boot: unknown option %s\n", argv[i]);
            usage(stderr);
            return 1;
        }
    }

    setvbuf(stdout, NULL, _IOLBF, 0);
    rr_scan_init(&scan);
    memset(&xbe, 0, sizeof(xbe));
    memset(error, 0, sizeof(error));

    if (rr_scan_tree(data_dir, &scan, error, sizeof(error)) != 0) {
        st = RR_STATUS_NO_DIR;
        xbe_out = NULL;
    } else if (!scan.found_xbe) {
        st = RR_STATUS_NO_XBE;
        xbe_out = NULL;
    } else if (rr_xbe_read(scan.xbe_path, &xbe, error, sizeof(error)) != 0) {
        st = RR_STATUS_BAD_XBE;
        xbe_out = NULL;
    } else {
        st = RR_STATUS_OK;
        xbe_out = &xbe;
    }

    {
        char note[64];
        (void)snprintf(note, sizeof(note), "Road Rage probe: %s", rr_status_name(st));
        notify(note);
    }

    if (as_json) {
        rr_report_json(stdout, data_dir, &scan, xbe_out, st,
                       st == RR_STATUS_OK ? NULL : error);
    } else {
        rr_report_text(stdout, data_dir, &scan, xbe_out, st,
                       st == RR_STATUS_OK ? NULL : error);
    }
    if (report_path != NULL) {
        if (write_report(report_path, data_dir, &scan, xbe_out, st,
                         st == RR_STATUS_OK ? NULL : error) != 0) {
            return 1;
        }
    }
    return (int)st;
}
