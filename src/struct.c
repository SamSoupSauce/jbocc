#include "struct.h"
#include "package.h"
#include "compiler.h"
#include "types.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_STRUCTS = 64,
    MAX_FIELDS = 32,
    MAX_TEMPLATES = 16,
    MAX_INSTANCES = 128,
    MAX_ALIASES = 64,
    MAX_FIELD_STR = 128
};

typedef struct {
    char name[64];
    int kind; /* TypeKind */
} StructField;

typedef struct {
    char name[256];
    StructField fields[MAX_FIELDS];
    size_t nfields;
    int templates[MAX_TEMPLATES];
    size_t ntemplates;
} StructDef;

typedef struct {
    char name[64];
    int def_id;
    double nums[MAX_FIELDS];
    char strs[MAX_FIELDS][MAX_FIELD_STR];
} StructInst;

typedef struct {
    char alias[64];
    int target_id;
} StructAlias;

static StructDef defs[MAX_STRUCTS];
static size_t ndefs;
static StructDef *pending_struct;

static StructInst insts[MAX_INSTANCES];
static size_t ninsts;

static StructAlias aliases[MAX_ALIASES];
static size_t naliases;

int in_struct(void) { return pending_struct != NULL; }

static int is_ident(const char *s) {
    if (!*s || (!isalpha((unsigned char)*s) && *s != '_')) return 0;
    for (const char *p = s; *p; ++p)
        if (!isalnum((unsigned char)*p) && *p != '_') return 0;
    return 1;
}

static int normalize_dotted(const char *raw, char *out, size_t cap) {
    const char *s = raw;
    while (isspace((unsigned char)*s)) ++s;
    if (*s != '.') return 0;
    size_t used = 0;
    for (;;) {
        if (*s != '.' || (!isalpha((unsigned char)s[1]) && s[1] != '_')) return 0;
        const char *start = s++;
        while (isalnum((unsigned char)*s) || *s == '_') ++s;
        size_t n = (size_t)(s - start);
        if (used + n + 1 >= cap) return 0;
        memcpy(out + used, start, n);
        used += n;
        while (isspace((unsigned char)*s)) ++s;
        if (!*s) break;
        if (*s != '.') return 0;
        if (used + 2 >= cap) return 0;
        out[used++] = ' ';
    }
    out[used] = 0;
    return used > 0;
}

static int find_def(const char *name) {
    for (size_t i = 0; i < ndefs; ++i)
        if (!strcmp(defs[i].name, name)) return (int)i;
    return -1;
}

static int def_exists_cb(const char *cand, void *ctx) {
    (void)ctx;
    return find_def(cand) >= 0;
}

static int resolve_def(const char *norm_name) {
    char resolved[256];
    if (!package_resolve(norm_name, def_exists_cb, NULL, resolved, sizeof resolved))
        return -1;
    return find_def(resolved);
}

static int find_inst(const char *name) {
    for (size_t i = naliases; i > 0; --i)
        if (!strcmp(aliases[i - 1].alias, name)) return aliases[i - 1].target_id;
    for (size_t i = ninsts; i > 0; --i)
        if (!strcmp(insts[i - 1].name, name)) return (int)(i - 1);
    return -1;
}

static int find_field(const StructDef *d, const char *field) {
    for (size_t i = 0; i < d->nfields; ++i)
        if (!strcmp(d->fields[i].name, field)) return (int)i;
    return -1;
}

static int emit_print(const char *text) {
    if (!reserve_instruction()) return 0;
    snprintf(messages[count], sizeof messages[0], "%s", text);
    code[count++] = (Instruction){PRINT, 0, 0, 0};
    return 1;
}

static int parse_quoted(const char *val, char *out, size_t cap) {
    size_t len = strlen(val);
    if (len >= 2 && val[0] == '"' && val[len - 1] == '"') {
        size_t n = len - 2;
        if (n >= cap) return -1;
        memcpy(out, val + 1, n);
        out[n] = 0;
        return 1;
    }
    if (!strncmp(val, "lu ", 3) && len >= 7 && !strcmp(val + len - 5, " li'u")) {
        size_t n = len - 8;
        if (n >= cap) return -1;
        memcpy(out, val + 3, n);
        out[n] = 0;
        return 1;
    }
    if (!strcmp(val, "lu li'u")) {
        out[0] = 0;
        return 1;
    }
    return 0;
}

static void trim_inplace(char *s) {
    size_t len = strlen(s);
    while (len && isspace((unsigned char)s[len - 1])) s[--len] = 0;
    char *p = s;
    while (isspace((unsigned char)*p)) ++p;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

static int split_member(const char *line, char *inst, size_t icap, char *field, size_t fcap, const char **rest) {
    const char *s = line;
    while (isspace((unsigned char)*s)) ++s;
    const char *dot = strchr(s, '.');
    if (!dot || dot == s) return 0;
    size_t il = (size_t)(dot - s);
    if (il >= icap) return 0;
    memcpy(inst, s, il);
    inst[il] = 0;
    if (!is_ident(inst)) return 0;
    if (find_inst(inst) < 0) return 0;
    const char *fp = dot + 1;
    size_t fl = 0;
    while (isalnum((unsigned char)fp[fl]) || fp[fl] == '_') ++fl;
    if (!fl || fl >= fcap) return 0;
    memcpy(field, fp, fl);
    field[fl] = 0;
    *rest = fp + fl;
    return 1;
}

int struct_find_def_by_raw(const char *raw_dotted) {
    char dname[256];
    if (!normalize_dotted(raw_dotted, dname, sizeof dname)) return -1;
    return resolve_def(dname);
}

int struct_inst_def(const char *inst_name) {
    int iid = find_inst(inst_name);
    return iid < 0 ? -1 : insts[iid].def_id;
}

int struct_get_templates(int def_id, const int **out, size_t *count) {
    if (def_id < 0 || (size_t)def_id >= ndefs) return 0;
    *out = defs[def_id].templates;
    *count = defs[def_id].ntemplates;
    return 1;
}

const char *struct_bind_alias(const char *alias_name, const char *target_inst) {
    int tid = find_inst(target_inst);
    if (tid < 0) return "undefined struct instance";
    if (naliases == MAX_ALIASES) return "method receiver nesting too deep";
    StructAlias *a = &aliases[naliases++];
    strncpy(a->alias, alias_name, sizeof a->alias - 1);
    a->alias[sizeof a->alias - 1] = 0;
    a->target_id = tid;
    return NULL;
}

void struct_unbind_alias(const char *alias_name) {
    for (size_t i = naliases; i > 0; --i) {
        if (!strcmp(aliases[i - 1].alias, alias_name)) {
            if (i < naliases)
                memmove(&aliases[i - 1], &aliases[i], (naliases - i) * sizeof aliases[0]);
            --naliases;
            return;
        }
    }
}

const char *struct_alias_inst(const char *alias_name, const char *src_inst) {
    int sid = find_inst(src_inst);
    if (sid < 0) return "undefined struct instance";
    if (ninsts == MAX_INSTANCES) return "too many struct instances";
    StructInst *dst = &insts[ninsts++];
    *dst = insts[sid];
    strncpy(dst->name, alias_name, sizeof dst->name - 1);
    dst->name[sizeof dst->name - 1] = 0;
    return NULL;
}

void struct_drop_inst(const char *name) {
    for (size_t i = ninsts; i > 0; --i) {
        if (!strcmp(insts[i - 1].name, name)) {
            if (i < ninsts)
                memmove(&insts[i - 1], &insts[i], (ninsts - i) * sizeof insts[0]);
            --ninsts;
            return;
        }
    }
}

const char *struct_copy_inst(const char *dst_name, const char *src_name) {
    int did = find_inst(dst_name);
    int sid = find_inst(src_name);
    if (did < 0 || sid < 0) return "undefined struct instance";
    if (insts[did].def_id != insts[sid].def_id) return "struct type mismatch";
    memcpy(insts[did].nums, insts[sid].nums, sizeof insts[did].nums);
    memcpy(insts[did].strs, insts[sid].strs, sizeof insts[did].strs);
    return NULL;
}

const char *struct_get_field(const char *inst_name, const char *field_name,
                             int *out_kind, double *out_num, const char **out_str) {
    int iid = find_inst(inst_name);
    if (iid < 0) return "undefined struct instance";
    StructInst *si = &insts[iid];
    StructDef *d = &defs[si->def_id];
    int fid = find_field(d, field_name);
    if (fid < 0) return "unknown struct field";
    *out_kind = d->fields[fid].kind;
    if (d->fields[fid].kind == TY_STR) *out_str = si->strs[fid];
    else *out_num = si->nums[fid];
    return NULL;
}

int struct_is_stmt(const char *line) {
    if (pending_struct) return 1;
    if (!strcmp(line, "fanmo stura")) return 1;
    if (!strncmp(line, "stura", 5) && (!line[5] || isspace((unsigned char)line[5]))) return 1;
    if (!strncmp(line, "cnino ", 6)) {
        const char *p = line + 6;
        while (isspace((unsigned char)*p)) ++p;
        if (*p == '.') return 1;
    }
    char inst[64], field[64];
    const char *rest = NULL;
    if (split_member(line, inst, sizeof inst, field, sizeof field, &rest)) {
        while (isspace((unsigned char)*rest)) ++rest;
        if (!*rest || (*rest == '=' && rest[1] != '=')) return 1;
        if ((rest[0] == '+' || rest[0] == '-' || rest[0] == '*' || rest[0] == '/') && rest[1] == '=') return 1;
    }
    return 0;
}

const char *struct_stmt(const char *line, size_t depth) {
    if (!strcmp(line, "fanmo stura")) {
        if (!pending_struct) return "unmatched fanmo stura";
        pending_struct = NULL;
        return NULL;
    }
    if (pending_struct) {
        /* Field declaration: <field>: <type> */
        const char *colon = strchr(line, ':');
        if (!colon) return "expected '<field>: <type>' inside stura body";
        char fname[64], tname[64];
        size_t fl = (size_t)(colon - line);
        if (fl >= sizeof fname) return "field name too long";
        memcpy(fname, line, fl);
        fname[fl] = 0;
        trim_inplace(fname);
        if (!is_ident(fname)) return "invalid struct field name";
        if (find_field(pending_struct, fname) >= 0) return "duplicate struct field";
        if (pending_struct->nfields == MAX_FIELDS) return "struct exceeds 32 fields";
        size_t tl = strlen(colon + 1);
        if (tl >= sizeof tname) return "field type name too long";
        strcpy(tname, colon + 1);
        trim_inplace(tname);
        int kind = type_parse(tname);
        if (kind < 0 || kind == TY_VOID)
            return "invalid struct field type (use i8..i64, u8..u64, f32, f64, namcu, jetnu or lerfu)";
        StructField *f = &pending_struct->fields[pending_struct->nfields++];
        strcpy(f->name, fname);
        f->kind = kind;
        return NULL;
    }
    if (!strncmp(line, "stura", 5) && (!line[5] || isspace((unsigned char)line[5]))) {
        if (ndefs == MAX_STRUCTS) return "too many struct definitions";
        const char *hdr = line + 5;
        while (isspace((unsigned char)*hdr)) ++hdr;
        char hdr_buf[256];
        const char *first_field = NULL;
        const char *colon = strchr(hdr, ':');
        if (colon) {
            /* Split 'stura .point x: f64' into header '.point' + first field 'x: f64'. */
            const char *fstart = colon;
            while (fstart > hdr && isspace((unsigned char)fstart[-1])) --fstart;
            while (fstart > hdr && !isspace((unsigned char)fstart[-1])) --fstart;
            if (fstart == hdr) return "expected dotted struct name after stura (e.g. stura .point)";
            size_t hl = (size_t)(fstart - hdr);
            if (hl >= sizeof hdr_buf) return "struct name too long";
            memcpy(hdr_buf, hdr, hl); hdr_buf[hl] = 0;
            trim_inplace(hdr_buf);
            first_field = fstart;
        } else {
            if (strlen(hdr) >= sizeof hdr_buf) return "struct name too long";
            strcpy(hdr_buf, hdr);
            trim_inplace(hdr_buf);
        }
        char dname[256], qname[256];
        char templates_buf[256] = {0};
        const char *vasru = strstr(hdr_buf, " vasru ");
        if (vasru) {
            size_t nlen = (size_t)(vasru - hdr_buf);
            char name_only[128];
            if (nlen >= sizeof name_only) return "struct name too long";
            memcpy(name_only, hdr_buf, nlen);
            name_only[nlen] = 0;
            trim_inplace(name_only);
            if (!normalize_dotted(name_only, dname, sizeof dname))
                return "expected dotted struct name after stura (e.g. stura .point)";
            strncpy(templates_buf, vasru + 7, sizeof templates_buf - 1);
            trim_inplace(templates_buf);
            if (!templates_buf[0]) return "expected template struct name(s) after vasru";
        } else {
            if (!normalize_dotted(hdr_buf, dname, sizeof dname))
                return "expected dotted struct name after stura (e.g. stura .point)";
        }
        if (!package_qualify(dname, qname, sizeof qname))
            return "qualified struct name too long";
        if (find_def(qname) >= 0) return "struct already defined";
        StructDef *d = &defs[ndefs++];
        strcpy(d->name, qname);
        d->nfields = 0;
        d->ntemplates = 0;
        if (templates_buf[0]) {
            char *p = templates_buf;
            while (*p) {
                while (isspace((unsigned char)*p) || *p == ',') ++p;
                if (!*p) break;
                char *comma = strchr(p, ',');
                char one[128];
                if (comma) {
                    size_t len = (size_t)(comma - p);
                    if (len >= sizeof one) return "template struct name too long";
                    memcpy(one, p, len);
                    one[len] = 0;
                    p = comma + 1;
                } else {
                    if (strlen(p) >= sizeof one) return "template struct name too long";
                    strcpy(one, p);
                    p += strlen(p);
                }
                trim_inplace(one);
                char tnorm[256];
                if (!normalize_dotted(one, tnorm, sizeof tnorm))
                    return "expected dotted template struct name after vasru";
                int tid = resolve_def(tnorm);
                if (tid < 0) return "undefined template struct";
                if (d->ntemplates < MAX_TEMPLATES)
                    d->templates[d->ntemplates++] = tid;
                const StructDef *td = &defs[tid];
                for (size_t k = 0; k < td->nfields; ++k) {
                    if (find_field(d, td->fields[k].name) >= 0)
                        return "duplicate field from template struct";
                    if (d->nfields == MAX_FIELDS)
                        return "struct exceeds 32 fields";
                    d->fields[d->nfields++] = td->fields[k];
                }
            }
        }
        pending_struct = d;
        return first_field ? struct_stmt(first_field, depth) : NULL;
    }
    if (!strncmp(line, "cnino ", 6)) {
        /* Syntax: cnino .dotted .name <instance_name> */
        const char *p = line + 6;
        while (isspace((unsigned char)*p)) ++p;
        if (*p != '.') return "expected dotted struct type after cnino";
        /* Extract dotted segments up to the trailing identifier (instance name). */
        const char *last_tok = line + strlen(line);
        while (last_tok > p && isspace((unsigned char)last_tok[-1])) --last_tok;
        const char *inst_start = last_tok;
        while (inst_start > p && !isspace((unsigned char)inst_start[-1])) --inst_start;
        if (inst_start == p) return "expected instance name after struct type";
        char type_raw[256], tnorm[256], iname[64];
        size_t trlen = (size_t)(inst_start - p);
        size_t ilen = (size_t)(last_tok - inst_start);
        if (trlen >= sizeof type_raw || ilen >= sizeof iname) return "struct type or instance name too long";
        memcpy(type_raw, p, trlen); type_raw[trlen] = 0;
        trim_inplace(type_raw);
        memcpy(iname, inst_start, ilen); iname[ilen] = 0;
        if (!normalize_dotted(type_raw, tnorm, sizeof tnorm))
            return "invalid dotted struct type name";
        if (!is_ident(iname)) return "invalid struct instance name";
        int did = resolve_def(tnorm);
        if (did < 0) return "undefined struct type";
        if (find_inst(iname) >= 0) return "struct instance already declared";
        if (ninsts == MAX_INSTANCES) return "too many struct instances";
        StructInst *si = &insts[ninsts++];
        memset(si, 0, sizeof *si);
        strcpy(si->name, iname);
        si->def_id = did;
        return NULL;
    }
    char inst[64], field[64];
    const char *rest = NULL;
    if (!split_member(line, inst, sizeof inst, field, sizeof field, &rest))
        return "invalid struct statement";
    while (isspace((unsigned char)*rest)) ++rest;
    int iid = find_inst(inst);
    StructInst *si = &insts[iid];
    StructDef *d = &defs[si->def_id];
    int fid = find_field(d, field);
    if (fid < 0) return "unknown struct field";
    int kind = d->fields[fid].kind;

    if (*rest == '=' && rest[1] != '=') {
        char vbuf[1025];
        if (strlen(rest + 1) >= sizeof vbuf) return "struct field value too long";
        strcpy(vbuf, rest + 1);
        trim_inplace(vbuf);
        char sbuf[MAX_FIELD_STR];
        int quoted = parse_quoted(vbuf, sbuf, sizeof sbuf);
        if (quoted < 0) return "struct string field exceeds 127 characters";
        if (kind == TY_STR) {
            if (!quoted) return "type mismatch: string field requires a quoted string";
            strcpy(si->strs[fid], sbuf);
            return NULL;
        }
        if (quoted) return "type mismatch: cannot assign string to numeric/boolean field";
        double num = 0;
        int is_bool = 0;
        const char *err = eval_expr(vbuf, depth, &num, &is_bool);
        if (err) return err;
        double cast = 0;
        err = type_check_and_cast(kind, num, is_bool, &cast);
        if (err) return err;
        si->nums[fid] = cast;
        return NULL;
    }

    if ((rest[0] == '+' || rest[0] == '-' || rest[0] == '*' || rest[0] == '/') && rest[1] == '=') {
        char op = rest[0];
        if (kind == TY_STR || kind == TY_BOOL)
            return "type mismatch: compound arithmetic requires a numeric field";
        char vbuf[1025];
        if (strlen(rest + 2) >= sizeof vbuf) return "struct field value too long";
        strcpy(vbuf, rest + 2);
        trim_inplace(vbuf);
        double rhs = 0;
        int is_bool = 0;
        const char *err = eval_expr(vbuf, depth, &rhs, &is_bool);
        if (err) return err;
        if (is_bool) return "type mismatch: cannot apply boolean to numeric field";
        double cur = si->nums[fid];
        double res = 0;
        if (op == '+') res = cur + rhs;
        else if (op == '-') res = cur - rhs;
        else if (op == '*') res = cur * rhs;
        else {
            if (rhs == 0) return "division by zero";
            res = cur / rhs;
        }
        double cast = 0;
        err = type_check_and_cast(kind, res, 0, &cast);
        if (err) return err;
        si->nums[fid] = cast;
        return NULL;
    }

    if (kind == TY_STR) return emit_print(si->strs[fid]) ? NULL : "too many statements";
    if (kind == TY_BOOL) return emit_print(si->nums[fid] > 0 ? "true" : "false") ? NULL : "too many statements";
    char buf[64];
    double num = si->nums[fid];
    if (trunc(num) == num && fabs(num) <= 9007199254740991.0)
        snprintf(buf, sizeof buf, "%.0f", num == 0 ? 0 : num);
    else
        snprintf(buf, sizeof buf, "%.15g", num);
    return emit_print(buf) ? NULL : "too many statements";
}
