/* Report formatting, shared by the host build and the PS5 payload. */
#ifndef RR_REPORT_H
#define RR_REPORT_H

#include <stdio.h>

#include "rr_scan.h"
#include "rr_xbe.h"

typedef enum {
    RR_STATUS_OK = 0,
    RR_STATUS_NO_XBE = 2,
    RR_STATUS_BAD_XBE = 3,
    RR_STATUS_NO_DIR = 4
} rr_status;

const char *rr_status_name(rr_status st);

void rr_report_text(FILE *out, const char *data_dir, const rr_scan *scan,
                    const rr_xbe *xbe, rr_status st, const char *error);

void rr_report_json(FILE *out, const char *data_dir, const rr_scan *scan,
                    const rr_xbe *xbe, rr_status st, const char *error);

#endif /* RR_REPORT_H */
