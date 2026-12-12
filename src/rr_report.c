#include "rr_report.h"

#include <inttypes.h>
#include <string.h>

const char *rr_status_name(rr_status st)
{
    switch (st) {
    case RR_STATUS_OK:
        return "ok";
    case RR_STATUS_NO_XBE:
        return "missing_xbe";
    case RR_STATUS_BAD_XBE:
        return "bad_xbe";
    case RR_STATUS_NO_DIR:
        return "missing_data_dir";
    default:
        return "unknown";
    }
}

static void json_string(FILE *out, const char *s)
{
    fputc('"', out);
    for (; s != NULL && *s != '\0'; s++) {
        unsigned char c = (unsigned char)*s;
        switch (c) {
        case '"':
            fputs("\\\"", out);
            break;
        case '\\':
            fputs("\\\\", out);
            break;
        case '\n':
            fputs("\\n", out);
            break;
        case '\r':
            fputs("\\r", out);
            break;
        case '\t':
            fputs("\\t", out);
            break;
        default:
            if (c < 0x20) {
                fprintf(out, "\\u%04x", c);
            } else {
                fputc(c, out);
            }
            break;
        }
    }
    fputc('"', out);
}

static const char *media_name(uint32_t media)
{
    if ((media & 0x2u) != 0) return "dvd-x2";
    if ((media & 0x4u) != 0) return "dvd-cd";
    if ((media & 0x8u) != 0) return "cd";
    if ((media & 0x1u) != 0) return "hard-disk";
    if ((media & 0x20u) != 0) return "dvd-9";
    if ((media & 0x10u) != 0) return "dvd-5";
    return "unknown";
}

void rr_report_text(FILE *out, const char *data_dir, const rr_scan *scan,
                    const rr_xbe *xbe, rr_status st, const char *error)
{
    uint32_t i;

    fprintf(out, "Road Rage PS5 bring-up probe 0.1.0\n");
    fprintf(out, "status      %s\n", rr_status_name(st));
    if (error != NULL && error[0] != '\0' && st != RR_STATUS_OK) {
        fprintf(out, "error       %s\n", error);
    }
    fprintf(out, "data        %s\n", data_dir != NULL ? data_dir : "(none)");

    if (xbe != NULL && st == RR_STATUS_OK) {
        fprintf(out, "xbe         %s (%" PRIu64 " bytes)\n",
                (scan != NULL && scan->xbe_path[0] != '\0') ? scan->xbe_path
                                                             : "default.xbe",
                xbe->file_size);
        fprintf(out, "title       %s\n", xbe->title);
        fprintf(out, "title id    0x%08X\n", xbe->title_id);
        fprintf(out, "media       %s (0x%08X), region 0x%08X\n",
                media_name(xbe->media), xbe->media, xbe->region);
        fprintf(out, "base        0x%08X, image %u bytes, headers %u bytes\n",
                xbe->base, xbe->image_size, xbe->header_size);
        fprintf(out, "entry       0x%08X (%s key)\n", xbe->entry,
                xbe->entry_used_debug_key ? "debug" : "retail");
        fprintf(out, "code        %" PRIu64 " bytes in .text\n", xbe->text_size);
        fprintf(out, "sections    %u\n", xbe->sections_total);
        for (i = 0; i < xbe->sections_total && i < RR_XBE_MAX_SECTIONS; i++) {
            const rr_section *s = &xbe->sections[i];
            fprintf(out, "  %-10s va 0x%08X size %-8u file %-8u %s%s\n",
                    s->name, s->va, s->vsize, s->raw_off,
                    (s->flags & RR_SEC_EXECUTABLE) ? "code " : "",
                    (s->flags & RR_SEC_WRITABLE) ? "write" : "");
        }
        fprintf(out, "libraries   %u\n", xbe->libs_total);
        for (i = 0; i < xbe->libs_total && i < RR_XBE_MAX_LIBS; i++) {
            const rr_lib *l = &xbe->libs[i];
            fprintf(out, "  %-8s %u.%u.%u.%u\n", l->name, l->major, l->minor,
                    l->build, l->flags);
        }
        fprintf(out, "kernel      %u imports\n", xbe->thunks_total);
        fprintf(out, "  ordinals ");
        for (i = 0; i < xbe->thunks_total && i < RR_XBE_MAX_THUNKS; i++) {
            fprintf(out, "%s%u", i == 0 ? "" : ",", xbe->thunks[i]);
        }
        fprintf(out, "\n");
    }

    if (scan != NULL) {
        fprintf(out, "files       %" PRIu64 " (%" PRIu64 " bytes, %.1f MiB)%s\n",
                scan->files, scan->bytes, (double)scan->bytes / (1024.0 * 1024.0),
                scan->truncated ? " [scan truncated]" : "");
        fprintf(out, "types      ");
        for (i = 0; i < RR_EXT_COUNT; i++) {
            if (scan->ext[i] == 0) {
                continue;
            }
            fprintf(out, " %s=%" PRIu64, rr_ext_name((int)i), scan->ext[i]);
        }
        fprintf(out, "\n");
    }
    fprintf(out, "result      ");
    if (st == RR_STATUS_OK) {
        fprintf(out, "game data looks usable for the next step\n");
    } else if (st == RR_STATUS_NO_XBE) {
        fprintf(out, "put your extracted disc in the data folder (default.xbe is missing)\n");
    } else if (st == RR_STATUS_BAD_XBE) {
        fprintf(out, "default.xbe is present but cannot be parsed\n");
    } else {
        fprintf(out, "the data folder does not exist\n");
    }
}

void rr_report_json(FILE *out, const char *data_dir, const rr_scan *scan,
                    const rr_xbe *xbe, rr_status st, const char *error)
{
    uint32_t i;
    int first;

    fprintf(out, "{\n  \"tool\": \"rr_boot\",\n  \"version\": \"0.1.0\",\n");
    fprintf(out, "  \"status\": ");
    json_string(out, rr_status_name(st));
    fprintf(out, ",\n  \"data_dir\": ");
    json_string(out, data_dir != NULL ? data_dir : "");
    fprintf(out, ",\n  \"error\": ");
    if (error != NULL && error[0] != '\0' && st != RR_STATUS_OK) {
        json_string(out, error);
    } else {
        fputs("null", out);
    }

    if (xbe != NULL && st == RR_STATUS_OK) {
        fprintf(out, ",\n  \"xbe\": {\n    \"file\": ");
        json_string(out, (scan != NULL && scan->xbe_path[0] != '\0')
                             ? scan->xbe_path
                             : "default.xbe");
        fprintf(out, ",\n    \"size\": %" PRIu64 ",\n    \"title\": ", xbe->file_size);
        json_string(out, xbe->title);
        fprintf(out, ",\n    \"title_id\": \"0x%08X\",\n    \"media\": \"0x%08X\",\n"
                     "    \"region\": \"0x%08X\",\n    \"base\": \"0x%08X\",\n"
                     "    \"image_size\": %u,\n    \"entry\": \"0x%08X\",\n"
                     "    \"entry_key\": \"%s\",\n    \"text_size\": %" PRIu64 ",\n"
                     "    \"kernel_imports\": %u,\n    \"sections\": [\n",
                xbe->title_id, xbe->media, xbe->region, xbe->base, xbe->image_size,
                xbe->entry, xbe->entry_used_debug_key ? "debug" : "retail",
                xbe->text_size, xbe->thunks_total);
        for (i = 0; i < xbe->sections_total && i < RR_XBE_MAX_SECTIONS; i++) {
            const rr_section *s = &xbe->sections[i];
            fprintf(out, "      {\"name\": ");
            json_string(out, s->name);
            fprintf(out, ", \"va\": \"0x%08X\", \"vsize\": %u, \"file_offset\": %u, "
                         "\"executable\": %s}%s\n",
                    s->va, s->vsize, s->raw_off,
                    (s->flags & RR_SEC_EXECUTABLE) ? "true" : "false",
                    (i + 1 < xbe->sections_total && i + 1 < RR_XBE_MAX_SECTIONS) ? "," : "");
        }
        fprintf(out, "    ],\n    \"libraries\": [\n");
        for (i = 0; i < xbe->libs_total && i < RR_XBE_MAX_LIBS; i++) {
            const rr_lib *l = &xbe->libs[i];
            fprintf(out, "      {\"name\": ");
            json_string(out, l->name);
            fprintf(out, ", \"version\": \"%u.%u.%u.%u\"}%s\n", l->major, l->minor,
                    l->build, l->flags,
                    (i + 1 < xbe->libs_total && i + 1 < RR_XBE_MAX_LIBS) ? "," : "");
        }
        fprintf(out, "    ],\n    \"kernel_ordinals\": [");
        for (i = 0; i < xbe->thunks_total && i < RR_XBE_MAX_THUNKS; i++) {
            fprintf(out, "%s%u", i == 0 ? "" : ", ", xbe->thunks[i]);
        }
        fprintf(out, "]\n  }");
    }

    if (scan != NULL) {
        fprintf(out, ",\n  \"files\": {\"count\": %" PRIu64 ", \"bytes\": %" PRIu64
                     ", \"truncated\": %s, \"by_extension\": {",
                scan->files, scan->bytes, scan->truncated ? "true" : "false");
        first = 1;
        for (i = 0; i < RR_EXT_COUNT; i++) {
            if (scan->ext[i] == 0) {
                continue;
            }
            fprintf(out, "%s\"%s\": %" PRIu64, first ? "" : ", ", rr_ext_name((int)i),
                    scan->ext[i]);
            first = 0;
        }
        fprintf(out, "}}");
    }
    fprintf(out, "\n}\n");
}
