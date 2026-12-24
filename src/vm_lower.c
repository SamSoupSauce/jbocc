#include "vm_lower.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_FUNCS   = 128,
    MAX_CONSTS  = 512,
    MAX_LIBS    = 32,
    MAX_BINDS   = 256,
    MAX_LOCALS  = 64,
    MAX_GLOBALS = 128,
    MAX_INSNS   = 1024
};

typedef struct {
    char name[64];
} Sym;

typedef struct {
    JboVmInsn insns[MAX_INSNS];
    size_t ncode;
    size_t nargs;
    Sym locals[MAX_LOCALS];
    size_t nlocals;
    char name[64];
    JboValueKind ret_type;
} BuildFunc;

struct JboVmModule {
    JboVmProgram prog;
    JboVmFunc funcs[MAX_FUNCS];
    BuildFunc bfuncs[MAX_FUNCS];
    size_t nfuncs;
    JboValue consts[MAX_CONSTS];
    char *strs[MAX_CONSTS];
    size_t nconsts;
    size_t nstrs;
    JboVmLib libs[MAX_LIBS];
    size_t nlibs;
    JboVmBind binds[MAX_BINDS];
    size_t nbinds;
    Sym globals[MAX_GLOBALS];
    size_t nglobals;
    char err[256];
};

static char *dup_str(JboVmModule *m, const char *s) {
    if (m->nstrs >= MAX_CONSTS) return NULL;
    size_t n = strlen(s);
    char *d = malloc(n + 1);
    if (!d) return NULL;
    memcpy(d, s, n + 1);
    m->strs[m->nstrs++] = d;
    return d;
}

static int add_const(JboVmModule *m, JboValue v) {
    if (m->nconsts >= MAX_CONSTS) return -1;
    m->consts[m->nconsts] = v;
    return (int)m->nconsts++;
}

static int emit(BuildFunc *f, uint8_t op, int32_t a) {
    if (f->ncode >= MAX_INSNS) return 0;
    f->insns[f->ncode++] = (JboVmInsn){op, a};
    return 1;
}

static int find_or_add_local(BuildFunc *f, const char *name, int add) {
    for (size_t i = 0; i < f->nlocals; ++i)
        if (!strcmp(f->locals[i].name, name)) return (int)i;
    if (!add || f->nlocals >= MAX_LOCALS) return -1;
    snprintf(f->locals[f->nlocals].name, sizeof f->locals[0].name, "%s", name);
    return (int)f->nlocals++;
}

static int find_or_add_global(JboVmModule *m, const char *name, int add) {
    for (size_t i = 0; i < m->nglobals; ++i)
        if (!strcmp(m->globals[i].name, name)) return (int)i;
    if (!add || m->nglobals >= MAX_GLOBALS) return -1;
    snprintf(m->globals[m->nglobals].name, sizeof m->globals[0].name, "%s", name);
    return (int)m->nglobals++;
}

static int find_bind(const JboVmModule *m, const char *alias) {
    for (size_t i = 0; i < m->nbinds; ++i)
        if (!strcmp(m->binds[i].alias, alias)) return (int)i;
    return -1;
}

static int find_func(const JboVmModule *m, const char *name) {
    for (size_t i = 0; i < m->nfuncs; ++i)
        if (!strcmp(m->bfuncs[i].name, name)) return (int)i;
    return -1;
}

static JboValueKind parse_kind(const char *s) {
    if (!strcmp(s, "void") || !strcmp(s, "noda")) return JBO_VAL_VOID;
    if (!strcmp(s, "i8"))   return JBO_VAL_I8;
    if (!strcmp(s, "i16"))  return JBO_VAL_I16;
    if (!strcmp(s, "i32"))  return JBO_VAL_I32;
    if (!strcmp(s, "i64") || !strcmp(s, "namcu")) return JBO_VAL_I64;
    if (!strcmp(s, "u8"))   return JBO_VAL_U8;
    if (!strcmp(s, "u16"))  return JBO_VAL_U16;
    if (!strcmp(s, "u32"))  return JBO_VAL_U32;
    if (!strcmp(s, "u64"))  return JBO_VAL_U64;
    if (!strcmp(s, "f32"))  return JBO_VAL_F32;
    if (!strcmp(s, "f64"))  return JBO_VAL_F64;
    if (!strcmp(s, "bool")) return JBO_VAL_BOOL;
    if (!strcmp(s, "str") || !strcmp(s, "lerfu")) return JBO_VAL_STR;
    if (!strcmp(s, "ptr"))  return JBO_VAL_PTR;
    return JBO_VAL_I64;
}

static void skip_ws(const char **p) {
    while (**p && isspace((unsigned char)**p)) ++(*p);
}

static const char *lower_expr(JboVmModule *m, BuildFunc *f, const char **p, int is_top);

static int is_ident_char(char c) {
    return isalnum((unsigned char)c) || c == '_' || c == '.';
}

static const char *lower_primary(JboVmModule *m, BuildFunc *f, const char **p, int is_top) {
    skip_ws(p);
    if (**p == '(') {
        ++(*p);
        const char *e = lower_expr(m, f, p, is_top);
        if (e) return e;
        skip_ws(p);
        if (**p != ')') return "expected ')'";
        ++(*p);
        return NULL;
    }
    if (**p == '"') {
        ++(*p);
        const char *start = *p;
        while (**p && **p != '"') ++(*p);
        if (**p != '"') return "unterminated string";
        size_t len = (size_t)(*p - start);
        char *buf = malloc(len + 1);
        if (!buf) return "out of memory";
        memcpy(buf, start, len); buf[len] = 0;
        if (m->nstrs >= MAX_CONSTS) { free(buf); return "too many strings"; }
        m->strs[m->nstrs++] = buf;
        ++(*p);
        int ci = add_const(m, jbo_val_str(buf));
        if (ci < 0 || !emit(f, VM_PUSH_CONST, ci)) return "bytecode overflow";
        return NULL;
    }
    if (isdigit((unsigned char)**p) || (**p == '-' && isdigit((unsigned char)(*p)[1]))) {
        char *end = NULL;
        const char *s = *p;
        int is_f = 0;
        if (*s == '-') ++s;
        while (isdigit((unsigned char)*s)) ++s;
        if (*s == '.') is_f = 1;
        if (is_f) {
            double d = strtod(*p, &end);
            *p = end;
            int ci = add_const(m, jbo_val_f64(d));
            if (ci < 0 || !emit(f, VM_PUSH_CONST, ci)) return "bytecode overflow";
        } else {
            long long v = strtoll(*p, &end, 10);
            *p = end;
            int ci = add_const(m, jbo_val_i64((int64_t)v));
            if (ci < 0 || !emit(f, VM_PUSH_CONST, ci)) return "bytecode overflow";
        }
        return NULL;
    }
    if (!is_ident_char(**p)) return "unexpected token in expression";
    char id[64]; size_t n = 0;
    while (is_ident_char(**p) && n + 1 < sizeof id) id[n++] = *(*p)++;
    id[n] = 0;
    if (!strcmp(id, "null")) {
        int ci = add_const(m, jbo_val_c_ptr(NULL));
        if (ci < 0 || !emit(f, VM_PUSH_CONST, ci)) return "bytecode overflow";
        return NULL;
    }
    skip_ws(p);
    if (**p == '(') {
        ++(*p);
        skip_ws(p);
        size_t nargs = 0;
        if (**p != ')') {
            for (;;) {
                const char *e = lower_expr(m, f, p, is_top);
                if (e) return e;
                ++nargs;
                skip_ws(p);
                if (**p == ',') { ++(*p); continue; }
                if (**p == ')') break;
                return "expected ',' or ')'";
            }
        }
        ++(*p);
        if (!strcmp(id, "ffi_alloc")) {
            if (nargs != 1) return "ffi_alloc expects 1 argument";
            if (!emit(f, VM_ALLOC, 0)) return "bytecode overflow";
            return NULL;
        }
        if (!strcmp(id, "ffi_free")) {
            if (nargs != 1) return "ffi_free expects 1 argument";
            if (!emit(f, VM_FREE, 0)) return "bytecode overflow";
            return NULL;
        }
        if (!strcmp(id, "ffi_read_i32")) {
            if (nargs != 2) return "ffi_read_i32 expects 2 arguments";
            if (!emit(f, VM_MEM_READ, JBO_VAL_I32)) return "bytecode overflow";
            return NULL;
        }
        if (!strcmp(id, "ffi_write_i32")) {
            if (nargs != 3) return "ffi_write_i32 expects 3 arguments";
            if (!emit(f, VM_MEM_WRITE, JBO_VAL_I32)) return "bytecode overflow";
            return NULL;
        }
        if (!strcmp(id, "ffi_read_f32")) {
            if (nargs != 2) return "ffi_read_f32 expects 2 arguments";
            if (!emit(f, VM_MEM_READ, JBO_VAL_F32)) return "bytecode overflow";
            return NULL;
        }
        if (!strcmp(id, "ffi_write_f32")) {
            if (nargs != 3) return "ffi_write_f32 expects 3 arguments";
            if (!emit(f, VM_MEM_WRITE, JBO_VAL_F32)) return "bytecode overflow";
            return NULL;
        }
        if (!strcmp(id, "ffi_write_str")) {
            if (nargs != 3) return "ffi_write_str expects 3 arguments";
            if (!emit(f, VM_MEM_WRITE, JBO_VAL_STR)) return "bytecode overflow";
            return NULL;
        }
        if (!strcmp(id, "ffi_read_ptr")) {
            if (nargs != 2) return "ffi_read_ptr expects 2 arguments";
            if (!emit(f, VM_MEM_READ, JBO_VAL_PTR)) return "bytecode overflow";
            return NULL;
        }
        if (!strcmp(id, "ffi_write_ptr")) {
            if (nargs != 3) return "ffi_write_ptr expects 3 arguments";
            if (!emit(f, VM_MEM_WRITE, JBO_VAL_PTR)) return "bytecode overflow";
            return NULL;
        }
        int bi = find_bind(m, id);
        if (bi >= 0) {
            if (!emit(f, VM_FFI_CALL, bi)) return "bytecode overflow";
            return NULL;
        }
        int fi = find_func(m, id);
        if (fi >= 0) {
            if (!emit(f, VM_CALL, fi)) return "bytecode overflow";
            return NULL;
        }
        return "unknown function";
    }
    if (!is_top) {
        int li = find_or_add_local(f, id, 0);
        if (li >= 0) {
            if (!emit(f, VM_LOAD, li)) return "bytecode overflow";
            return NULL;
        }
    }
    int gi = find_or_add_global(m, id, 0);
    if (gi >= 0) {
        if (!emit(f, VM_LOAD_G, gi)) return "bytecode overflow";
        return NULL;
    }
    return "unknown variable";
}

static const char *lower_mul(JboVmModule *m, BuildFunc *f, const char **p, int is_top) {
    const char *e = lower_primary(m, f, p, is_top);
    if (e) return e;
    for (;;) {
        skip_ws(p);
        char op = **p;
        if (op != '*' && op != '/' && op != '%') break;
        ++(*p);
        e = lower_primary(m, f, p, is_top);
        if (e) return e;
        uint8_t vm_op = op == '*' ? VM_MUL : op == '/' ? VM_DIV : VM_MOD;
        if (!emit(f, vm_op, 0)) return "bytecode overflow";
    }
    return NULL;
}

static const char *lower_add(JboVmModule *m, BuildFunc *f, const char **p, int is_top) {
    const char *e = lower_mul(m, f, p, is_top);
    if (e) return e;
    for (;;) {
        skip_ws(p);
        char op = **p;
        if (op != '+' && op != '-') break;
        ++(*p);
        e = lower_mul(m, f, p, is_top);
        if (e) return e;
        if (!emit(f, op == '+' ? VM_ADD : VM_SUB, 0)) return "bytecode overflow";
    }
    return NULL;
}

static const char *lower_expr(JboVmModule *m, BuildFunc *f, const char **p, int is_top) {
    const char *e = lower_add(m, f, p, is_top);
    if (e) return e;
    for (;;) {
        skip_ws(p);
        uint8_t vm_op = 0;
        if (!strncmp(*p, "==", 2)) { vm_op = VM_EQ; *p += 2; }
        else if (!strncmp(*p, "!=", 2)) { vm_op = VM_NE; *p += 2; }
        else if (!strncmp(*p, "<=", 2)) { vm_op = VM_LE; *p += 2; }
        else if (!strncmp(*p, ">=", 2)) { vm_op = VM_GE; *p += 2; }
        else if (**p == '<') { vm_op = VM_LT; ++(*p); }
        else if (**p == '>') { vm_op = VM_GT; ++(*p); }
        else break;
        e = lower_add(m, f, p, is_top);
        if (e) return e;
        if (!emit(f, vm_op, 0)) return "bytecode overflow";
    }
    return NULL;
}

static const char *lower_stmt(JboVmModule *m, BuildFunc *f, const char *line, int is_top) {
    const char *p = line;
    skip_ws(&p);
    if (!*p || *p == '#') return NULL;
    if (!strncmp(p, "cusku ", 6)) {
        p += 6;
        const char *e = lower_expr(m, f, &p, is_top);
        if (e) return e;
        if (!emit(f, VM_PRINT, 0)) return "bytecode overflow";
        return NULL;
    }
    if (!strncmp(p, "xruti", 5) && (!p[5] || isspace((unsigned char)p[5]))) {
        p += 5;
        skip_ws(&p);
        if (*p && strcmp(p, "noda")) {
            const char *e = lower_expr(m, f, &p, is_top);
            if (e) return e;
        }
        if (!emit(f, VM_RET, 0)) return "bytecode overflow";
        return NULL;
    }
    /* Check assignment: ident = expr */
    const char *eq = strchr(p, '=');
    if (eq && eq[1] != '=' && (eq == p || (eq[-1] != '!' && eq[-1] != '<' && eq[-1] != '>'))) {
        char lhs[64]; size_t n = 0;
        const char *q = p;
        while (q < eq && is_ident_char(*q) && n + 1 < sizeof lhs) lhs[n++] = *q++;
        lhs[n] = 0;
        while (q < eq && isspace((unsigned char)*q)) ++q;
        if (q == eq && n > 0) {
            p = eq + 1;
            const char *e = lower_expr(m, f, &p, is_top);
            if (e) return e;
            if (is_top) {
                int gi = find_or_add_global(m, lhs, 1);
                if (gi < 0 || !emit(f, VM_STORE_G, gi)) return "bytecode overflow";
            } else {
                int li = find_or_add_local(f, lhs, 1);
                if (li < 0 || !emit(f, VM_STORE, li)) return "bytecode overflow";
            }
            return NULL;
        }
    }
    /* Expression statement (e.g. FFI call) */
    const char *e = lower_expr(m, f, &p, is_top);
    if (e) return e;
    /* If it's a non-void call, we can leave stack clean or let VM_RET handle it;
     * for void FFI calls, nothing is pushed. */
    return NULL;
}

const char *jbo_vm_compile(const char *source, JboVmModule **out_mod) {
    JboVmModule *m = calloc(1, sizeof *m);
    if (!m) return "out of memory";
    /* Reserve func 0 for top-level entry */
    snprintf(m->bfuncs[0].name, sizeof m->bfuncs[0].name, "__entry");
    m->nfuncs = 1;
    BuildFunc *cur = &m->bfuncs[0];
    int in_fn = 0;
    struct { int kind; size_t start_pc, jz_pc; int var_idx; int is_top; } cf[32];
    size_t ncf = 0;

    char *copy = malloc(strlen(source) + 1);
    if (!copy) { free(m); return "out of memory"; }
    strcpy(copy, source);

    char *line = copy;
    while (line && *line) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        while (*line && isspace((unsigned char)*line)) ++line;
        size_t len = strlen(line);
        while (len && (line[len - 1] == '\r' || isspace((unsigned char)line[len - 1]))) line[--len] = 0;
        if (len && line[len - 1] == '.') line[--len] = 0;

        if (!*line || *line == '#') {
            line = nl ? nl + 1 : NULL;
            continue;
        }
        if (!strncmp(line, "cpacu_sorcu ", 12)) {
            char alias[64], path[256];
            if (sscanf(line + 12, "%63s \"%255[^\"]\"", alias, path) != 2) {
                snprintf(m->err, sizeof m->err, "invalid cpacu_sorcu");
                goto fail;
            }
            if (m->nlibs >= MAX_LIBS) { snprintf(m->err, sizeof m->err, "too many libs"); goto fail; }
            m->libs[m->nlibs].alias = dup_str(m, alias);
            m->libs[m->nlibs].path = dup_str(m, path);
            ++m->nlibs;
        } else if (!strncmp(line, "bartu_fancu ", 12)) {
            if (m->nbinds >= MAX_BINDS) { snprintf(m->err, sizeof m->err, "too many binds"); goto fail; }
            JboVmBind *b = &m->binds[m->nbinds++];
            char lib[64], sym[128], rest[256] = {0};
            if (sscanf(line + 12, "%63s %127s %255[^\n]", lib, sym, rest) < 2) {
                snprintf(m->err, sizeof m->err, "invalid bartu_fancu");
                goto fail;
            }
            b->alias = dup_str(m, sym);
            b->lib = dup_str(m, lib);
            b->symbol = dup_str(m, sym);
            b->ret = JBO_VAL_VOID;
            char *arrow = strstr(rest, "->");
            if (arrow) {
                *arrow = 0;
                char rtype[64];
                if (sscanf(arrow + 2, "%63s", rtype) == 1) b->ret = parse_kind(rtype);
            }
            char *tok = strtok(rest, " \t");
            while (tok && b->nargs < 8) {
                b->args[b->nargs++] = parse_kind(tok);
                tok = strtok(NULL, " \t");
            }
        } else if (!strncmp(line, "fancu ", 6)) {
            if (in_fn || m->nfuncs >= MAX_FUNCS) { snprintf(m->err, sizeof m->err, "invalid fancu"); goto fail; }
            cur = &m->bfuncs[m->nfuncs++];
            char *lp = strchr(line + 6, '(');
            char *rp = lp ? strchr(lp, ')') : NULL;
            if (!lp || !rp) { snprintf(m->err, sizeof m->err, "invalid fancu signature"); goto fail; }
            *lp = 0; *rp = 0;
            sscanf(line + 6, "%63s", cur->name);
            char *tok = strtok(lp + 1, ", \t");
            while (tok && cur->nlocals < MAX_LOCALS) {
                snprintf(cur->locals[cur->nlocals++].name, sizeof cur->locals[0].name, "%s", tok);
                ++cur->nargs;
                tok = strtok(NULL, ", \t");
            }
            in_fn = 1;
        } else if (!strcmp(line, "fanmo fancu")) {
            if (!in_fn) { snprintf(m->err, sizeof m->err, "unmatched fanmo fancu"); goto fail; }
            if (cur->ncode == 0 || cur->insns[cur->ncode - 1].op != VM_RET)
                emit(cur, VM_RET, 0);
            cur = &m->bfuncs[0];
            in_fn = 0;
        } else if (!strncmp(line, "ganai ", 6)) {
            if (ncf >= 32) { snprintf(m->err, sizeof m->err, "control flow too deep"); goto fail; }
            const char *p = line + 6;
            const char *e = lower_expr(m, cur, &p, !in_fn);
            if (e) { snprintf(m->err, sizeof m->err, "%s", e); goto fail; }
            cf[ncf].kind = 0;
            cf[ncf].jz_pc = cur->ncode;
            ++ncf;
            if (!emit(cur, VM_JZ, 0)) { snprintf(m->err, sizeof m->err, "bytecode overflow"); goto fail; }
        } else if (!strcmp(line, "nago")) {
            if (!ncf || cf[ncf - 1].kind != 0) { snprintf(m->err, sizeof m->err, "unmatched nago"); goto fail; }
            size_t jmp_pc = cur->ncode;
            if (!emit(cur, VM_JMP, 0)) { snprintf(m->err, sizeof m->err, "bytecode overflow"); goto fail; }
            cur->insns[cf[ncf - 1].jz_pc].a = (int32_t)cur->ncode;
            cf[ncf - 1].jz_pc = jmp_pc;
        } else if (!strcmp(line, "fanmo ganai")) {
            if (!ncf || cf[ncf - 1].kind != 0) { snprintf(m->err, sizeof m->err, "unmatched fanmo ganai"); goto fail; }
            --ncf;
            cur->insns[cf[ncf].jz_pc].a = (int32_t)cur->ncode;
        } else if (!strncmp(line, "cabna ", 6)) {
            if (ncf >= 32) { snprintf(m->err, sizeof m->err, "control flow too deep"); goto fail; }
            char *gas = strstr(line + 6, " gasnu");
            if (gas) *gas = 0;
            cf[ncf].kind = 1;
            cf[ncf].start_pc = cur->ncode;
            const char *p = line + 6;
            const char *e = lower_expr(m, cur, &p, !in_fn);
            if (e) { snprintf(m->err, sizeof m->err, "%s", e); goto fail; }
            cf[ncf].jz_pc = cur->ncode;
            ++ncf;
            if (!emit(cur, VM_JZ, 0)) { snprintf(m->err, sizeof m->err, "bytecode overflow"); goto fail; }
        } else if (!strcmp(line, "fanmo cabna")) {
            if (!ncf || cf[ncf - 1].kind != 1) { snprintf(m->err, sizeof m->err, "unmatched fanmo cabna"); goto fail; }
            --ncf;
            if (!emit(cur, VM_JMP, (int32_t)cf[ncf].start_pc)) { snprintf(m->err, sizeof m->err, "bytecode overflow"); goto fail; }
            cur->insns[cf[ncf].jz_pc].a = (int32_t)cur->ncode;
        } else if (!strncmp(line, "ro ", 3)) {
            if (ncf >= 32) { snprintf(m->err, sizeof m->err, "control flow too deep"); goto fail; }
            char var[64];
            long long start_v = 0, end_v = 0;
            if (sscanf(line + 3, "%63s %lld %lld", var, &start_v, &end_v) != 3) {
                snprintf(m->err, sizeof m->err, "invalid ro loop (expected ro VAR START END gasnu)");
                goto fail;
            }
            int is_top = !in_fn;
            int vi = is_top ? find_or_add_global(m, var, 1) : find_or_add_local(cur, var, 1);
            int c_start = add_const(m, jbo_val_i64(start_v));
            int c_end = add_const(m, jbo_val_i64(end_v));
            if (vi < 0 || c_start < 0 || c_end < 0) { snprintf(m->err, sizeof m->err, "bytecode overflow"); goto fail; }
            emit(cur, VM_PUSH_CONST, c_start);
            emit(cur, is_top ? VM_STORE_G : VM_STORE, vi);
            size_t loop_pc = cur->ncode;
            emit(cur, is_top ? VM_LOAD_G : VM_LOAD, vi);
            emit(cur, VM_PUSH_CONST, c_end);
            emit(cur, VM_LT, 0);
            cf[ncf].kind = 2;
            cf[ncf].start_pc = loop_pc;
            cf[ncf].jz_pc = cur->ncode;
            cf[ncf].var_idx = vi;
            cf[ncf].is_top = is_top;
            ++ncf;
            if (!emit(cur, VM_JZ, 0)) { snprintf(m->err, sizeof m->err, "bytecode overflow"); goto fail; }
        } else if (!strcmp(line, "fanmo ro")) {
            if (!ncf || cf[ncf - 1].kind != 2) { snprintf(m->err, sizeof m->err, "unmatched fanmo ro"); goto fail; }
            --ncf;
            int vi = cf[ncf].var_idx;
            int is_top = cf[ncf].is_top;
            int c_one = add_const(m, jbo_val_i64(1));
            if (c_one < 0) { snprintf(m->err, sizeof m->err, "bytecode overflow"); goto fail; }
            emit(cur, is_top ? VM_LOAD_G : VM_LOAD, vi);
            emit(cur, VM_PUSH_CONST, c_one);
            emit(cur, VM_ADD, 0);
            emit(cur, is_top ? VM_STORE_G : VM_STORE, vi);
            if (!emit(cur, VM_JMP, (int32_t)cf[ncf].start_pc)) { snprintf(m->err, sizeof m->err, "bytecode overflow"); goto fail; }
            cur->insns[cf[ncf].jz_pc].a = (int32_t)cur->ncode;
        } else {
            const char *e = lower_stmt(m, cur, line, !in_fn);
            if (e) { snprintf(m->err, sizeof m->err, "%s", e); goto fail; }
        }
        line = nl ? nl + 1 : NULL;
    }

    if (!emit(&m->bfuncs[0], VM_RET, 0)) { snprintf(m->err, sizeof m->err, "bytecode overflow"); goto fail; }
    for (size_t i = 0; i < m->nfuncs; ++i) {
        m->funcs[i].code = m->bfuncs[i].insns;
        m->funcs[i].ncode = m->bfuncs[i].ncode;
        m->funcs[i].nargs = m->bfuncs[i].nargs;
        m->funcs[i].nlocals = m->bfuncs[i].nlocals;
    }
    m->prog.funcs = m->funcs; m->prog.nfuncs = m->nfuncs;
    m->prog.consts = m->consts; m->prog.nconsts = m->nconsts;
    m->prog.libs = m->libs; m->prog.nlibs = m->nlibs;
    m->prog.binds = m->binds; m->prog.nbinds = m->nbinds;
    m->prog.nglobals = m->nglobals;
    m->prog.entry = 0;
    free(copy);
    *out_mod = m;
    return NULL;

fail:
    free(copy);
    const char *msg = m->err[0] ? m->err : "compile error";
    /* Keep error string static-safe by returning a copy or static buffer; here we use a static err */
    static char ret_err[256];
    snprintf(ret_err, sizeof ret_err, "%s", msg);
    jbo_vm_module_free(m);
    return ret_err;
}

const JboVmProgram *jbo_vm_module_program(const JboVmModule *mod) {
    return mod ? &mod->prog : NULL;
}

void jbo_vm_module_free(JboVmModule *mod) {
    if (!mod) return;
    for (size_t i = 0; i < mod->nstrs; ++i) free(mod->strs[i]);
    free(mod);
}
