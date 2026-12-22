#include "struct.h"
#include "arena.h"
#include "intrinsic.h"
#include "mempool.h"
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
    int kind;              /* concrete TypeKind for simple fields, or -1 for deferred */
    JboTypeDesc desc;      /* RFC-012 full declared type descriptor (simple/union/optional) */
    int has_type;
    int has_default;
    int has_mutable;
    int has_observable;
    int is_mutable;        /* default true (1) */
    int is_observable;     /* default true (1) */
    int default_kind;      /* concrete TypeKind of default value */
    double default_num;
    char default_str[MAX_FIELD_STR];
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
    int ref_count;    /* live handle references to this owning instance */
    int alive;        /* 1 while allocated, 0 after release/sweep */
    int from_c;       /* hidden flag: 1 if instance originated from C */
    int gc_enabled;   /* 1 = auto-GC (default), 0 = no auto-GC */
    int scope_level;  /* owning tu'e/tu'u scope depth */
    int target_id;    /* -1 if owning storage, else target StructInst index */
    MemEntry *mem;    /* real heap MemEntry in def's TypeMemTable */
    double nums[MAX_FIELDS];
    char strs[MAX_FIELDS][MAX_FIELD_STR];
    int field_resolved[MAX_FIELDS];       /* RFC-012: 1 once type is permanently resolved */
    int field_assigned_kind[MAX_FIELDS];  /* RFC-012: resolved concrete TypeKind, or -1/TY_VOID */
    int field_init_written[MAX_FIELDS];   /* RFC-012: 1 after default or initial write */
} StructInst;

typedef struct {
    char alias[64];
    int target_id;
} StructAlias;

static StructDef defs[MAX_STRUCTS];
static size_t ndefs;
static StructDef *pending_struct;
static int pending_field_idx = -1;

static StructInst insts[MAX_INSTANCES];
static size_t ninsts;

static StructAlias aliases[MAX_ALIASES];
static size_t naliases;

static int lerfu_def_id = -1;
static int structs_initialized = 0;

void struct_init(void) {
    if (structs_initialized) return;
    structs_initialized = 1;
    if (ndefs < MAX_STRUCTS) {
        StructDef *d = &defs[ndefs];
        lerfu_def_id = (int)ndefs++;
        strcpy(d->name, ".lerfu");
        d->nfields = 3;
        d->ntemplates = 0;
        strcpy(d->fields[0].name, "ptr");
        d->fields[0].kind = TY_U64;
        jbo_type_desc_simple(&d->fields[0].desc, TY_U64);
        d->fields[0].has_type = 1;
        d->fields[0].is_mutable = 1;
        d->fields[0].is_observable = 1;
        strcpy(d->fields[1].name, "len");
        d->fields[1].kind = TY_U64;
        jbo_type_desc_simple(&d->fields[1].desc, TY_U64);
        d->fields[1].has_type = 1;
        d->fields[1].is_mutable = 1;
        d->fields[1].is_observable = 1;
        strcpy(d->fields[2].name, "cap");
        d->fields[2].kind = TY_U64;
        jbo_type_desc_simple(&d->fields[2].desc, TY_U64);
        d->fields[2].has_type = 1;
        d->fields[2].is_mutable = 1;
        d->fields[2].is_observable = 1;
    }
}

int struct_lerfu_def_id(void) {
    struct_init();
    return lerfu_def_id;
}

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
    struct_init();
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

static int resolve_inst(int iid) {
    int guard = 0;
    while (iid >= 0 && iid < (int)ninsts && insts[iid].target_id >= 0 && guard++ < MAX_INSTANCES)
        iid = insts[iid].target_id;
    return iid;
}

static int find_inst_raw(const char *name) {
    for (size_t i = naliases; i > 0; --i)
        if (!strcmp(aliases[i - 1].alias, name)) return aliases[i - 1].target_id;
    for (size_t i = ninsts; i > 0; --i)
        if (insts[i - 1].alive && !strcmp(insts[i - 1].name, name)) return (int)(i - 1);
    return -1;
}

static int find_inst(const char *name) {
    int raw = find_inst_raw(name);
    return raw < 0 ? -1 : resolve_inst(raw);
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
        if (memchr(val + 1, '"', n)) return -1; /* no escaping quotes */
        if (n >= cap) return -1;
        memcpy(out, val + 1, n);
        out[n] = 0;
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

int struct_is_lerfu(const char *inst_name) {
    struct_init();
    int iid = find_inst(inst_name);
    return iid >= 0 && insts[iid].def_id == lerfu_def_id;
}

int struct_get_lerfu_str(const char *inst_name, char *out, size_t cap) {
    if (!cap) return 0;
    struct_init();
    int iid = find_inst(inst_name);
    if (iid < 0 || insts[iid].def_id != lerfu_def_id) return 0;
    uint64_t ptr = (uint64_t)insts[iid].nums[0];
    size_t slen = arena_len(ptr);
    uint8_t *raw = arena_raw(ptr, NULL);
    if (slen >= cap) slen = cap - 1;
    if (raw && slen) memcpy(out, raw, slen);
    out[slen] = 0;
    return 1;
}

static void sync_lerfu_fields(StructInst *si, uint64_t ptr) {
    si->nums[0] = (double)ptr;
    si->nums[1] = (double)arena_len(ptr);
    si->nums[2] = (double)arena_cap(ptr);
}

const char *struct_lerfu_method(const char *inst_name, const char *method,
                                const double *args, size_t nargs,
                                double *out_num, int *out_kind) {
    struct_init();
    int iid = find_inst(inst_name);
    if (iid < 0) return "undefined .lerfu instance";
    StructInst *si = &insts[iid];
    if (si->def_id != lerfu_def_id) return "instance is not a .lerfu string struct";
    uint64_t ptr = (uint64_t)si->nums[0];
    if (!ptr) {
        ptr = arena_alloc(0, 16);
        if (!ptr) return "out of memory allocating .lerfu buffer";
        sync_lerfu_fields(si, ptr);
    }
    if (!strcmp(method, ".len")) {
        if (nargs != 0) return ".len() takes no arguments";
        *out_num = (double)arena_len(ptr);
        *out_kind = TY_U64;
        return NULL;
    }
    if (!strcmp(method, ".cap")) {
        if (nargs != 0) return ".cap() takes no arguments";
        *out_num = (double)arena_cap(ptr);
        *out_kind = TY_U64;
        return NULL;
    }
    if (!strcmp(method, ".ptr")) {
        if (nargs != 0) return ".ptr() takes no arguments";
        *out_num = (double)ptr;
        *out_kind = TY_U64;
        return NULL;
    }
    if (!strcmp(method, ".reserve")) {
        if (nargs != 1) return ".reserve(cap) expects 1 argument";
        if (!isfinite(args[0]) || args[0] < 0 || args[0] > 65536)
            return ".lerfu reserve capacity out of range (0..65536)";
        uint64_t np = arena_reserve(ptr, (size_t)args[0]);
        if (!np) return "out of memory reserving .lerfu buffer";
        ptr = np;
        sync_lerfu_fields(si, ptr);
        *out_num = (double)arena_cap(ptr);
        *out_kind = TY_U64;
        return NULL;
    }
    if (!strcmp(method, ".resize") || !strcmp(method, ".zmadu")) {
        if (nargs != 1) return ".resize(len) expects 1 argument";
        if (!isfinite(args[0]) || args[0] < 0 || args[0] > 65536 || trunc(args[0]) != args[0])
            return ".lerfu resize length must be integer 0..65536";
        size_t nlen = (size_t)args[0];
        uint64_t np = arena_realloc(ptr, nlen, nlen);
        if (!np) return "out of memory resizing .lerfu buffer";
        ptr = np;
        sync_lerfu_fields(si, ptr);
        *out_num = (double)arena_len(ptr);
        *out_kind = TY_U64;
        return NULL;
    }
    if (!strcmp(method, ".grow") || !strcmp(method, ".jmina")) {
        if (nargs != 1) return ".grow(delta) expects 1 argument";
        if (!isfinite(args[0]) || trunc(args[0]) != args[0])
            return ".lerfu grow delta must be an integer";
        long long next_len = (long long)arena_len(ptr) + (long long)args[0];
        if (next_len < 0) next_len = 0;
        if (next_len > 65536) return ".lerfu length exceeds 65536";
        uint64_t np = arena_realloc(ptr, (size_t)next_len, (size_t)next_len);
        if (!np) return "out of memory growing .lerfu buffer";
        ptr = np;
        sync_lerfu_fields(si, ptr);
        *out_num = (double)arena_len(ptr);
        *out_kind = TY_U64;
        return NULL;
    }
    if (!strcmp(method, ".at")) {
        if (nargs != 1) return ".at(idx) expects 1 argument";
        if (!isfinite(args[0]) || args[0] < 0 || trunc(args[0]) != args[0])
            return ".lerfu index must be a non-negative integer";
        size_t idx = (size_t)args[0];
        if (idx >= arena_len(ptr)) return ".lerfu index out of bounds";
        uint8_t *raw = arena_raw(ptr, NULL);
        *out_num = (double)raw[idx];
        *out_kind = TY_U8;
        return NULL;
    }
    return "unknown .lerfu method";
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

const char *struct_rebind(const char *lhs_name, const char *rhs_name, size_t depth) {
    struct_init();
    if (*lhs_name == '.') ++lhs_name;
    if (*rhs_name == '.') ++rhs_name;
    if (!is_ident(lhs_name) || !is_ident(rhs_name))
        return "invalid instance name in address-of rebind";
    int rhs_raw = find_inst_raw(rhs_name);
    if (rhs_raw < 0) return "undefined target instance in address-of rebind";
    int rhs_tid = resolve_inst(rhs_raw);
    if (rhs_tid < 0 || !insts[rhs_tid].alive) return "target instance is not alive";

    int lhs_raw = find_inst_raw(lhs_name);
    if (lhs_raw < 0) {
        if (ninsts == MAX_INSTANCES) return "too many struct instances";
        StructInst *h = &insts[ninsts++];
        memset(h, 0, sizeof *h);
        strncpy(h->name, lhs_name, sizeof h->name - 1);
        h->def_id = insts[rhs_tid].def_id;
        h->ref_count = 0;
        h->alive = 1;
        h->scope_level = (int)depth;
        h->target_id = rhs_tid;
        insts[rhs_tid].ref_count++;
        return NULL;
    }
    int lhs_tid = resolve_inst(lhs_raw);
    if (insts[lhs_tid].def_id != insts[rhs_tid].def_id)
        return "struct type mismatch in address-of rebind";
    if (lhs_tid == rhs_tid) return NULL;
    if (insts[lhs_tid].ref_count > 0) insts[lhs_tid].ref_count--;
    if (insts[lhs_raw].target_id < 0) {
        /* Detach old owning storage so .clean / scope exit can sweep it when ref_count == 0 */
        if (ninsts == MAX_INSTANCES) return "too many struct instances";
        int lhs_scope = insts[lhs_raw].scope_level;
        insts[lhs_raw].name[0] = 0;
        StructInst *h = &insts[ninsts++];
        memset(h, 0, sizeof *h);
        strncpy(h->name, lhs_name, sizeof h->name - 1);
        h->def_id = insts[rhs_tid].def_id;
        h->ref_count = 0;
        h->alive = 1;
        h->scope_level = lhs_scope;
        h->target_id = rhs_tid;
    } else {
        insts[lhs_raw].target_id = rhs_tid;
    }
    insts[rhs_tid].ref_count++;
    return NULL;
}

const char *struct_bind_lerfu_ptr(const char *lhs_name, unsigned long long ptr, size_t depth) {
    struct_init();
    if (*lhs_name == '.') ++lhs_name;
    if (!is_ident(lhs_name))
        return "invalid left-hand name in pointer bind";
    int raw = find_inst_raw(lhs_name);
    StructInst *si = NULL;
    if (raw >= 0) {
        int tid = resolve_inst(raw);
        if (insts[tid].def_id != lerfu_def_id)
            return "cannot bind C char* pointer to non-.lerfu struct instance";
        if (insts[raw].target_id < 0 && (uint64_t)insts[raw].nums[0] != (uint64_t)ptr) {
            /* Release old owning refcount before rebinding to shared C pointer */
            if (insts[raw].ref_count > 0) insts[raw].ref_count--;
        }
        si = &insts[raw];
        si->target_id = -1;
        si->ref_count = 1;
        si->alive = 1;
    } else {
        if (ninsts == MAX_INSTANCES) return "too many struct instances";
        si = &insts[ninsts++];
        memset(si, 0, sizeof *si);
        strncpy(si->name, lhs_name, sizeof si->name - 1);
        si->def_id = lerfu_def_id;
        si->ref_count = 1;
        si->alive = 1;
        si->from_c = 1;
        si->gc_enabled = 0;
        si->scope_level = (int)depth;
        si->target_id = -1;
    }
    sync_lerfu_fields(si, (uint64_t)ptr);
    si->nums[0] = (double)(uint64_t)ptr;
    si->from_c = 1;
    si->gc_enabled = 0;
    if (si->mem) jbo_set_gc_flags(si->mem, 1, 0);
    return NULL;
}

int struct_get_refcount(const char *inst_name) {
    if (*inst_name == '.') ++inst_name;
    int tid = find_inst(inst_name);
    if (tid < 0 || !insts[tid].alive) return 0;
    return insts[tid].ref_count;
}

size_t struct_clean_def(int def_id) {
    struct_init();
    size_t swept = 0;
    for (size_t i = 0; i < ninsts; ++i) {
        StructInst *si = &insts[i];
        if (!si->alive || si->target_id >= 0) continue;
        if (si->from_c || !si->gc_enabled) continue;
        if (def_id >= 0 && si->def_id != def_id) continue;
        if (si->ref_count <= 0) {
            if (si->def_id == lerfu_def_id) {
                uint64_t ptr = (uint64_t)si->nums[0];
                if (ptr) arena_free(ptr);
                si->nums[0] = 0;
                si->nums[1] = 0;
                si->nums[2] = 0;
            }
            if (si->mem) {
                jbo_free(si->mem);
                si->mem = NULL;
            }
            si->alive = 0;
            si->name[0] = 0;
            ++swept;
        }
    }
    return swept;
}

size_t struct_free_inst(const char *inst_name) {
    if (*inst_name == '.') ++inst_name;
    int tid = find_inst(inst_name);
    if (tid < 0 || !insts[tid].alive) return 0;
    StructInst *si = &insts[tid];
    size_t freed = 0;
    if (si->def_id == lerfu_def_id) {
        uint64_t ptr = (uint64_t)si->nums[0];
        if (ptr) freed += arena_free(ptr);
        si->nums[0] = si->nums[1] = si->nums[2] = 0;
    }
    if (si->mem) {
        freed += jbo_free(si->mem);
        si->mem = NULL;
    }
    si->ref_count = 0;
    si->alive = 0;
    si->name[0] = 0;
    return freed ? freed : 1;
}

unsigned long long struct_get_ptr(const char *inst_name) {
    if (*inst_name == '.') ++inst_name;
    int tid = find_inst(inst_name);
    if (tid < 0 || !insts[tid].alive) return 0;
    StructInst *si = &insts[tid];
    if (si->def_id == lerfu_def_id && si->nums[0] != 0)
        return (unsigned long long)(uint64_t)si->nums[0];
    return si->mem ? (unsigned long long)(uintptr_t)si->mem->ptr : 0;
}

size_t struct_type_live(int def_id) {
    return jbo_type_live_count(TY_STRUCT_BASE + def_id);
}

void struct_scope_leave(size_t level) {
    for (size_t i = ninsts; i > 0; --i) {
        StructInst *si = &insts[i - 1];
        if (!si->alive || si->scope_level < (int)level) continue;
        if (si->target_id >= 0) {
            int tid = resolve_inst(si->target_id);
            if (tid >= 0 && insts[tid].alive && insts[tid].ref_count > 0)
                insts[tid].ref_count--;
            si->alive = 0;
            si->name[0] = 0;
            si->target_id = -1;
        } else {
            if (si->ref_count > 0) si->ref_count--;
        }
    }
    struct_clean_def(-1);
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
    int is_self = !strcmp(inst_name, "sevzi");
    int iid = find_inst(inst_name);
    if (iid < 0) return "undefined struct instance";
    StructInst *si = &insts[iid];
    StructDef *d = &defs[si->def_id];
    int fid = find_field(d, field_name);
    if (fid < 0) return "unknown struct field";
    const StructField *f = &d->fields[fid];
    if (!f->is_observable && !is_self)
        return "cannot access non-observable struct field outside struct methods";
    int eff_kind = si->field_resolved[fid] ? si->field_assigned_kind[fid] : f->kind;
    if (eff_kind < 0) eff_kind = TY_VOID;
    *out_kind = eff_kind;
    if (eff_kind == TY_STR) *out_str = si->strs[fid];
    else *out_num = si->nums[fid];
    return NULL;
}

int struct_is_stmt(const char *line) {
    struct_init();
    if (pending_struct) return 1;
    if (!strcmp(line, "fanmo stura")) return 1;
    if (!strncmp(line, "stura", 5) && (!line[5] || isspace((unsigned char)line[5]))) return 1;
    if (!strncmp(line, "judri", 5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line, "cnino ", 6)) {
        const char *p = line + 6;
        while (isspace((unsigned char)*p)) ++p;
        if (*p == '.') return 1;
    }
    /* Check standalone .lerfu instance print or assignment: s. / s = "hello" / s = lu hello li'u */
    {
        const char *s = line;
        while (isspace((unsigned char)*s)) ++s;
        size_t nl = 0;
        while (isalnum((unsigned char)s[nl]) || s[nl] == '_') ++nl;
        if (nl > 0 && nl < 64) {
            char iname[64];
            memcpy(iname, s, nl); iname[nl] = 0;
            if (struct_is_lerfu(iname)) {
                const char *r = s + nl;
                while (isspace((unsigned char)*r)) ++r;
                if (!*r || (*r == '=' && r[1] != '=')) return 1;
            }
        }
    }
    char inst[64], field[64];
    const char *rest = NULL;
    if (split_member(line, inst, sizeof inst, field, sizeof field, &rest)) {
        while (isspace((unsigned char)*rest)) ++rest;
        if (!*rest || (*rest == '=' && rest[1] != '=')) return 1;
        if (!strcmp(rest, ".assigned.type") || !strcmp(rest, ".assigned .type")) return 1;
        if ((rest[0] == '+' || rest[0] == '-' || rest[0] == '*' || rest[0] == '/') && rest[1] == '=') return 1;
    }
    return 0;
}

static int parse_bool_literal(const char *s, int *out) {
    if (!strcmp(s, "true") || !strcmp(s, "jetnu") || !strcmp(s, "go'i") || !strcmp(s, "yes") || !strcmp(s, "1")) {
        *out = 1;
        return 1;
    }
    if (!strcmp(s, "false") || !strcmp(s, "jitfa") || !strcmp(s, "no") || !strcmp(s, "0")) {
        *out = 0;
        return 1;
    }
    return 0;
}

static const char *parse_type_desc(const char *raw, JboTypeDesc *out) {
    char buf[512];
    if (!raw) return "missing type descriptor";
    size_t rlen = strlen(raw);
    if (rlen >= sizeof buf) return "type descriptor too long";
    strcpy(buf, raw);
    trim_inplace(buf);
    if (!buf[0]) return "missing type descriptor";

    /* union(T1, T2, ...) -> gunma(T1, T2, ...) */
    if (!strncmp(buf, "gunma", 5) && (buf[5] == '(' || isspace((unsigned char)buf[5]))) {
        const char *p = buf + 5;
        while (isspace((unsigned char)*p)) ++p;
        if (*p != '(') return "expected '(' after gunma/union";
        size_t bl = strlen(p);
        if (bl < 2 || p[bl - 1] != ')') return "expected closing ')' in gunma/union";
        char inner[512];
        size_t il = bl - 2;
        memcpy(inner, p + 1, il);
        inner[il] = 0;
        trim_inplace(inner);
        if (!inner[0]) return "empty union is not allowed";
        JboTypeDesc items[JBO_TYPE_MAX_ALTS];
        size_t nitems = 0;
        int depth = 0;
        char *start = inner;
        for (char *c = inner; ; ++c) {
            if (*c == '(') ++depth;
            else if (*c == ')') --depth;
            if ((*c == ',' && depth == 0) || *c == 0) {
                char saved = *c;
                *c = 0;
                trim_inplace(start);
                if (!start[0]) return "empty alternative in union";
                if (nitems >= JBO_TYPE_MAX_ALTS) return "union exceeds maximum of 16 alternatives";
                const char *err = parse_type_desc(start, &items[nitems++]);
                if (err) return err;
                *c = saved;
                if (!saved) break;
                start = c + 1;
            }
        }
        return jbo_type_desc_make_union(out, items, nitems);
    }

    /* optional of T1 or T2 ... -> fanta pe T1 ja T2 ... */
    if (!strncmp(buf, "fanta", 5) && isspace((unsigned char)buf[5])) {
        const char *p = buf + 5;
        while (isspace((unsigned char)*p)) ++p;
        if (!strncmp(p, "pe", 2) && isspace((unsigned char)p[2])) {
            p += 2;
            while (isspace((unsigned char)*p)) ++p;
        }
        if (!*p) return "empty optional is not allowed";
        char inner[512];
        strncpy(inner, p, sizeof inner - 1);
        inner[sizeof inner - 1] = 0;
        JboTypeDesc items[JBO_TYPE_MAX_ALTS];
        size_t nitems = 0;
        char *cur = inner;
        while (*cur) {
            while (isspace((unsigned char)*cur)) ++cur;
            if (!*cur) break;
            /* Split on top-level ' ja ' (or) */
            char *sep = NULL;
            int depth = 0;
            for (char *c = cur; *c; ++c) {
                if (*c == '(') ++depth;
                else if (*c == ')') --depth;
                else if (depth == 0 && !strncmp(c, " ja ", 4)) {
                    sep = c;
                    break;
                }
            }
            char saved = 0;
            if (sep) { saved = *sep; *sep = 0; }
            trim_inplace(cur);
            if (!cur[0]) return "empty alternative in optional";
            if (nitems >= JBO_TYPE_MAX_ALTS) return "optional exceeds maximum of 16 alternatives";
            const char *err = parse_type_desc(cur, &items[nitems++]);
            if (err) return err;
            if (!sep) break;
            *sep = saved;
            cur = sep + 4;
        }
        return jbo_type_desc_make_optional(out, items, nitems);
    }

    /* Simple concrete type */
    int kind = -1;
    if (buf[0] == '.') {
        if (!strcmp(buf, ".lerfu")) {
            kind = TY_STR;
        } else {
            int sdef = struct_find_def_by_raw(buf);
            if (sdef < 0) return "undefined struct field type";
            kind = TY_STRUCT_BASE + sdef;
        }
    } else {
        kind = type_parse(buf);
        if (kind < 0)
            return "invalid struct field type (use i8..i64, u8..u64, f32, f64, namcu, jetnu, lerfu, noda, .struct, gunma(...), or fanta pe ...)";
    }
    return jbo_type_desc_simple(out, kind);
}

static const char *parse_typed_value(const char *raw, size_t depth, int expected_kind,
                                     int strict_cast, int *out_kind,
                                     double *out_num, char *out_str, size_t scap) {
    char vbuf[1025];
    if (strlen(raw) >= sizeof vbuf) return "value too long";
    strcpy(vbuf, raw);
    trim_inplace(vbuf);
    if (!vbuf[0]) return "missing value";

    /* Explicit cast: <expr> mei <type>  (English: <expr> as <type>) */
    int explicit_kind = -1;
    char *mei = NULL;
    int in_q = 0;
    for (char *c = vbuf; *c; ++c) {
        if (*c == '"') in_q = !in_q;
        else if (!in_q && !strncmp(c, " mei ", 5)) mei = c;
    }
    if (mei) {
        *mei = 0;
        char tbuf[64];
        strncpy(tbuf, mei + 5, sizeof tbuf - 1);
        tbuf[sizeof tbuf - 1] = 0;
        trim_inplace(tbuf);
        trim_inplace(vbuf);
        explicit_kind = type_parse(tbuf);
        if (explicit_kind < 0) return "invalid type after mei/as";
    }

    if (!strcmp(vbuf, "noda") || !strcmp(vbuf, "nothing") || !strcmp(vbuf, "void")) {
        *out_kind = explicit_kind >= 0 ? explicit_kind : TY_VOID;
        *out_num = 0;
        if (out_str && scap) out_str[0] = 0;
        return NULL;
    }

    char sbuf[MAX_FIELD_STR];
    int quoted = parse_quoted(vbuf, sbuf, sizeof sbuf);
    if (quoted < 0) return "string value exceeds 127 characters";
    if (quoted) {
        if (explicit_kind >= 0 && explicit_kind != TY_STR)
            return "type mismatch: cannot cast string to non-string type";
        *out_kind = TY_STR;
        *out_num = 0;
        if (out_str && scap) {
            strncpy(out_str, sbuf, scap - 1);
            out_str[scap - 1] = 0;
        }
        return NULL;
    }

    int bval = 0;
    if (parse_bool_literal(vbuf, &bval) && explicit_kind < 0 &&
        (!strcmp(vbuf, "true") || !strcmp(vbuf, "false") || !strcmp(vbuf, "jetnu") || !strcmp(vbuf, "jitfa"))) {
        *out_kind = TY_BOOL;
        *out_num = bval ? 1.0 : 0.0;
        if (out_str && scap) out_str[0] = 0;
        return NULL;
    }

    double num = 0;
    int is_bool = 0;
    const char *err = eval_expr(vbuf, depth, &num, &is_bool);
    if (err) return err;
    if (is_bool) {
        if (explicit_kind >= 0 && explicit_kind != TY_BOOL)
            return "type mismatch: cannot assign boolean to numeric type";
        *out_kind = TY_BOOL;
        *out_num = num > 0 ? 1.0 : 0.0;
        return NULL;
    }

    if (explicit_kind >= 0) {
        double cast = 0;
        err = type_check_and_cast(explicit_kind, num, 0, &cast);
        if (err) return err;
        *out_kind = explicit_kind;
        *out_num = cast;
        return NULL;
    }

    if (strict_cast) {
        /* Deferred union/optional: do NOT implicitly convert numeric literals; require `as`/`mei` */
        return "numeric value for union/optional field requires explicit type cast (e.g. '0 as i32' / '0 mei i32')";
    }

    if (expected_kind >= 0 && (type_is_numeric(expected_kind) || expected_kind == TY_BOOL)) {
        double cast = 0;
        err = type_check_and_cast(expected_kind, num, 0, &cast);
        if (err) return err;
        *out_kind = expected_kind;
        *out_num = cast;
        return NULL;
    }

    *out_kind = TY_F64;
    *out_num = num;
    return NULL;
}

static const char *finalize_pending_field(void) {
    if (!pending_struct || pending_field_idx < 0) return NULL;
    StructField *f = &pending_struct->fields[pending_field_idx];
    pending_field_idx = -1;
    if (!f->has_type)
        return "field declaration is missing required 'type is <type>' ('klesi du <type>') attribute";
    if (f->has_default) {
        if (f->desc.form == JBO_TYPE_SIMPLE) {
            if (f->default_kind != f->desc.kind)
                return "default value type does not match declared field type";
        } else {
            if (!jbo_type_desc_allows(&f->desc, f->default_kind)) {
                if (!(f->desc.form == JBO_TYPE_OPTIONAL && f->default_kind == TY_VOID))
                    return "default value type is not permitted by declared union/optional";
            }
        }
    }
    return NULL;
}

static const char *apply_field_attr(StructField *f, const char *line, size_t depth) {
    const char *du = strstr(line, " du ");
    if (!du) return "expected '<attribute> du <value>' ('<attribute> is <value>') inside field declaration";
    char attr[64];
    size_t al = (size_t)(du - line);
    if (al >= sizeof attr) return "field attribute name too long";
    memcpy(attr, line, al);
    attr[al] = 0;
    trim_inplace(attr);
    const char *val = du + 4;
    while (isspace((unsigned char)*val)) ++val;

    if (!strcmp(attr, "klesi") || !strcmp(attr, "type")) {
        if (f->has_type) return "duplicate 'type' ('klesi') attribute in field declaration";
        const char *err = parse_type_desc(val, &f->desc);
        if (err) return err;
        f->kind = (f->desc.form == JBO_TYPE_SIMPLE) ? f->desc.kind : -1;
        f->has_type = 1;
        return NULL;
    }
    if (!strcmp(attr, "censa") || !strcmp(attr, "default")) {
        if (f->has_default) return "duplicate 'default' ('censa') attribute in field declaration";
        /* Note: if type appears after default, parse loosely and validate in finalize_pending_field */
        int expected = (f->has_type && f->desc.form == JBO_TYPE_SIMPLE) ? f->desc.kind : -1;
        int strict = (f->has_type && f->desc.form != JBO_TYPE_SIMPLE) ? 1 : 0;
        const char *err = parse_typed_value(val, depth, expected, strict,
                                            &f->default_kind, &f->default_num,
                                            f->default_str, sizeof f->default_str);
        if (err) return err;
        f->has_default = 1;
        return NULL;
    }
    if (!strcmp(attr, "binxo") || !strcmp(attr, "mutable")) {
        if (f->has_mutable) return "duplicate 'mutable' ('binxo') attribute in field declaration";
        int bv = 1;
        if (!parse_bool_literal(val, &bv))
            return "expected boolean (true/false) for 'mutable' ('binxo')";
        f->is_mutable = bv;
        f->has_mutable = 1;
        return NULL;
    }
    if (!strcmp(attr, "facki") || !strcmp(attr, "observable")) {
        if (f->has_observable) return "duplicate 'observable' ('facki') attribute in field declaration";
        int bv = 1;
        if (!parse_bool_literal(val, &bv))
            return "expected boolean (true/false) for 'observable' ('facki')";
        f->is_observable = bv;
        f->has_observable = 1;
        return NULL;
    }
    return "unknown field attribute (expected type/klesi, default/censa, mutable/binxo, or observable/facki)";
}

static const char *split_attr_start(const char *s, const char **out_rest) {
    /* Locate inline attribute right after `ckaji .name ...`, e.g. `ckaji .breed klesi du ...` */
    static const char *const kws[] = {"klesi du ", "censa du ", "binxo du ", "facki du ",
                                      "type is ", "default is ", "mutable is ", "observable is ", NULL};
    for (int i = 0; kws[i]; ++i) {
        size_t kl = strlen(kws[i]);
        if (!strncmp(s, kws[i], kl)) {
            if (out_rest) *out_rest = s;
            return NULL;
        }
    }
    return NULL;
}

const char *struct_stmt(const char *line, size_t depth) {
    if (!strncmp(line, "judri", 5) && isspace((unsigned char)line[5])) {
        /* Address-of rebinding:
         *   judri .foo du judri .bar        (rebind handle to another instance)
         *   judri .my .str du .c_func()     (bind .lerfu char[]/u8 to shared C char* ptr)
         */
        const char *p = line + 5;
        while (isspace((unsigned char)*p)) ++p;
        char lhs[64];
        size_t ll = 0;
        if (*p == '.') {
            for (;;) {
                if (*p != '.') break;
                ++p;
                const char *seg = p;
                while (*p && (isalnum((unsigned char)*p) || *p == '_')) ++p;
                size_t sl = (size_t)(p - seg);
                if (!sl) return "invalid left-hand name after judri/address of";
                if (ll > 0 && ll + 1 < sizeof lhs) lhs[ll++] = '_';
                if (ll + sl >= sizeof lhs) return "left-hand name too long after judri/address of";
                memcpy(lhs + ll, seg, sl);
                ll += sl;
                const char *sp = p;
                while (isspace((unsigned char)*sp)) ++sp;
                if (*sp == '.') { p = sp; continue; }
                break;
            }
        } else {
            const char *le = p;
            while (*le && (isalnum((unsigned char)*le) || *le == '_')) ++le;
            ll = (size_t)(le - p);
            if (!ll || ll >= sizeof lhs) return "invalid left-hand name after judri/address of";
            memcpy(lhs, p, ll);
            p = le;
        }
        lhs[ll] = 0;
        while (isspace((unsigned char)*p)) ++p;
        if (!strncmp(p, "du", 2) && isspace((unsigned char)p[2])) p += 2;
        else if (*p == '=' && p[1] != '=') ++p;
        else return "expected 'du'/'is' or '=' after address of <lhs>";
        while (isspace((unsigned char)*p)) ++p;
        if (!strncmp(p, "judri", 5) && isspace((unsigned char)p[5])) {
            p += 5;
            while (isspace((unsigned char)*p)) ++p;
            if (*p == '.') ++p;
            const char *re = p;
            while (*re && (isalnum((unsigned char)*re) || *re == '_')) ++re;
            size_t rl = (size_t)(re - p);
            char rhs[64];
            if (!rl || rl >= sizeof rhs) return "invalid target name after judri/address of";
            memcpy(rhs, p, rl); rhs[rl] = 0;
            return struct_rebind(lhs, rhs, depth);
        }
        /* Pointer-returning expression (e.g. .some .c .func() / minde ... fanmo minde) */
        double addr_val = 0;
        int is_bool = 0;
        const char *err = eval_expr(p, depth, &addr_val, &is_bool);
        if (err) return err;
        if (is_bool || !isfinite(addr_val) || addr_val < 0)
            return "expected a non-negative pointer address after du/is";
        return struct_bind_lerfu_ptr(lhs, (unsigned long long)addr_val, depth);
    }
    if (!strncmp(line, "fanmo stura", 11) && !line[11]) {
        if (!pending_struct) return "unmatched fanmo stura";
        const char *ferr = finalize_pending_field();
        pending_struct = NULL;
        return ferr;
    }
    if (pending_struct) {
        while (isspace((unsigned char)*line)) ++line;
        if (!strncmp(line, "ckaji ", 6) || !strncmp(line, "field ", 6)) {
            const char *ferr = finalize_pending_field();
            if (ferr) return ferr;
            const char *p = line + 6;
            while (isspace((unsigned char)*p)) ++p;
            if (*p == '.') ++p;
            const char *ne = p;
            while (*ne && (isalnum((unsigned char)*ne) || *ne == '_')) ++ne;
            size_t nl = (size_t)(ne - p);
            char fname[64];
            if (!nl || nl >= sizeof fname) return "invalid field name after ckaji/field";
            memcpy(fname, p, nl);
            fname[nl] = 0;
            if (!is_ident(fname)) return "invalid struct field name";
            if (find_field(pending_struct, fname) >= 0) return "duplicate struct field";
            if (pending_struct->nfields == MAX_FIELDS) return "struct exceeds 32 fields";
            StructField *f = &pending_struct->fields[pending_struct->nfields];
            memset(f, 0, sizeof *f);
            strcpy(f->name, fname);
            f->kind = -1;
            f->is_mutable = 1;
            f->is_observable = 1;
            pending_field_idx = (int)pending_struct->nfields++;
            const char *rest = ne;
            while (isspace((unsigned char)*rest)) ++rest;
            if (*rest) {
                (void)split_attr_start(rest, NULL);
                return apply_field_attr(f, rest, depth);
            }
            return NULL;
        }
        if (pending_field_idx >= 0) {
            return apply_field_attr(&pending_struct->fields[pending_field_idx], line, depth);
        }
        if (strchr(line, ':'))
            return "legacy '<field>: <type>' syntax is deprecated; use 'ckaji .<name> klesi du <type>.'";
        return "expected 'ckaji .<name>' ('field .<name>') declaration inside stura body";
    }
    if (!strncmp(line, "stura", 5) && (!line[5] || isspace((unsigned char)line[5]))) {
        if (ndefs == MAX_STRUCTS) return "too many struct definitions";
        const char *hdr = line + 5;
        while (isspace((unsigned char)*hdr)) ++hdr;
        char hdr_buf[256];
        const char *first_field = NULL;
        const char *ck = strstr(hdr, " ckaji ");
        if (!ck) ck = strstr(hdr, " field ");
        if (ck) {
            size_t hl = (size_t)(ck - hdr);
            if (hl >= sizeof hdr_buf) return "struct name too long";
            memcpy(hdr_buf, hdr, hl);
            hdr_buf[hl] = 0;
            trim_inplace(hdr_buf);
            /* Strip optional trailing 'has' */
            size_t bl = strlen(hdr_buf);
            if (bl > 4 && !strcmp(hdr_buf + bl - 4, " has")) {
                hdr_buf[bl - 4] = 0;
                trim_inplace(hdr_buf);
            }
            first_field = ck + 1;
        } else if (strchr(hdr, ':')) {
            return "legacy '<field>: <type>' syntax is deprecated; use 'ckaji .<name> klesi du <type>.'";
        } else {
            if (strlen(hdr) >= sizeof hdr_buf) return "struct name too long";
            strcpy(hdr_buf, hdr);
            trim_inplace(hdr_buf);
            size_t bl = strlen(hdr_buf);
            if (bl > 4 && !strcmp(hdr_buf + bl - 4, " has")) {
                hdr_buf[bl - 4] = 0;
                trim_inplace(hdr_buf);
            }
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
        /* Syntax: cnino .dotted .name <instance_name> [.garbage .collectible <bool>] */
        const char *p = line + 6;
        while (isspace((unsigned char)*p)) ++p;
        if (*p != '.') return "expected dotted struct type after cnino";
        int gc_enabled = 1;
        char decl_buf[256];
        const char *gc_pos = strstr(p, ".garbage .collectible");
        const char *last_tok = line + strlen(line);
        if (gc_pos) {
            size_t head_len = (size_t)(gc_pos - p);
            if (head_len >= sizeof decl_buf) return "struct declaration too long";
            memcpy(decl_buf, p, head_len);
            decl_buf[head_len] = 0;
            trim_inplace(decl_buf);
            const char *gp = gc_pos + strlen(".garbage .collectible");
            while (isspace((unsigned char)*gp) || *gp == '=' || *gp == ':') ++gp;
            if (!strncmp(gp, "du", 2) && isspace((unsigned char)gp[2])) {
                gp += 2;
                while (isspace((unsigned char)*gp)) ++gp;
            }
            if (!strncmp(gp, "false", 5) || !strncmp(gp, "jitfa", 5) || !strncmp(gp, "no", 2) || *gp == '0')
                gc_enabled = 0;
            else if (!strncmp(gp, "true", 4) || !strncmp(gp, "jetnu", 5) || !strncmp(gp, "go'i", 4) || !strncmp(gp, "yes", 3) || *gp == '1')
                gc_enabled = 1;
            else
                return "expected bool (true/false) for .garbage .collectible";
            p = decl_buf;
            last_tok = decl_buf + strlen(decl_buf);
        }
        /* Extract dotted segments up to the trailing identifier (instance name). */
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
        si->ref_count = 1;
        si->alive = 1;
        si->from_c = 0;
        si->gc_enabled = gc_enabled;
        si->scope_level = (int)depth;
        si->target_id = -1;
        si->mem = jbo_calloc(TY_STRUCT_BASE + did, 1, sizeof si->nums);
        if (!si->mem) return "out of memory allocating struct in global memory pool";
        jbo_set_gc_flags(si->mem, 0, gc_enabled);
        /* RFC-012: initialize per-instance field defaults & deferred resolution state */
        const StructDef *sd = &defs[did];
        for (size_t fi = 0; fi < sd->nfields; ++fi) {
            const StructField *f = &sd->fields[fi];
            if (f->has_default) {
                if (f->default_kind == TY_STR)
                    strcpy(si->strs[fi], f->default_str);
                else
                    si->nums[fi] = f->default_num;
                if (f->desc.form == JBO_TYPE_OPTIONAL && f->default_kind == TY_VOID) {
                    si->field_resolved[fi] = 0;
                    si->field_assigned_kind[fi] = TY_VOID;
                } else {
                    si->field_resolved[fi] = 1;
                    si->field_assigned_kind[fi] = f->default_kind;
                }
                si->field_init_written[fi] = 1;
            } else if (f->desc.form == JBO_TYPE_OPTIONAL) {
                si->field_resolved[fi] = 0;
                si->field_assigned_kind[fi] = TY_VOID;
            } else if (f->desc.form == JBO_TYPE_UNION) {
                si->field_resolved[fi] = 0;
                si->field_assigned_kind[fi] = -1;
            } else {
                si->field_resolved[fi] = 1;
                si->field_assigned_kind[fi] = f->kind;
            }
        }
        if (did == lerfu_def_id) {
            uint64_t ptr = arena_alloc(0, 16);
            if (!ptr) return "out of memory allocating .lerfu buffer";
            sync_lerfu_fields(si, ptr);
            MemEntry *buf = jbo_find_by_ptr((uintptr_t)ptr);
            if (buf) {
                jbo_set_gc_flags(buf, 0, gc_enabled);
                jbo_add_child(si->mem, buf);
            }
        }
        return NULL;
    }
    /* Handle direct .lerfu instance assignment or print */
    {
        const char *s = line;
        while (isspace((unsigned char)*s)) ++s;
        size_t nl = 0;
        while (isalnum((unsigned char)s[nl]) || s[nl] == '_') ++nl;
        if (nl > 0 && nl < 64) {
            char iname[64];
            memcpy(iname, s, nl); iname[nl] = 0;
            if (struct_is_lerfu(iname)) {
                const char *r = s + nl;
                while (isspace((unsigned char)*r)) ++r;
                int iid = find_inst(iname);
                StructInst *si = &insts[iid];
                uint64_t ptr = (uint64_t)si->nums[0];
                if (!*r) {
                    size_t slen = arena_len(ptr);
                    uint8_t *raw = arena_raw(ptr, NULL);
                    char out[MAX_FIELD_STR];
                    if (slen >= sizeof out) slen = sizeof out - 1;
                    if (raw && slen) memcpy(out, raw, slen);
                    out[slen] = 0;
                    return emit_print(out) ? NULL : "too many statements";
                }
                if (*r == '=' && r[1] != '=') {
                    char vbuf[1025];
                    if (strlen(r + 1) >= sizeof vbuf) return ".lerfu value too long";
                    strcpy(vbuf, r + 1);
                    trim_inplace(vbuf);
                    char sbuf[MAX_FIELD_STR];
                    int quoted = parse_quoted(vbuf, sbuf, sizeof sbuf);
                    if (quoted < 0) return ".lerfu string exceeds 127 characters";
                    if (!quoted) return "type mismatch: .lerfu requires a quoted string";
                    size_t slen = strlen(sbuf);
                    ptr = arena_realloc(ptr, slen, slen < 16 ? 16 : slen);
                    if (!ptr) return "out of memory resizing .lerfu buffer";
                    uint8_t *raw = arena_raw(ptr, NULL);
                    if (slen) memcpy(raw, sbuf, slen);
                    sync_lerfu_fields(si, ptr);
                    return NULL;
                }
            }
        }
    }
    char inst[64], field[64];
    const char *rest = NULL;
    if (!split_member(line, inst, sizeof inst, field, sizeof field, &rest))
        return "invalid struct statement";
    while (isspace((unsigned char)*rest)) ++rest;
    int is_self = !strcmp(inst, "sevzi");
    int iid = find_inst(inst);
    StructInst *si = &insts[iid];
    StructDef *d = &defs[si->def_id];
    int fid = find_field(d, field);
    if (fid < 0) return "unknown struct field";
    const StructField *f = &d->fields[fid];

    /* RFC-012 introspection: <inst>.<field>.assigned.type */
    if (!strcmp(rest, ".assigned.type") || !strcmp(rest, ".assigned .type")) {
        if (!f->is_observable && !is_self)
            return "cannot access non-observable struct field outside struct methods";
        char tbuf[128];
        if (!si->field_resolved[fid]) {
            if (f->desc.form == JBO_TYPE_OPTIONAL)
                strcpy(tbuf, type_name(TY_VOID));
            else
                jbo_type_desc_format(&f->desc, tbuf, sizeof tbuf);
        } else {
            strncpy(tbuf, type_name(si->field_assigned_kind[fid]), sizeof tbuf - 1);
            tbuf[sizeof tbuf - 1] = 0;
        }
        return emit_print(tbuf) ? NULL : "too many statements";
    }

    if (!f->is_observable && !is_self)
        return "cannot access non-observable struct field outside struct methods";

    int eff_kind = si->field_resolved[fid] ? si->field_assigned_kind[fid] : f->kind;

    if (*rest == '=' && rest[1] != '=') {
        if (!f->is_mutable && si->field_init_written[fid])
            return "cannot modify immutable struct field after initialization";
        int is_deferred = (f->desc.form != JBO_TYPE_SIMPLE);
        int expected = is_deferred ? -1 : f->desc.kind;
        int val_kind = -1;
        double val_num = 0;
        char val_str[MAX_FIELD_STR] = {0};
        const char *err = parse_typed_value(rest + 1, depth, expected, is_deferred,
                                            &val_kind, &val_num, val_str, sizeof val_str);
        if (err) return err;

        if (f->desc.form == JBO_TYPE_UNION) {
            if (!si->field_resolved[fid]) {
                if (!jbo_type_desc_allows(&f->desc, val_kind))
                    return "type mismatch: value type is not permitted by union";
                si->field_resolved[fid] = 1;
                si->field_assigned_kind[fid] = val_kind;
            } else if (val_kind != si->field_assigned_kind[fid]) {
                return "type mismatch: cannot change resolved union field type";
            }
        } else if (f->desc.form == JBO_TYPE_OPTIONAL) {
            if (!si->field_resolved[fid]) {
                if (val_kind == TY_VOID) {
                    /* Assigning nothing before resolution leaves optional unresolved */
                    si->field_assigned_kind[fid] = TY_VOID;
                } else {
                    if (!jbo_type_desc_allows(&f->desc, val_kind))
                        return "type mismatch: value type is not permitted by optional";
                    si->field_resolved[fid] = 1;
                    si->field_assigned_kind[fid] = val_kind;
                }
            } else {
                if (val_kind == TY_VOID)
                    return "cannot assign nothing to resolved optional field";
                if (val_kind != si->field_assigned_kind[fid])
                    return "type mismatch: cannot change resolved optional field type";
            }
        } else {
            if (val_kind != f->desc.kind)
                return "type mismatch: value type does not match field type";
        }

        if (val_kind == TY_STR) strcpy(si->strs[fid], val_str);
        else si->nums[fid] = val_num;
        si->field_init_written[fid] = 1;
        return NULL;
    }

    if ((rest[0] == '+' || rest[0] == '-' || rest[0] == '*' || rest[0] == '/') && rest[1] == '=') {
        if (!f->is_mutable && si->field_init_written[fid])
            return "cannot modify immutable struct field after initialization";
        char op = rest[0];
        if (eff_kind < 0 || eff_kind == TY_STR || eff_kind == TY_BOOL || eff_kind == TY_VOID)
            return "type mismatch: compound arithmetic requires a resolved numeric field";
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
        err = type_check_and_cast(eff_kind, res, 0, &cast);
        if (err) return err;
        si->nums[fid] = cast;
        return NULL;
    }

    if (!si->field_resolved[fid]) {
        char tbuf[128];
        if (f->desc.form == JBO_TYPE_OPTIONAL) strcpy(tbuf, type_name(TY_VOID));
        else jbo_type_desc_format(&f->desc, tbuf, sizeof tbuf);
        return emit_print(tbuf) ? NULL : "too many statements";
    }
    if (eff_kind == TY_VOID) return emit_print(type_name(TY_VOID)) ? NULL : "too many statements";
    if (eff_kind == TY_STR) return emit_print(si->strs[fid]) ? NULL : "too many statements";
    if (eff_kind == TY_BOOL) return emit_print(si->nums[fid] > 0 ? "true" : "false") ? NULL : "too many statements";
    char buf[64];
    double num = si->nums[fid];
    if (trunc(num) == num && fabs(num) <= 9007199254740991.0)
        snprintf(buf, sizeof buf, "%.0f", num == 0 ? 0 : num);
    else
        snprintf(buf, sizeof buf, "%.15g", num);
    return emit_print(buf) ? NULL : "too many statements";
}
