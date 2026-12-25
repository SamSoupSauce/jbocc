#ifndef _WIN32
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#else
#include <direct.h>
#include <sys/stat.h>
#endif

#include "pkg_manifest.h"
#ifdef _WIN32
#include <windows.h>
#include <sys/stat.h>
#ifndef S_ISREG
#define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
#endif
#ifndef S_ISDIR
#define S_ISDIR(m) (((m) & _S_IFMT) == _S_IFDIR)
#endif
#define popen _popen
#define pclose _pclose
#endif
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_err(char *buf, size_t cap, const char *fmt, ...) {
    if (!buf || cap == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, cap, fmt, ap);
    va_end(ap);
}

static void add_warn(JboPkgManifest *m, const char *fmt, ...) {
    if (!m || m->nwarnings >= 4) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(m->warnings[m->nwarnings], sizeof m->warnings[0], fmt, ap);
    va_end(ap);
    ++m->nwarnings;
}

int jbo_pkg_is_valid_slug(const char *s) {
    if (!s || !*s) return 0;
    int prev_hyphen = 1; /* disallow leading hyphen */
    for (const char *p = s; *p; ++p) {
        if (*p == '-') {
            if (prev_hyphen) return 0;
            prev_hyphen = 1;
        } else if ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')) {
            prev_hyphen = 0;
        } else {
            return 0;
        }
    }
    return !prev_hyphen; /* disallow trailing hyphen */
}

int jbo_pkg_is_valid_version(const char *s) {
    if (!s || !*s) return 0;
    const char *p = s;
    for (int part = 0; part < 3; ++part) {
        if (!isdigit((unsigned char)*p)) return 0;
        while (isdigit((unsigned char)*p)) ++p;
        if (part < 2) {
            if (*p != '.') return 0;
            ++p;
        }
    }
    return *p == '\0';
}

int jbo_pkg_looks_like_email(const char *s) {
    if (!s || !*s) return 0;
    const char *at = strchr(s, '@');
    if (!at || at == s) return 0;
    if (strchr(at + 1, '@')) return 0;
    const char *dot = strchr(at + 1, '.');
    return dot != NULL && dot > at + 1 && dot[1] != '\0';
}

int jbo_pkg_parse_coord(const char *raw, char *out_site, size_t s_cap,
                        char *out_provider, size_t p_cap,
                        char *out_pkg, size_t k_cap,
                        char *out_branch, size_t b_cap,
                        char *out_checkout, size_t c_cap) {
    if (!raw || !*raw) return 0;
    char buf[256];
    snprintf(buf, sizeof buf, "%s", raw);
    if (out_branch && b_cap) snprintf(out_branch, b_cap, "main");
    if (out_checkout && c_cap) out_checkout[0] = 0;

    char *at = strchr(buf, '@');
    if (at) {
        *at++ = 0;
        if (!*at) return 0;
        char *hash = strchr(at, '#');
        if (hash) {
            *hash++ = 0;
            if (!*hash) return 0;
            if (out_checkout && c_cap) snprintf(out_checkout, c_cap, "%s", hash);
        }
        if (*at && out_branch && b_cap) snprintf(out_branch, b_cap, "%s", at);
    }
    char *s1 = strchr(buf, '/');
    if (!s1 || s1 == buf) return 0;
    *s1++ = 0;
    char *s2 = strchr(s1, '/');
    if (!s2 || s2 == s1 || !s2[1]) return 0;
    *s2++ = 0;
    if (strchr(s2, '/')) return 0;
    if (!strchr(buf, '.')) return 0; /* sitename must look like a host */
    if (out_site && s_cap) snprintf(out_site, s_cap, "%s", buf);
    if (out_provider && p_cap) snprintf(out_provider, p_cap, "%s", s1);
    if (out_pkg && k_cap) snprintf(out_pkg, k_cap, "%s", s2);
    return 1;
}

int jbo_pkg_parse_output_type(const char *s, JboOutputType *out_type) {
    if (!s || !out_type) return 0;
    if (!strcmp(s, "program")) { *out_type = JBO_OUT_PROGRAM; return 1; }
    if (!strcmp(s, "library")) { *out_type = JBO_OUT_LIBRARY; return 1; }
    if (!strcmp(s, "script"))  { *out_type = JBO_OUT_SCRIPT;  return 1; }
    if (!strcmp(s, "shell"))   { *out_type = JBO_OUT_SHELL;   return 1; }
    return 0;
}

const char *jbo_pkg_output_type_name(JboOutputType t) {
    switch (t) {
    case JBO_OUT_PROGRAM: return "program";
    case JBO_OUT_LIBRARY: return "library";
    case JBO_OUT_SCRIPT:  return "script";
    case JBO_OUT_SHELL:   return "shell";
    default:              return "unknown";
    }
}

/* ---- Minimal strict JSON recursive-descent parser ---- */
static void jskip(const char **p) {
    while (**p && isspace((unsigned char)**p)) ++(*p);
}

static int jparse_str(const char **p, char *out, size_t cap) {
    jskip(p);
    if (**p != '"') return 0;
    ++(*p);
    size_t n = 0;
    while (**p && **p != '"') {
        char c = **p;
        if (c == '\\') {
            ++(*p);
            if (!**p) return 0;
            switch (**p) {
            case '"':  c = '"'; break;
            case '\\': c = '\\'; break;
            case '/':  c = '/'; break;
            case 'n':  c = '\n'; break;
            case 'r':  c = '\r'; break;
            case 't':  c = '\t'; break;
            default:   c = **p; break;
            }
        }
        if (out && n + 1 < cap) out[n++] = c;
        ++(*p);
    }
    if (**p != '"') return 0;
    ++(*p);
    if (out && cap) out[n] = 0;
    return 1;
}

static int jskip_value(const char **p);

static int jskip_array(const char **p) {
    jskip(p);
    if (**p != '[') return 0;
    ++(*p);
    jskip(p);
    if (**p == ']') { ++(*p); return 1; }
    for (;;) {
        if (!jskip_value(p)) return 0;
        jskip(p);
        if (**p == ',') { ++(*p); continue; }
        if (**p == ']') { ++(*p); return 1; }
        return 0;
    }
}

static int jskip_obj(const char **p) {
    jskip(p);
    if (**p != '{') return 0;
    ++(*p);
    jskip(p);
    if (**p == '}') { ++(*p); return 1; }
    for (;;) {
        if (!jparse_str(p, NULL, 0)) return 0;
        jskip(p);
        if (**p != ':') return 0;
        ++(*p);
        if (!jskip_value(p)) return 0;
        jskip(p);
        if (**p == ',') { ++(*p); continue; }
        if (**p == '}') { ++(*p); return 1; }
        return 0;
    }
}

static int jskip_value(const char **p) {
    jskip(p);
    if (**p == '"') return jparse_str(p, NULL, 0);
    if (**p == '[') return jskip_array(p);
    if (**p == '{') return jskip_obj(p);
    if (!strncmp(*p, "true", 4))  { *p += 4; return 1; }
    if (!strncmp(*p, "false", 5)) { *p += 5; return 1; }
    if (!strncmp(*p, "null", 4))  { *p += 4; return 1; }
    if (**p == '-' || isdigit((unsigned char)**p)) {
        while (**p == '-' || **p == '+' || **p == '.' || **p == 'e' || **p == 'E' || isdigit((unsigned char)**p))
            ++(*p);
        return 1;
    }
    return 0;
}

static int jparse_str_array(const char **p, char arr[][256], size_t *out_n, size_t max_n) {
    jskip(p);
    if (**p != '[') return 0;
    ++(*p);
    *out_n = 0;
    jskip(p);
    if (**p == ']') { ++(*p); return 1; }
    for (;;) {
        if (*out_n >= max_n) return 0;
        if (!jparse_str(p, arr[*out_n], 256)) return 0;
        ++(*out_n);
        jskip(p);
        if (**p == ',') { ++(*p); continue; }
        if (**p == ']') { ++(*p); return 1; }
        return 0;
    }
}

static int jparse_str_array64(const char **p, char arr[][64], size_t *out_n, size_t max_n) {
    jskip(p);
    if (**p != '[') return 0;
    ++(*p);
    *out_n = 0;
    jskip(p);
    if (**p == ']') { ++(*p); return 1; }
    for (;;) {
        if (*out_n >= max_n) return 0;
        if (!jparse_str(p, arr[*out_n], 64)) return 0;
        ++(*out_n);
        jskip(p);
        if (**p == ',') { ++(*p); continue; }
        if (**p == ']') { ++(*p); return 1; }
        return 0;
    }
}

static int jparse_str_array128(const char **p, char arr[][128], size_t *out_n, size_t max_n) {
    jskip(p);
    if (**p != '[') return 0;
    ++(*p);
    *out_n = 0;
    jskip(p);
    if (**p == ']') { ++(*p); return 1; }
    for (;;) {
        if (*out_n >= max_n) return 0;
        if (!jparse_str(p, arr[*out_n], 128)) return 0;
        ++(*out_n);
        jskip(p);
        if (**p == ',') { ++(*p); continue; }
        if (**p == ']') { ++(*p); return 1; }
        return 0;
    }
}

static int dir_has_files(const char *path) {
#ifndef _WIN32
    DIR *d = opendir(path);
    if (!d) return 0;
    int found = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        found = 1;
        break;
    }
    closedir(d);
    return found;
#else
    char pat[1024];
    snprintf(pat, sizeof pat, "%s\\*", path);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int found = 0;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        found = 1;
        break;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return found;
#endif
}

static int path_exists_valid_source(const char *root_dir, const char *entry) {
    char full[1024];
    if (entry[0] == '/' || !root_dir[0])
        snprintf(full, sizeof full, "%s", entry);
    else
        snprintf(full, sizeof full, "%s/%s", root_dir, entry);
    struct stat st;
    if (stat(full, &st) != 0) return 0;
    if (S_ISREG(st.st_mode)) return 1;
    if (S_ISDIR(st.st_mode)) return dir_has_files(full);
    return 0;
}

static void extract_dir(const char *path, char *out, size_t cap) {
    const char *sl = strrchr(path, '/');
    if (!sl) {
        snprintf(out, cap, ".");
        return;
    }
    size_t len = (size_t)(sl - path);
    if (len == 0) { snprintf(out, cap, "/"); return; }
    if (len >= cap) len = cap - 1;
    memcpy(out, path, len);
    out[len] = 0;
}

static int parse_output_obj(const char **p, JboPkgOutput *o, char *err_buf, size_t err_cap) {
    memset(o, 0, sizeof *o);
    int has_name = 0, has_type = 0, has_sources = 0;
    jskip(p);
    if (**p != '{') { set_err(err_buf, err_cap, "output entry must be a JSON object"); return 0; }
    ++(*p);
    jskip(p);
    if (**p == '}') { set_err(err_buf, err_cap, "output entry cannot be empty"); return 0; }
    for (;;) {
        char key[64];
        if (!jparse_str(p, key, sizeof key)) { set_err(err_buf, err_cap, "expected key in output object"); return 0; }
        jskip(p);
        if (**p != ':') { set_err(err_buf, err_cap, "expected ':' after output key '%s'", key); return 0; }
        ++(*p);
        if (!strcmp(key, "name")) {
            if (!jparse_str(p, o->name, sizeof o->name)) { set_err(err_buf, err_cap, "output.name must be a string"); return 0; }
            has_name = 1;
        } else if (!strcmp(key, "type")) {
            char ts[32];
            if (!jparse_str(p, ts, sizeof ts) || !jbo_pkg_parse_output_type(ts, &o->type)) {
                set_err(err_buf, err_cap, "output.type must be one of: program, library, script, shell");
                return 0;
            }
            has_type = 1;
        } else if (!strcmp(key, "sources")) {
            if (!jparse_str_array(p, o->sources, &o->nsources, JBO_PKG_MAX_SOURCES)) {
                set_err(err_buf, err_cap, "output.sources must be a string array");
                return 0;
            }
            has_sources = 1;
        } else if (!strcmp(key, "command")) {
            if (!jparse_str(p, o->command, sizeof o->command)) { set_err(err_buf, err_cap, "output.command must be a string"); return 0; }
        } else if (!strcmp(key, "jbo_deps")) {
            if (!jparse_str_array(p, o->jbo_deps, &o->njbo_deps, JBO_PKG_MAX_ITEMS)) {
                set_err(err_buf, err_cap, "output.jbo_deps must be a string array"); return 0;
            }
        } else if (!strcmp(key, "c_libs")) {
            if (!jparse_str_array64(p, o->c_libs, &o->nc_libs, JBO_PKG_MAX_ITEMS)) {
                set_err(err_buf, err_cap, "output.c_libs must be a string array"); return 0;
            }
        } else if (!strcmp(key, "include_dirs")) {
            if (!jparse_str_array(p, o->include_dirs, &o->ninclude_dirs, JBO_PKG_MAX_ITEMS)) {
                set_err(err_buf, err_cap, "output.include_dirs must be a string array"); return 0;
            }
        } else if (!strcmp(key, "c_flags")) {
            if (!jparse_str_array128(p, o->c_flags, &o->nc_flags, JBO_PKG_MAX_ITEMS)) {
                set_err(err_buf, err_cap, "output.c_flags must be a string array"); return 0;
            }
        } else if (!strcmp(key, "link_flags")) {
            if (!jparse_str_array128(p, o->link_flags, &o->nlink_flags, JBO_PKG_MAX_ITEMS)) {
                set_err(err_buf, err_cap, "output.link_flags must be a string array"); return 0;
            }
        } else {
            set_err(err_buf, err_cap, "unknown field '%s' in output object", key);
            return 0;
        }
        jskip(p);
        if (**p == ',') { ++(*p); continue; }
        if (**p == '}') { ++(*p); break; }
        set_err(err_buf, err_cap, "expected ',' or '}' in output object");
        return 0;
    }
    if (!has_name || !jbo_pkg_is_valid_slug(o->name)) {
        set_err(err_buf, err_cap, "output.name '%s' must be a valid alphanum-or-hyphenated-slug", o->name);
        return 0;
    }
    if (!has_type) {
        set_err(err_buf, err_cap, "output '%s' missing required 'type'", o->name);
        return 0;
    }
    if (o->type != JBO_OUT_SHELL) {
        if (!has_sources || o->nsources == 0) {
            set_err(err_buf, err_cap, "output '%s' (%s) requires non-empty 'sources' array",
                    o->name, jbo_pkg_output_type_name(o->type));
            return 0;
        }
    } else if (!o->command[0]) {
        set_err(err_buf, err_cap, "shell output '%s' requires non-empty 'command'", o->name);
        return 0;
    }
    return 1;
}

int jbo_pkg_load_manifest(const char *manifest_path,
                          JboPkgManifest *out,
                          char *err_buf, size_t err_cap) {
    if (!manifest_path || !out) {
        set_err(err_buf, err_cap, "invalid arguments to jbo_pkg_load_manifest");
        return 0;
    }
    memset(out, 0, sizeof *out);
    extract_dir(manifest_path, out->root_dir, sizeof out->root_dir);

    FILE *f = fopen(manifest_path, "r");
    if (!f) {
        set_err(err_buf, err_cap, "cannot open manifest '%s'", manifest_path);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz <= 0 || sz > 1024 * 1024) {
        fclose(f);
        set_err(err_buf, err_cap, "manifest '%s' is empty or too large", manifest_path);
        return 0;
    }
    fseek(f, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); set_err(err_buf, err_cap, "OOM reading manifest"); return 0; }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[got] = 0;

    const char *p = buf;
    int has_name = 0, has_author = 0, has_outputs = 0;
    jskip(&p);
    if (*p != '{') {
        set_err(err_buf, err_cap, "manifest root must be a JSON object");
        free(buf);
        return 0;
    }
    ++p;
    jskip(&p);
    if (*p == '}') {
        set_err(err_buf, err_cap, "manifest cannot be empty");
        free(buf);
        return 0;
    }
    for (;;) {
        char key[64];
        if (!jparse_str(&p, key, sizeof key)) {
            set_err(err_buf, err_cap, "expected JSON key in manifest");
            free(buf);
            return 0;
        }
        jskip(&p);
        if (*p != ':') {
            set_err(err_buf, err_cap, "expected ':' after key '%s'", key);
            free(buf);
            return 0;
        }
        ++p;
        if (!strcmp(key, "name")) {
            if (!jparse_str(&p, out->name, sizeof out->name)) {
                set_err(err_buf, err_cap, "manifest 'name' must be a string");
                free(buf);
                return 0;
            }
            has_name = 1;
        } else if (!strcmp(key, "author")) {
            if (!jparse_str(&p, out->author, sizeof out->author)) {
                set_err(err_buf, err_cap, "manifest 'author' must be a string");
                free(buf);
                return 0;
            }
            has_author = 1;
        } else if (!strcmp(key, "version")) {
            if (!jparse_str(&p, out->version, sizeof out->version)) {
                set_err(err_buf, err_cap, "manifest 'version' must be a string (decoration only)");
                free(buf);
                return 0;
            }
        } else if (!strcmp(key, "description")) {
            if (!jparse_str(&p, out->description, sizeof out->description)) {
                set_err(err_buf, err_cap, "manifest 'description' must be a string");
                free(buf);
                return 0;
            }
        } else if (!strcmp(key, "dependencies")) {
            jskip(&p);
            if (*p != '{') {
                set_err(err_buf, err_cap, "manifest 'dependencies' must be an object");
                free(buf);
                return 0;
            }
            ++p;
            jskip(&p);
            if (*p != '}') {
                for (;;) {
                    if (out->ndeps >= JBO_PKG_MAX_DEPS) {
                        set_err(err_buf, err_cap, "too many dependencies (max %d)", JBO_PKG_MAX_DEPS);
                        free(buf);
                        return 0;
                    }
                    JboPkgDep *d = &out->deps[out->ndeps];
                    memset(d, 0, sizeof *d);
                    snprintf(d->branch, sizeof d->branch, "main");
                    if (!jparse_str(&p, d->coord, sizeof d->coord)) {
                        set_err(err_buf, err_cap, "dependency key must be a string");
                        free(buf);
                        return 0;
                    }
                    jskip(&p);
                    if (*p != ':') {
                        set_err(err_buf, err_cap, "expected ':' after dependency '%s'", d->coord);
                        free(buf);
                        return 0;
                    }
                    ++p;
                    jskip(&p);
                    if (*p != '{') {
                        set_err(err_buf, err_cap, "dependency '%s' must be an object { \"branch\": ..., \"checkout\": ... }", d->coord);
                        free(buf);
                        return 0;
                    }
                    ++p;
                    jskip(&p);
                    if (*p != '}') {
                        for (;;) {
                            char dk[32];
                            if (!jparse_str(&p, dk, sizeof dk)) {
                                set_err(err_buf, err_cap, "expected key in dependency '%s' object", d->coord);
                                free(buf);
                                return 0;
                            }
                            jskip(&p);
                            if (*p != ':') {
                                set_err(err_buf, err_cap, "expected ':' after '%s' in dependency '%s'", dk, d->coord);
                                free(buf);
                                return 0;
                            }
                            ++p;
                            if (!strcmp(dk, "branch")) {
                                if (!jparse_str(&p, d->branch, sizeof d->branch) || !d->branch[0]) {
                                    set_err(err_buf, err_cap, "dependency '%s' branch must be a non-empty string", d->coord);
                                    free(buf);
                                    return 0;
                                }
                            } else if (!strcmp(dk, "checkout")) {
                                if (!jparse_str(&p, d->checkout, sizeof d->checkout)) {
                                    set_err(err_buf, err_cap, "dependency '%s' checkout must be a string", d->coord);
                                    free(buf);
                                    return 0;
                                }
                            } else if (!strcmp(dk, "version")) {
                                if (!jparse_str(&p, d->version, sizeof d->version)) {
                                    set_err(err_buf, err_cap, "dependency '%s' version must be a string (decoration only)", d->coord);
                                    free(buf);
                                    return 0;
                                }
                            } else {
                                set_err(err_buf, err_cap, "unknown field '%s' in dependency '%s'", dk, d->coord);
                                free(buf);
                                return 0;
                            }
                            jskip(&p);
                            if (*p == ',') { ++p; continue; }
                            if (*p == '}') break;
                            set_err(err_buf, err_cap, "expected ',' or '}' in dependency '%s'", d->coord);
                            free(buf);
                            return 0;
                        }
                    }
                    ++p;
                    ++out->ndeps;
                    jskip(&p);
                    if (*p == ',') { ++p; continue; }
                    if (*p == '}') break;
                    set_err(err_buf, err_cap, "expected ',' or '}' in dependencies");
                    free(buf);
                    return 0;
                }
            }
            ++p;
        } else if (!strcmp(key, "outputs")) {
            jskip(&p);
            if (*p != '[') {
                set_err(err_buf, err_cap, "manifest 'outputs' must be an array");
                free(buf);
                return 0;
            }
            ++p;
            jskip(&p);
            if (*p != ']') {
                for (;;) {
                    if (out->noutputs >= JBO_PKG_MAX_OUTPUTS) {
                        set_err(err_buf, err_cap, "too many outputs (max %d)", JBO_PKG_MAX_OUTPUTS);
                        free(buf);
                        return 0;
                    }
                    if (!parse_output_obj(&p, &out->outputs[out->noutputs], err_buf, err_cap)) {
                        free(buf);
                        return 0;
                    }
                    ++out->noutputs;
                    jskip(&p);
                    if (*p == ',') { ++p; continue; }
                    if (*p == ']') break;
                    set_err(err_buf, err_cap, "expected ',' or ']' in outputs");
                    free(buf);
                    return 0;
                }
            }
            ++p;
            has_outputs = 1;
        } else {
            set_err(err_buf, err_cap, "unknown manifest field '%s'", key);
            free(buf);
            return 0;
        }
        jskip(&p);
        if (*p == ',') { ++p; continue; }
        if (*p == '}') { ++p; break; }
        set_err(err_buf, err_cap, "expected ',' or '}' in manifest");
        free(buf);
        return 0;
    }
    free(buf);

    if (!has_name || !jbo_pkg_is_valid_slug(out->name)) {
        set_err(err_buf, err_cap, "manifest 'name' ('%s') must match alphanum-or-hyphenated-slug", out->name);
        return 0;
    }
    if (!has_author || !out->author[0]) {
        set_err(err_buf, err_cap, "manifest requires non-empty 'author'");
        return 0;
    }
    if (!jbo_pkg_looks_like_email(out->author)) {
        add_warn(out, "author '%s' SHOULD be an email address", out->author);
    }
    if (!has_outputs || out->noutputs == 0) {
        set_err(err_buf, err_cap, "manifest requires non-empty 'outputs' array");
        return 0;
    }

    /* Validate every source entry for program / library / script outputs */
    for (size_t i = 0; i < out->noutputs; ++i) {
        const JboPkgOutput *o = &out->outputs[i];
        if (o->type == JBO_OUT_SHELL) continue;
        for (size_t j = 0; j < o->nsources; ++j) {
            if (!path_exists_valid_source(out->root_dir, o->sources[j])) {
                set_err(err_buf, err_cap,
                        "output '%s' source '%s' does not exist or is an empty directory",
                        o->name, o->sources[j]);
                return 0;
            }
        }
    }
    return 1;
}

static void mkdir_p(const char *path) {
    char cmd[1024];
    snprintf(cmd, sizeof cmd, "mkdir -p \"%s\"", path);
    int rc = system(cmd);
    (void)rc;
}

int jbo_pkg_cache_dir(char *out, size_t cap) {
    const char *env = getenv("JBO_PKG_CACHE");
    if (env && env[0]) {
        snprintf(out, cap, "%s", env);
        return 1;
    }
    const char *home = getenv("HOME");
    if (home && home[0]) {
        snprintf(out, cap, "%s/.cache/jbocc/pkg", home);
        return 1;
    }
    snprintf(out, cap, ".jbocc-pkg-cache");
    return 1;
}

int jbo_pkg_fetch_dep(const char *coord, const char *branch, const char *checkout,
                      const char *repo_url_override,
                      char *out_local_dir, size_t dir_cap,
                      char *out_commit, size_t commit_cap,
                      char *err_buf, size_t err_cap) {
    char site[128], provider[128], pkg[128], pbranch[128], pcheckout[64];
    if (!jbo_pkg_parse_coord(coord, site, sizeof site, provider, sizeof provider, pkg, sizeof pkg,
                             pbranch, sizeof pbranch, pcheckout, sizeof pcheckout)) {
        set_err(err_buf, err_cap, "invalid package coordinate '%s' (expected <site>/<provider>/<pkg>[@<branch>[#<checkout>]])", coord);
        return 0;
    }
    const char *use_branch = (branch && branch[0]) ? branch : (pbranch[0] ? pbranch : "main");
    const char *use_checkout = (checkout && checkout[0]) ? checkout : pcheckout;
    const char *cache_key = (use_checkout && use_checkout[0]) ? use_checkout : "head";

    char cache[512];
    jbo_pkg_cache_dir(cache, sizeof cache);
    char dest[768];
    snprintf(dest, sizeof dest, "%s/%s/%s/%s/%s/%s", cache, site, provider, pkg, use_branch, cache_key);

    struct stat st;
    if (stat(dest, &st) != 0 || !S_ISDIR(st.st_mode)) {
        char parent[768];
        snprintf(parent, sizeof parent, "%s/%s/%s/%s/%s", cache, site, provider, pkg, use_branch);
        mkdir_p(parent);
        char url[512];
        if (repo_url_override && repo_url_override[0])
            snprintf(url, sizeof url, "%s", repo_url_override);
        else
            snprintf(url, sizeof url, "https://%s/%s/%s.git", site, provider, pkg);
        char cmd[1536];
        /* Full clone of the target branch so ancestry check works when checkout is specified. */
        if (use_checkout && use_checkout[0])
            snprintf(cmd, sizeof cmd, "git clone --single-branch --branch \"%s\" \"%s\" \"%s\" >/dev/null 2>&1",
                     use_branch, url, dest);
        else
            snprintf(cmd, sizeof cmd, "git clone --depth 1 --single-branch --branch \"%s\" \"%s\" \"%s\" >/dev/null 2>&1",
                     use_branch, url, dest);
        if (system(cmd) != 0) {
            set_err(err_buf, err_cap, "git clone failed for '%s' branch '%s' (%s)", coord, use_branch, url);
            return 0;
        }
        if (use_checkout && use_checkout[0]) {
            char check_cmd[1536];
            snprintf(check_cmd, sizeof check_cmd,
                     "git -C \"%s\" merge-base --is-ancestor \"%s\" HEAD >/dev/null 2>&1",
                     dest, use_checkout);
            if (system(check_cmd) != 0) {
                set_err(err_buf, err_cap,
                        "checkout '%s' is not reachable on branch '%s' of '%s'",
                        use_checkout, use_branch, coord);
                char rm_cmd[1024];
                snprintf(rm_cmd, sizeof rm_cmd, "rm -rf \"%s\"", dest);
                int r = system(rm_cmd); (void)r;
                return 0;
            }
            char co_cmd[1536];
            snprintf(co_cmd, sizeof co_cmd,
                     "git -C \"%s\" checkout --detach \"%s\" >/dev/null 2>&1",
                     dest, use_checkout);
            if (system(co_cmd) != 0) {
                set_err(err_buf, err_cap, "git checkout failed for '%s' at '%s'", coord, use_checkout);
                return 0;
            }
        }
    }
    if (out_local_dir && dir_cap) snprintf(out_local_dir, dir_cap, "%s", dest);
    if (out_commit && commit_cap) {
        out_commit[0] = 0;
        char cmd[1024];
        snprintf(cmd, sizeof cmd, "git -C \"%s\" rev-parse HEAD 2>/dev/null", dest);
        FILE *pp = popen(cmd, "r");
        if (pp) {
            if (fgets(out_commit, (int)commit_cap, pp)) {
                size_t l = strlen(out_commit);
                while (l && isspace((unsigned char)out_commit[l - 1])) out_commit[--l] = 0;
            }
            pclose(pp);
        }
    }
    return 1;
}

int jbo_pkg_write_lock(const char *lock_path, const JboPkgManifest *m) {
    if (!lock_path || !m) return 0;
    FILE *f = fopen(lock_path, "w");
    if (!f) return 0;
    fprintf(f, "{\n  \"lock_version\": 2,\n  \"package\": \"%s\",\n  \"version\": \"%s\",\n  \"dependencies\": [\n",
            m->name, m->version);
    for (size_t i = 0; i < m->ndeps; ++i) {
        fprintf(f, "    { \"coord\": \"%s\", \"branch\": \"%s\", \"checkout\": \"%s\", \"version\": \"%s\" }%s\n",
                m->deps[i].coord,
                m->deps[i].branch[0] ? m->deps[i].branch : "main",
                m->deps[i].checkout,
                m->deps[i].version,
                (i + 1 < m->ndeps) ? "," : "");
    }
    fputs("  ]\n}\n", f);
    fclose(f);
    return 1;
}

int jbo_pkg_cmd_init(const char *dir) {
    char path[768];
    snprintf(path, sizeof path, "%s/jbo.package.json", dir ? dir : ".");
    struct stat st;
    if (stat(path, &st) == 0) {
        fprintf(stderr, "Error: %s already exists\n", path);
        return 1;
    }
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); return 1; }
    fputs("{\n"
          "  \"name\": \"my-jbo-app\",\n"
          "  \"author\": \"you@example.com\",\n"
          "  \"version\": \"0.1.0\",\n"
          "  \"outputs\": [\n"
          "    {\n"
          "      \"name\": \"my-jbo-app\",\n"
          "      \"type\": \"program\",\n"
          "      \"sources\": [\"src/main.jbo\"],\n"
          "      \"c_libs\": [],\n"
          "      \"jbo_deps\": []\n"
          "    }\n"
          "  ]\n"
          "}\n", f);
    fclose(f);
    printf("Initialized %s\n", path);
    return 0;
}

int jbo_pkg_cmd_validate(const char *manifest_path) {
    JboPkgManifest m;
    char err[256];
    if (!jbo_pkg_load_manifest(manifest_path, &m, err, sizeof err)) {
        fprintf(stderr, "Validation error: %s\n", err);
        return 1;
    }
    for (size_t i = 0; i < m.nwarnings; ++i)
        fprintf(stderr, "Warning: %s\n", m.warnings[i]);
    printf("Valid manifest: %s@%s (%zu output%s, %zu dep%s)\n",
           m.name, m.version, m.noutputs, m.noutputs == 1 ? "" : "s",
           m.ndeps, m.ndeps == 1 ? "" : "s");
    return 0;
}

int jbo_pkg_cmd_fetch(const char *manifest_path) {
    JboPkgManifest m;
    char err[256];
    if (!jbo_pkg_load_manifest(manifest_path, &m, err, sizeof err)) {
        fprintf(stderr, "Manifest error: %s\n", err);
        return 1;
    }
    for (size_t i = 0; i < m.ndeps; ++i) {
        char local[768];
        if (!jbo_pkg_fetch_dep(m.deps[i].coord, m.deps[i].branch, m.deps[i].checkout, NULL,
                               local, sizeof local, m.deps[i].checkout, sizeof m.deps[i].checkout,
                               err, sizeof err)) {
            fprintf(stderr, "Fetch error: %s\n", err);
            return 1;
        }
        printf("Fetched %s@%s#%s -> %s\n",
               m.deps[i].coord, m.deps[i].branch, m.deps[i].checkout, local);
    }
    char lock_path[768];
    snprintf(lock_path, sizeof lock_path, "%s/jbo.lock", m.root_dir);
    if (!jbo_pkg_write_lock(lock_path, &m)) {
        fprintf(stderr, "Error: failed to write %s\n", lock_path);
        return 1;
    }
    printf("Wrote %s\n", lock_path);
    return 0;
}

static int run_output(const JboPkgManifest *m, const JboPkgOutput *o,
                      int is_dependency, int allow_shell, int execute_after,
                      const char *jbocc_exe) {
    const char *exe = (jbocc_exe && jbocc_exe[0]) ? jbocc_exe : "jbocc";
    if (o->type == JBO_OUT_SHELL) {
        if (is_dependency && !allow_shell) {
            fprintf(stderr, "Error: refusing to run shell output '%s' from dependency '%s' without --allow-shell\n",
                    o->name, m->name);
            return 1;
        }
        char cmd[1024];
        snprintf(cmd, sizeof cmd, "cd \"%s\" && %s", m->root_dir, o->command);
        printf("[shell:%s] %s\n", o->name, o->command);
        return system(cmd) == 0 ? 0 : 1;
    }
    if (o->type == JBO_OUT_SCRIPT) {
        if (o->nsources == 1 && o->njbo_deps == 0) {
            char cmd[1024];
            snprintf(cmd, sizeof cmd, "\"%s\" --run \"%s/%s\"", exe, m->root_dir, o->sources[0]);
            printf("[script:%s] %s\n", o->name, o->sources[0]);
            return system(cmd) == 0 ? 0 : 1;
        }
        char cmd[4096];
        int pos = snprintf(cmd, sizeof cmd, "cat");
        for (size_t i = 0; i < o->njbo_deps && (size_t)pos < sizeof cmd; ++i) {
            int matched = 0;
            for (size_t k = 0; k < m->noutputs; ++k) {
                if (!strcmp(m->outputs[k].name, o->jbo_deps[i]) && m->outputs[k].type == JBO_OUT_LIBRARY) {
                    matched = 1;
                    for (size_t j = 0; j < m->outputs[k].nsources && (size_t)pos < sizeof cmd; ++j) {
                        pos += snprintf(cmd + pos, sizeof cmd - (size_t)pos,
                                        " \"%s/%s\"", m->root_dir, m->outputs[k].sources[j]);
                    }
                    break;
                }
            }
            if (!matched && path_exists_valid_source(m->root_dir, o->jbo_deps[i])) {
                pos += snprintf(cmd + pos, sizeof cmd - (size_t)pos,
                                " \"%s/%s\"", m->root_dir, o->jbo_deps[i]);
            }
        }
        for (size_t i = 0; i < o->nsources && (size_t)pos < sizeof cmd; ++i) {
            pos += snprintf(cmd + pos, sizeof cmd - (size_t)pos,
                            " \"%s/%s\"", m->root_dir, o->sources[i]);
        }
        pos += snprintf(cmd + pos, sizeof cmd - (size_t)pos, " | \"%s\" --run -", exe);
        printf("[script:%s] %zu source(s), %zu dep(s)\n", o->name, o->nsources, o->njbo_deps);
        return system(cmd) == 0 ? 0 : 1;
    }
    /* program or library */
    char out_dir[768];
    snprintf(out_dir, sizeof out_dir, "%s/.jbo-build", m->root_dir);
    mkdir_p(out_dir);
    char out_file[768];
    if (o->type == JBO_OUT_LIBRARY)
        snprintf(out_file, sizeof out_file, "%s/lib%s.a", out_dir, o->name);
    else
        snprintf(out_file, sizeof out_file, "%s/%s", out_dir, o->name);

    char cmd[2048];
    if (o->type == JBO_OUT_LIBRARY) {
        snprintf(cmd, sizeof cmd, "\"%s\" -c \"%s/%s\" -o \"%s\"",
                 exe, m->root_dir, o->sources[0], out_file);
    } else {
        int pos = snprintf(cmd, sizeof cmd, "\"%s\" \"%s/%s\" -o \"%s\"",
                           exe, m->root_dir, o->sources[0], out_file);
        for (size_t i = 0; i < o->nc_libs && (size_t)pos < sizeof cmd; ++i)
            pos += snprintf(cmd + pos, sizeof cmd - (size_t)pos, " -l%s", o->c_libs[i]);
    }
    printf("[%s:%s] -> %s\n", jbo_pkg_output_type_name(o->type), o->name, out_file);
    if (system(cmd) != 0) return 1;
    if (execute_after && o->type == JBO_OUT_PROGRAM) {
        char rcmd[1024];
        snprintf(rcmd, sizeof rcmd, "\"%s\"", out_file);
        return system(rcmd) == 0 ? 0 : 1;
    }
    return 0;
}

int jbo_pkg_cmd_build(const char *manifest_path, const char *target_name,
                      int allow_shell, const char *jbocc_exe) {
    JboPkgManifest m;
    char err[256];
    if (!jbo_pkg_load_manifest(manifest_path, &m, err, sizeof err)) {
        fprintf(stderr, "Manifest error: %s\n", err);
        return 1;
    }
    int matched = 0;
    for (size_t i = 0; i < m.noutputs; ++i) {
        if (target_name && target_name[0] && strcmp(m.outputs[i].name, target_name) != 0)
            continue;
        matched = 1;
        if (run_output(&m, &m.outputs[i], 0, allow_shell, 0, jbocc_exe) != 0)
            return 1;
    }
    if (!matched) {
        fprintf(stderr, "Error: output target '%s' not found in %s\n",
                target_name ? target_name : "", manifest_path);
        return 1;
    }
    return 0;
}

int jbo_pkg_cmd_run(const char *manifest_path, const char *target_name,
                    int allow_shell, const char *jbocc_exe) {
    JboPkgManifest m;
    char err[256];
    if (!jbo_pkg_load_manifest(manifest_path, &m, err, sizeof err)) {
        fprintf(stderr, "Manifest error: %s\n", err);
        return 1;
    }
    const JboPkgOutput *sel = NULL;
    for (size_t i = 0; i < m.noutputs; ++i) {
        if (!target_name || !target_name[0] || !strcmp(m.outputs[i].name, target_name)) {
            sel = &m.outputs[i];
            break;
        }
    }
    if (!sel) {
        fprintf(stderr, "Error: output target '%s' not found\n", target_name ? target_name : "");
        return 1;
    }
    return run_output(&m, sel, 0, allow_shell, 1, jbocc_exe);
}

int jbo_pkg_is_require_stmt(const char *line) {
    if (!line) return 0;
    if (!strncmp(line, "require", 7) && (!line[7] || isspace((unsigned char)line[7]))) return 1;
    if (!strncmp(line, "sarcu_girzu", 11) && (!line[11] || isspace((unsigned char)line[11]))) return 1;
    return 0;
}

int jbo_pkg_extract_require_coord(const char *line, char *out_coord, size_t cap) {
    if (!jbo_pkg_is_require_stmt(line) || !out_coord || cap == 0) return 0;
    const char *p = line;
    while (*p && !isspace((unsigned char)*p)) ++p;
    while (*p && isspace((unsigned char)*p)) ++p;
    if (!*p) return 0;
    size_t n = 0;
    while (*p && !isspace((unsigned char)*p) && *p != '.' && n + 1 < cap) {
        out_coord[n++] = *p++;
    }
    /* Keep dots inside sitename (e.g. github.com/org/pkg) — re-copy properly */
    p = line;
    while (*p && !isspace((unsigned char)*p)) ++p;
    while (*p && isspace((unsigned char)*p)) ++p;
    n = 0;
    while (*p && !isspace((unsigned char)*p) && n + 1 < cap) out_coord[n++] = *p++;
    while (n > 0 && out_coord[n - 1] == '.') --n;
    out_coord[n] = 0;
    char s[128], pr[128], pk[128], br[128], co[64];
    return jbo_pkg_parse_coord(out_coord, s, sizeof s, pr, sizeof pr, pk, sizeof pk,
                               br, sizeof br, co, sizeof co);
}
