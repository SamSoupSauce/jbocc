#include "package.h"
#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

struct PackageScope {
    char current[MAX_PACKAGE_LEN];
    char imports[MAX_USES][MAX_PACKAGE_LEN];
    size_t count;
};
static PackageScope active;
#define current_pkg active.current
#define uses active.imports
#define nuses active.count

PackageScope *package_push(void) {
    PackageScope *saved = malloc(sizeof *saved);
    if (saved) {
        *saved = active;
        package_reset();
    }
    return saved;
}

void package_pop(PackageScope *saved) {
    active = *saved;
    free(saved);
}

const char *package_current(void) { return current_pkg; }

void package_reset(void) {
    current_pkg[0] = 0;
    nuses = 0;
}

static int normalize_pkg_path(const char *raw, char *out, size_t cap) {
    const char *s = raw;
    while (isspace((unsigned char)*s)) ++s;
    if (!*s) return 0;
    size_t used = 0;
    for (;;) {
        if (*s == '.' || *s == '/') {
            ++s;
            while (isspace((unsigned char)*s)) ++s;
            if (!*s && used > 0) break;
        }
        if (!isalpha((unsigned char)*s) && *s != '_') return 0;
        const char *start = s;
        while (isalnum((unsigned char)*s) || *s == '_' || *s == '-') ++s;
        size_t n = (size_t)(s - start);
        if (!n) return 0;
        if (used > 0) {
            if (used + 1 >= cap) return 0;
            out[used++] = ' ';
        }
        if (used + 1 + n >= cap) return 0;
        out[used++] = '.';
        memcpy(out + used, start, n);
        used += n;
        while (isspace((unsigned char)*s)) ++s;
        if (!*s) break;
        if (*s != '.' && *s != '/') return 0;
    }
    out[used] = 0;
    return used > 0;
}

int package_is_stmt(const char *line) {
    if (!strncmp(line, "girzu", 5) && (!line[5] || isspace((unsigned char)line[5]))) return 1;
    if (!strncmp(line, "pilno", 5) && (!line[5] || isspace((unsigned char)line[5]))) return 1;
    return 0;
}

const char *package_stmt(const char *line) {
    if (!strncmp(line, "girzu", 5) && (!line[5] || isspace((unsigned char)line[5]))) {
        const char *arg = line + 5;
        while (isspace((unsigned char)*arg)) ++arg;
        size_t len = strlen(arg);
        while (len && isspace((unsigned char)arg[len - 1])) --len;
        if (!len || (len == 1 && arg[0] == '.')) {
            current_pkg[0] = 0;
            return NULL;
        }
        char buf[MAX_PACKAGE_LEN];
        if (!normalize_pkg_path(arg, buf, sizeof buf))
            return "invalid package path after girzu (use e.g. girzu .my .cool .shit or girzu .)";
        strcpy(current_pkg, buf);
        return NULL;
    }
    if (!strncmp(line, "pilno", 5) && (!line[5] || isspace((unsigned char)line[5]))) {
        const char *arg = line + 5;
        while (isspace((unsigned char)*arg)) ++arg;
        size_t len = strlen(arg);
        while (len && isspace((unsigned char)arg[len - 1])) --len;
        if (!len || (len == 1 && arg[0] == '.'))
            return "expected fully qualified package path after pilno (e.g. pilno .my .cool .shit)";
        char buf[MAX_PACKAGE_LEN];
        if (!normalize_pkg_path(arg, buf, sizeof buf))
            return "invalid package path after pilno (use e.g. pilno .my .cool .shit)";
        for (size_t i = 0; i < nuses; ++i) {
            if (!strcmp(uses[i], buf)) return NULL;
        }
        if (nuses == MAX_USES) return "too many pilno package imports (max 64)";
        strcpy(uses[nuses++], buf);
        return NULL;
    }
    return "invalid package statement";
}

int package_qualify(const char *norm_dotted, char *out, size_t cap) {
    if (!current_pkg[0]) {
        if (strlen(norm_dotted) + 1 > cap) return 0;
        strcpy(out, norm_dotted);
        return 1;
    }
    int n = snprintf(out, cap, "%s %s", current_pkg, norm_dotted);
    return n > 0 && (size_t)n < cap;
}

int package_resolve(const char *norm_dotted,
                    int (*exists)(const char *candidate, void *ctx),
                    void *ctx,
                    char *out, size_t cap) {
    /* 1. Exact match (fully qualified or global) */
    if (exists(norm_dotted, ctx)) {
        if (strlen(norm_dotted) + 1 > cap) return 0;
        strcpy(out, norm_dotted);
        return 1;
    }
    char cand[256];
    /* 2. Relative to current package */
    if (current_pkg[0]) {
        int n = snprintf(cand, sizeof cand, "%s %s", current_pkg, norm_dotted);
        if (n > 0 && (size_t)n < sizeof cand && exists(cand, ctx)) {
            if ((size_t)n + 1 > cap) return 0;
            strcpy(out, cand);
            return 1;
        }
    }
    /* 3. Active pilno imports (most recent first) */
    for (size_t i = nuses; i > 0; --i) {
        int n = snprintf(cand, sizeof cand, "%s %s", uses[i - 1], norm_dotted);
        if (n > 0 && (size_t)n < sizeof cand && exists(cand, ctx)) {
            if ((size_t)n + 1 > cap) return 0;
            strcpy(out, cand);
            return 1;
        }
    }
    return 0;
}
