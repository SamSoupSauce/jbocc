#include "cimport.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef JBOCC_HAS_LIBCLANG
#include <clang-c/Index.h>
#endif

static const char *map_c_to_ffi_type(const char *ctype) {
    while (isspace((unsigned char)*ctype)) ++ctype;
    if (strstr(ctype, "const char") && strchr(ctype, '*')) return "str";
    if (strstr(ctype, "char") && strchr(ctype, '*')) return "str";
    if (strstr(ctype, "double")) return "f64";
    if (strstr(ctype, "float")) return "f32";
    if (strstr(ctype, "void") && !strchr(ctype, '*')) return "void";
    if (strstr(ctype, "uint8_t") || strstr(ctype, "unsigned char")) return "u8";
    if (strstr(ctype, "uint16_t") || strstr(ctype, "unsigned short")) return "u16";
    if (strstr(ctype, "uint32_t") || strstr(ctype, "unsigned int")) return "u32";
    if (strstr(ctype, "uint64_t") || strstr(ctype, "size_t") || strstr(ctype, "unsigned long")) return "u64";
    if (strstr(ctype, "int8_t") || strstr(ctype, "signed char")) return "i8";
    if (strstr(ctype, "int16_t") || strstr(ctype, "short")) return "i16";
    if (strstr(ctype, "int64_t") || strstr(ctype, "long long") || strstr(ctype, "ssize_t")) return "i64";
    if (strstr(ctype, "int32_t") || strstr(ctype, "int")) return "i32";
    if (strstr(ctype, "bool") || strstr(ctype, "_Bool")) return "bool";
    if (strchr(ctype, '*')) return "ptr";
    return "f64";
}

static const char *map_c_type(const char *ctype) {
    while (isspace((unsigned char)*ctype)) ++ctype;
    if (strstr(ctype, "const char") && strchr(ctype, '*')) return ".lerfu";
    if (strstr(ctype, "char") && strchr(ctype, '*')) return ".lerfu";
    if (strstr(ctype, "double")) return "f64";
    if (strstr(ctype, "float")) return "f32";
    if (strstr(ctype, "void") && !strchr(ctype, '*')) return "noda";
    if (strstr(ctype, "uint8_t") || strstr(ctype, "unsigned char")) return "u8";
    if (strstr(ctype, "uint16_t") || strstr(ctype, "unsigned short")) return "u16";
    if (strstr(ctype, "uint32_t") || strstr(ctype, "unsigned int")) return "u32";
    if (strstr(ctype, "uint64_t") || strstr(ctype, "size_t") || strstr(ctype, "unsigned long")) return "u64";
    if (strstr(ctype, "int8_t") || strstr(ctype, "signed char")) return "i8";
    if (strstr(ctype, "int16_t") || strstr(ctype, "short")) return "i16";
    if (strstr(ctype, "int64_t") || strstr(ctype, "long long") || strstr(ctype, "ssize_t")) return "i64";
    if (strstr(ctype, "int32_t") || strstr(ctype, "int")) return "i32";
    if (strstr(ctype, "bool") || strstr(ctype, "_Bool")) return "jetnu";
    if (strchr(ctype, '*')) return "u64";
    return "f64";
}

static void derive_pkg_name(const char *header_path, char *out, size_t cap) {
    const char *base = strrchr(header_path, '/');
#ifdef _WIN32
    const char *bs = strrchr(header_path, '\\');
    if (bs && (!base || bs > base)) base = bs;
#endif
    base = base ? base + 1 : header_path;
    size_t n = 0;
    for (const char *p = base; *p && *p != '.' && n + 1 < cap; ++p) {
        if (isalnum((unsigned char)*p) || *p == '_')
            out[n++] = (char)tolower((unsigned char)*p);
        else
            out[n++] = '_';
    }
    if (!n) { strcpy(out, "clib"); return; }
    out[n] = 0;
}

#ifdef JBOCC_HAS_LIBCLANG
static int emit_c_fn_ptr_type(CXType atype, FILE *out) {
    CXType canon = clang_getCanonicalType(atype);
    if (canon.kind != CXType_Pointer) return 0;
    CXType pointee = clang_getPointeeType(canon);
    if (pointee.kind != CXType_FunctionProto && pointee.kind != CXType_FunctionNoProto)
        return 0;
    CXType rt = clang_getResultType(pointee);
    CXString rs = clang_getTypeSpelling(rt);
    const char *rj = map_c_type(clang_getCString(rs));
    fputs("fancu sepi ", out);
    int ncb = clang_getNumArgTypes(pointee);
    for (int j = 0; j < ncb; ++j) {
        CXType pt = clang_getArgType(pointee, j);
        CXString ps = clang_getTypeSpelling(pt);
        if (j > 0) fputs(" e ", out);
        fprintf(out, ".arg%d du %s", j, map_c_type(clang_getCString(ps)));
        clang_disposeString(ps);
    }
    fprintf(out, " jalge %s", rj);
    clang_disposeString(rs);
    return 1;
}

static enum CXChildVisitResult visit_decl(CXCursor cursor, CXCursor parent, CXClientData client_data) {
    (void)parent;
    FILE *out = (FILE *)client_data;
    enum CXCursorKind kind = clang_getCursorKind(cursor);
    if (kind == CXCursor_FunctionDecl) {
        CXString cname = clang_getCursorSpelling(cursor);
        CXType ftype = clang_getCursorType(cursor);
        CXType rtype = clang_getResultType(ftype);
        CXString rstr = clang_getTypeSpelling(rtype);
        const char *fname = clang_getCString(cname);
        const char *ret_jbo = map_c_type(clang_getCString(rstr));
        int nargs = clang_Cursor_getNumArguments(cursor);

        const char *ret_ffi = map_c_to_ffi_type(clang_getCString(rstr));
        fprintf(out, "extern-fn clib %s", fname);
        for (int i = 0; i < nargs; ++i) {
            CXCursor arg = clang_Cursor_getArgument(cursor, i);
            CXType atype = clang_getCursorType(arg);
            CXString astr = clang_getTypeSpelling(atype);
            fprintf(out, " %s", map_c_to_ffi_type(clang_getCString(astr)));
            clang_disposeString(astr);
        }
        fprintf(out, " -> %s.\n", ret_ffi);

        fprintf(out, "fancu .%s sepi ", fname);
        for (int i = 0; i < nargs; ++i) {
            CXCursor arg = clang_Cursor_getArgument(cursor, i);
            CXString aname = clang_getCursorSpelling(arg);
            CXType atype = clang_getCursorType(arg);
            CXString astr = clang_getTypeSpelling(atype);
            const char *an = clang_getCString(aname);
            char fallback[16];
            if (!an || !*an) { snprintf(fallback, sizeof fallback, "arg%d", i); an = fallback; }
            if (i > 0) fputs(" e ", out);
            fprintf(out, ".%s du ", an);
            if (!emit_c_fn_ptr_type(atype, out))
                fputs(map_c_type(clang_getCString(astr)), out);
            clang_disposeString(astr);
            clang_disposeString(aname);
        }
        fprintf(out, " jalge %s gasnu\n", ret_jbo);
        if (!strcmp(ret_jbo, "noda"))
            fputs("    xruti noda.\n", out);
        else if (!strcmp(ret_jbo, ".lerfu"))
            fputs("    cnino .lerfu __ret.\n    xruti __ret.\n", out);
        else
            fputs("    xruti 0.\n", out);
        fputs("fanmo fancu.\n\n", out);

        clang_disposeString(rstr);
        clang_disposeString(cname);
    } else if (kind == CXCursor_StructDecl) {
        CXString sname = clang_getCursorSpelling(cursor);
        const char *sn = clang_getCString(sname);
        if (sn && *sn) {
            fprintf(out, "stura .%s\n", sn);
            int field_count = 0;
            clang_visitChildren(cursor, (CXCursorVisitor)visit_decl, out);
            (void)field_count;
            fputs("fanmo stura.\n\n", out);
        }
        clang_disposeString(sname);
    }
    return CXChildVisit_Continue;
}
#else
static void trim_ws(char *s) {
    size_t len = strlen(s);
    while (len && isspace((unsigned char)s[len - 1])) s[--len] = 0;
    char *p = s;
    while (isspace((unsigned char)*p)) ++p;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

static int parse_fallback_header(const char *header_path, FILE *out) {
    FILE *in = fopen(header_path, "r");
    if (!in) { perror(header_path); return 1; }
    char line[1024];
    int in_block_comment = 0;
    while (fgets(line, sizeof line, in)) {
        /* Strip block comments */
        char clean[1024];
        size_t ci = 0;
        for (size_t i = 0; line[i] && ci + 1 < sizeof clean; ++i) {
            if (in_block_comment) {
                if (line[i] == '*' && line[i + 1] == '/') { in_block_comment = 0; ++i; }
                continue;
            }
            if (line[i] == '/' && line[i + 1] == '*') { in_block_comment = 1; ++i; continue; }
            if (line[i] == '/' && line[i + 1] == '/') break;
            clean[ci++] = line[i];
        }
        clean[ci] = 0;
        trim_ws(clean);
        if (!clean[0] || clean[0] == '#') continue;
        if (!strncmp(clean, "typedef ", 8) || !strncmp(clean, "extern ", 7)) {
            if (!strncmp(clean, "extern ", 7)) memmove(clean, clean + 7, strlen(clean + 7) + 1);
            trim_ws(clean);
        }
        /* Match simple C function prototype: <ret_type> <name>(<params>); */
        char *lp = strchr(clean, '(');
        char *rp = strrchr(clean, ')');
        char *semi = strrchr(clean, ';');
        if (!lp || !rp || !semi || lp > rp || rp > semi) continue;
        *lp = 0;
        *rp = 0;
        char before[512], params[512];
        snprintf(before, sizeof before, "%s", clean);
        snprintf(params, sizeof params, "%s", lp + 1);
        trim_ws(before);
        trim_ws(params);
        /* Extract function name from end of 'before' */
        size_t blen = strlen(before);
        size_t nend = blen;
        size_t nstart = blen;
        while (nstart > 0 && (isalnum((unsigned char)before[nstart - 1]) || before[nstart - 1] == '_'))
            --nstart;
        if (nstart == 0 || nstart == nend) continue;
        char fname[128], rtype[256];
        size_t fl = nend - nstart;
        if (fl >= sizeof fname) continue;
        memcpy(fname, before + nstart, fl); fname[fl] = 0;
        before[nstart] = 0;
        snprintf(rtype, sizeof rtype, "%s", before);
        trim_ws(rtype);
        if (!strcmp(fname, "if") || !strcmp(fname, "while") || !strcmp(fname, "for") || !strcmp(fname, "switch"))
            continue;
        const char *ret_jbo = map_c_type(rtype);
        fprintf(out, "extern-fn clib %s -> %s.\n", fname, map_c_to_ffi_type(rtype));

        fprintf(out, "fancu .%s sepi ", fname);
        if (params[0] && strcmp(params, "void")) {
            int arg_i = 0;
            char *save = params;
            while (*save) {
                /* Split on top-level comma (respecting nested parens for fn pointers) */
                int pdepth = 0;
                char *comma = NULL;
                for (char *cp = save; *cp; ++cp) {
                    if (*cp == '(') ++pdepth;
                    else if (*cp == ')' && pdepth > 0) --pdepth;
                    else if (*cp == ',' && pdepth == 0) { comma = cp; break; }
                }
                char one[256];
                if (comma) {
                    size_t ol = (size_t)(comma - save);
                    if (ol >= sizeof one) ol = sizeof one - 1;
                    memcpy(one, save, ol); one[ol] = 0;
                    save = comma + 1;
                } else {
                    snprintf(one, sizeof one, "%s", save);
                    save += strlen(save);
                }
                trim_ws(one);
                if (!one[0]) continue;
                if (arg_i > 0) fputs(" e ", out);
                /* Check for C function pointer parameter: <ret> (*<name>)(<args>) */
                char *star = strstr(one, "(*");
                if (star) {
                    char *name_end = strchr(star + 2, ')');
                    char *cb_lp = name_end ? strchr(name_end + 1, '(') : NULL;
                    char *cb_rp = cb_lp ? strrchr(cb_lp + 1, ')') : NULL;
                    if (name_end && cb_lp && cb_rp && cb_rp > cb_lp) {
                        *star = 0;
                        *name_end = 0;
                        *cb_rp = 0;
                        char cb_ret[128], cb_name[64], cb_args[192];
                        snprintf(cb_ret, sizeof cb_ret, "%s", one);
                        snprintf(cb_name, sizeof cb_name, "%s", star + 2);
                        snprintf(cb_args, sizeof cb_args, "%s", cb_lp + 1);
                        trim_ws(cb_ret);
                        trim_ws(cb_name);
                        trim_ws(cb_args);
                        if (!cb_name[0]) snprintf(cb_name, sizeof cb_name, "arg%d", arg_i);
                        fprintf(out, ".%s du fancu sepi ", cb_name);
                        if (cb_args[0] && strcmp(cb_args, "void")) {
                            int ci2 = 0;
                            char *cs = cb_args;
                            while (*cs) {
                                char *cc = strchr(cs, ',');
                                char ca[128];
                                if (cc) {
                                    size_t cl = (size_t)(cc - cs);
                                    if (cl >= sizeof ca) cl = sizeof ca - 1;
                                    memcpy(ca, cs, cl); ca[cl] = 0;
                                    cs = cc + 1;
                                } else {
                                    snprintf(ca, sizeof ca, "%s", cs);
                                    cs += strlen(cs);
                                }
                                trim_ws(ca);
                                if (!ca[0]) continue;
                                if (ci2 > 0) fputs(" e ", out);
                                fprintf(out, ".arg%d du %s", ci2, map_c_type(ca));
                                ++ci2;
                            }
                        }
                        fprintf(out, " jalge %s", map_c_type(cb_ret));
                        ++arg_i;
                        continue;
                    }
                }
                size_t olen = strlen(one);
                size_t astart = olen;
                while (astart > 0 && (isalnum((unsigned char)one[astart - 1]) || one[astart - 1] == '_'))
                    --astart;
                char aname[64], atype[192];
                if (astart > 0 && astart < olen && olen - astart < sizeof aname) {
                    memcpy(aname, one + astart, olen - astart);
                    aname[olen - astart] = 0;
                    one[astart] = 0;
                    snprintf(atype, sizeof atype, "%s", one);
                } else {
                    snprintf(aname, sizeof aname, "arg%d", arg_i);
                    snprintf(atype, sizeof atype, "%s", one);
                }
                fprintf(out, ".%s du %s", aname, map_c_type(atype));
                ++arg_i;
            }
        }
        fprintf(out, " jalge %s gasnu\n", ret_jbo);
        if (!strcmp(ret_jbo, "noda"))
            fputs("    xruti noda.\n", out);
        else if (!strcmp(ret_jbo, ".lerfu"))
            fputs("    xruti cnino liste pe lerfu vasru 0.\n", out);
        else
            fputs("    xruti 0.\n", out);
        fputs("fanmo fancu.\n\n", out);
    }
    fclose(in);
    return 0;
}
#endif

int cimport_bind(const char *header_path,
                 const char **c_sources, int nsources,
                 const char *out_prefix) {
    char pkg[64], jbo_path[512], arch_path[512];
    derive_pkg_name(header_path, pkg, sizeof pkg);
    snprintf(jbo_path, sizeof jbo_path, "%s.jbo", out_prefix);
    snprintf(arch_path, sizeof arch_path, "%s.a", out_prefix);

    FILE *out = fopen(jbo_path, "w");
    if (!out) { perror(jbo_path); return 1; }
    fprintf(out, "# Auto-generated C wrapper for %s (lib%s)\n", header_path, pkg);
    fprintf(out, "girzu .c .%s.\n", pkg);
    fprintf(out, "load-lib %s \"lib%s.so\".\n\n", pkg, pkg);

#ifdef JBOCC_HAS_LIBCLANG
    CXIndex idx = clang_createIndex(0, 0);
    CXTranslationUnit tu = clang_parseTranslationUnit(
        idx, header_path, NULL, 0, NULL, 0, CXTranslationUnit_None);
    if (!tu) {
        fprintf(stderr, "Error: libclang failed to parse %s\n", header_path);
        clang_disposeIndex(idx);
        fclose(out);
        return 1;
    }
    CXCursor root = clang_getTranslationUnitCursor(tu);
    clang_visitChildren(root, visit_decl, out);
    clang_disposeTranslationUnit(tu);
    clang_disposeIndex(idx);
#else
    if (parse_fallback_header(header_path, out) != 0) {
        fclose(out);
        return 1;
    }
#endif
    fclose(out);
    printf("Generated %s\n", jbo_path);

    if (nsources > 0) {
        const char *cc = getenv("JBOCC_CC");
        if (!cc || !*cc) cc = "cc";
        char ar_cmd[2048];
        int pos = snprintf(ar_cmd, sizeof ar_cmd, "ar rcs \"%s\"", arch_path);
        char obj_paths[32][512];
        if (nsources > 32) {
            fputs("Error: too many C sources for --bind-c (max 32)\n", stderr);
            return 1;
        }
        for (int i = 0; i < nsources; ++i) {
            snprintf(obj_paths[i], sizeof obj_paths[i], "%s_%d.o", out_prefix, i);
            char cc_cmd[1024];
            snprintf(cc_cmd, sizeof cc_cmd, "%s -c \"%s\" -o \"%s\"", cc, c_sources[i], obj_paths[i]);
            if (system(cc_cmd) != 0) {
                fprintf(stderr, "Error: failed compiling %s\n", c_sources[i]);
                return 1;
            }
            pos += snprintf(ar_cmd + pos, sizeof ar_cmd - (size_t)pos, " \"%s\"", obj_paths[i]);
        }
        if (system(ar_cmd) != 0) {
            fprintf(stderr, "Error: failed creating archive %s\n", arch_path);
            return 1;
        }
        for (int i = 0; i < nsources; ++i) remove(obj_paths[i]);
        printf("Generated %s\n", arch_path);
    }
    return 0;
}
