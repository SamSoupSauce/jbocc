#include "segment.h"
#include <ctype.h>
#include <string.h>

static int seg_active = 1;

void segment_reset(void) {
    seg_active = 1;
}

int segment_is_active(void) {
    return seg_active;
}

static void trim_ws(char *s) {
    size_t len = strlen(s);
    while (len && isspace((unsigned char)s[len - 1])) s[--len] = 0;
    char *p = s;
    while (isspace((unsigned char)*p)) ++p;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

static const char *effective_target(const char *selected_target) {
    if (selected_target && selected_target[0]) return selected_target;
#if defined(__x86_64__) || defined(_M_X64)
    return "x64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    return "arm64";
#elif defined(__arm__) || defined(_M_ARM)
    return "arm32";
#elif defined(__riscv)
    return "riscv64";
#elif defined(__EMSCRIPTEN__)
    return "wasm";
#else
    return "host";
#endif
}

static int target_matches(const char *tok, const char *cur) {
    if (!strcmp(tok, "kampu") || !strcmp(tok, "any")) return 1;
    if (!strcmp(tok, cur)) return 1;
    /* Match common short aliases against full target triples (e.g. linux-x64 matches x64) */
    if (!strcmp(tok, "x64") && strstr(cur, "x64")) return 1;
    if (!strcmp(tok, "x86") && strstr(cur, "x86")) return 1;
    if (!strcmp(tok, "arm64") && strstr(cur, "arm64")) return 1;
    if (!strcmp(tok, "arm32") && (strstr(cur, "armv6") || strstr(cur, "armv7") || strstr(cur, "arm32"))) return 1;
    if (!strcmp(tok, "wasm") && strstr(cur, "wasm")) return 1;
    return 0;
}

int segment_is_stmt(const char *line) {
    return !strncmp(line, "pagbu", 5) && isspace((unsigned char)line[5]);
}

const char *segment_stmt(const char *line, const char *selected_target) {
    char arg[256];
    const char *p = line + 5;
    while (isspace((unsigned char)*p)) ++p;
    size_t len = strlen(p);
    if (!len || len >= sizeof arg) return "expected target name or [t1, t2] after pagbu/segment";
    memcpy(arg, p, len + 1);
    trim_ws(arg);
    const char *cur = effective_target(selected_target);

    if (arg[0] == '[') {
        size_t al = strlen(arg);
        if (al < 2 || arg[al - 1] != ']')
            return "expected closing ']' in pagbu/segment target array";
        arg[al - 1] = 0;
        char *q = arg + 1;
        int matched = 0;
        int saw_any = 0;
        while (*q) {
            while (isspace((unsigned char)*q) || *q == ',') ++q;
            if (!*q) break;
            char *comma = strchr(q, ',');
            char one[64];
            if (comma) {
                size_t ol = (size_t)(comma - q);
                if (ol >= sizeof one) return "target identifier too long in segment";
                memcpy(one, q, ol); one[ol] = 0;
                q = comma + 1;
            } else {
                size_t ol = strlen(q);
                if (ol >= sizeof one) return "target identifier too long in segment";
                memcpy(one, q, ol + 1);
                q += ol;
            }
            trim_ws(one);
            if (!one[0]) continue;
            saw_any = 1;
            if (target_matches(one, cur)) matched = 1;
        }
        if (!saw_any) return "empty target array in pagbu/segment";
        seg_active = matched;
        return NULL;
    }

    seg_active = target_matches(arg, cur);
    return NULL;
}
