#include "array.h"
#include "arena.h"
#include "struct.h"
#include "compiler.h"
#include "types.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int type; /* ARR_NUM, ARR_STR, ARR_BOOL, or -1 (empty) */
    double num;
    char str[MAX_ARRAY_STR];
} ListItem;

typedef struct {
    ListItem key;
    ListItem val;
} MapEntry;

typedef struct {
    char name[64];
    int type; /* ARR_NUM/ARR_STR/ARR_BOOL for arrays, -1 for lists/maps */
    int elem_kind; /* TypeKind for fixed-width typed numeric arrays */
    int is_list;
    int is_map;
    size_t len;
    size_t cap;
    uint64_t ptr;
    double *nums;
    char (*strs)[MAX_ARRAY_STR];
    ListItem *items;
    MapEntry *entries;
} Array;

static Array arrays[MAX_ARRAYS];
static size_t narrays;

static int find_array(const char *name) {
    for (size_t i = 0; i < narrays; ++i)
        if (!strcmp(arrays[i].name, name)) return (int)i;
    return -1;
}

int array_exists(const char *name) { return find_array(name) >= 0; }
int array_get_type(const char *name) {
    int id = find_array(name);
    return id < 0 ? -1 : arrays[id].type;
}
int array_get_elem_kind(const char *name) {
    int id = find_array(name);
    return id < 0 ? -1 : arrays[id].elem_kind;
}
const char *array_extend(const char *dst_name, const char *src_name, size_t *out_len) {
    int did = find_array(dst_name);
    int sid = find_array(src_name);
    if (did < 0 || sid < 0) return "undefined array in .extend()";
    Array *dst = &arrays[did];
    Array *src = &arrays[sid];
    if (dst->elem_kind != src->elem_kind)
        return "type mismatch in .extend(): array element types must match";
    if (dst->len + src->len > MAX_ARRAY_LEN)
        return "array length exceeds 4096 in .extend()";
    size_t nlen = dst->len + src->len;
    size_t esz = 8;
    switch (dst->elem_kind) {
    case TY_I8: case TY_U8: case TY_BOOL: esz = 1; break;
    case TY_I16: case TY_U16: esz = 2; break;
    case TY_I32: case TY_U32: case TY_F32: esz = 4; break;
    default: esz = 8; break;
    }
    if (!dst->ptr) dst->ptr = arena_alloc(dst->len * esz, (dst->cap ? dst->cap : 4) * esz);
    if (!arena_realloc(dst->ptr, nlen * esz, nlen * esz))
        return "out of memory extending array";
    if (src->len && dst->elem_kind < TY_STRUCT_BASE) {
        if (nlen > dst->cap) {
            if (dst->type == ARR_STR) {
                char (*ns)[MAX_ARRAY_STR] = realloc(dst->strs, nlen * sizeof *dst->strs);
                if (!ns) return "out of memory extending string array";
                dst->strs = ns;
            } else {
                double *nn = realloc(dst->nums, nlen * sizeof *dst->nums);
                if (!nn) return "out of memory extending array";
                dst->nums = nn;
            }
            dst->cap = nlen;
        }
        if (dst->type == ARR_STR && src->strs)
            memcpy(dst->strs + dst->len, src->strs, src->len * sizeof *dst->strs);
        else if (src->nums)
            memcpy(dst->nums + dst->len, src->nums, src->len * sizeof *dst->nums);
    }
    dst->len = nlen;
    if (out_len) *out_len = nlen;
    return NULL;
}
const char *array_get_elem_num(const char *name, size_t idx, double *out_num, int *out_kind) {
    int id = find_array(name);
    if (id < 0) return "undefined array";
    Array *a = &arrays[id];
    if (idx >= a->len) return "array index out of bounds";
    *out_kind = a->elem_kind;
    if (a->elem_kind < TY_STRUCT_BASE && a->nums) *out_num = a->nums[idx];
    else *out_num = 0;
    return NULL;
}
size_t array_get_len(const char *name) {
    int id = find_array(name);
    return id < 0 ? 0 : arrays[id].len;
}
size_t array_get_cap(const char *name) {
    int id = find_array(name);
    return id < 0 ? 0 : arena_cap(arrays[id].ptr) / 8;
}
uint64_t array_get_ptr(const char *name) {
    int id = find_array(name);
    return id < 0 ? 0 : arrays[id].ptr;
}

int array_create_anon(int elem_kind, size_t len, char *out_name, size_t cap) {
    static size_t anon_seq;
    if (narrays >= MAX_ARRAYS || len > MAX_ARRAY_LEN) return 0;
    char name[64];
    snprintf(name, sizeof name, "__arr_%zu", ++anon_seq);
    if (strlen(name) + 1 > cap) return 0;
    int type = elem_kind == TY_STR ? ARR_STR : (elem_kind == TY_BOOL ? ARR_BOOL : ARR_NUM);
    Array *a = &arrays[narrays++];
    memset(a, 0, sizeof *a);
    strcpy(a->name, name);
    a->type = type;
    a->elem_kind = elem_kind;
    a->len = len;
    a->cap = len;
    size_t esz = 8;
    switch (elem_kind) {
    case TY_I8: case TY_U8: case TY_BOOL: esz = 1; break;
    case TY_I16: case TY_U16: esz = 2; break;
    case TY_I32: case TY_U32: case TY_F32: esz = 4; break;
    default: esz = 8; break;
    }
    a->ptr = arena_alloc(len * esz, (len ? len : 4) * esz);
    if (!a->ptr) { --narrays; return 0; }
    if (len && elem_kind < TY_STRUCT_BASE) {
        if (type == ARR_STR) a->strs = calloc(len, sizeof *a->strs);
        else a->nums = calloc(len, sizeof *a->nums);
    }
    strcpy(out_name, name);
    return 1;
}

static size_t elem_byte_size(int elem_kind) {
    switch (elem_kind) {
    case TY_I8: case TY_U8: case TY_BOOL: return 1;
    case TY_I16: case TY_U16: return 2;
    case TY_I32: case TY_U32: case TY_F32: return 4;
    default: return 8;
    }
}

static int ensure_backing(Array *a, size_t new_cap) {
    if (a->is_list || a->is_map) return 1;
    if (new_cap == 0) return 1;
    if (a->type == ARR_STR) {
        char (*nstrs)[MAX_ARRAY_STR] = realloc(a->strs, new_cap * sizeof *a->strs);
        if (!nstrs) return 0;
        if (new_cap > a->cap) memset(nstrs + a->cap, 0, (new_cap - a->cap) * sizeof *a->strs);
        a->strs = nstrs;
    } else if (a->elem_kind >= TY_STRUCT_BASE) {
        /* Struct elements tracked in arena slots */
    } else {
        double *nnums = realloc(a->nums, new_cap * sizeof *a->nums);
        if (!nnums) return 0;
        if (new_cap > a->cap) memset(nnums + a->cap, 0, (new_cap - a->cap) * sizeof *a->nums);
        a->nums = nnums;
    }
    a->cap = new_cap;
    return 1;
}

const char *array_sized_method(const char *name, const char *method,
                               const double *args, size_t nargs,
                               double *out_num, int *out_kind) {
    int id = find_array(name);
    if (id < 0) return "undefined array";
    Array *a = &arrays[id];
    size_t esz = elem_byte_size(a->elem_kind);
    if (!a->ptr) a->ptr = arena_alloc(a->len * esz, (a->cap ? a->cap : 4) * esz);
    if (!strcmp(method, ".len")) {
        if (nargs != 0) return ".len() takes no arguments";
        *out_num = (double)a->len;
        *out_kind = TY_U64;
        return NULL;
    }
    if (!strcmp(method, ".cap")) {
        if (nargs != 0) return ".cap() takes no arguments";
        *out_num = (double)(arena_cap(a->ptr) / esz);
        *out_kind = TY_U64;
        return NULL;
    }
    if (!strcmp(method, ".ptr")) {
        if (nargs != 0) return ".ptr() takes no arguments";
        *out_num = (double)a->ptr;
        *out_kind = TY_U64;
        return NULL;
    }
    if (!strcmp(method, ".reserve")) {
        if (nargs != 1) return ".reserve(cap) expects 1 argument";
        if (!isfinite(args[0]) || args[0] < 0 || args[0] > MAX_ARRAY_LEN)
            return "array reserve capacity out of range (0..4096)";
        size_t req = (size_t)args[0];
        uint64_t np = arena_reserve(a->ptr, req * esz);
        if (!np) return "out of memory reserving array";
        a->ptr = np;
        if (req > a->cap && !ensure_backing(a, req)) return "out of memory reserving array";
        *out_num = (double)(arena_cap(a->ptr) / esz);
        *out_kind = TY_U64;
        return NULL;
    }
    if (!strcmp(method, ".resize") || !strcmp(method, ".zmadu")) {
        if (nargs != 1) return ".resize(len) expects 1 argument";
        if (!isfinite(args[0]) || args[0] < 0 || args[0] > MAX_ARRAY_LEN || trunc(args[0]) != args[0])
            return "array resize length must be integer 0..4096";
        size_t nlen = (size_t)args[0];
        uint64_t np = arena_realloc(a->ptr, nlen * esz, nlen * esz);
        if (!np) return "out of memory resizing array";
        a->ptr = np;
        if (nlen > a->cap && !ensure_backing(a, nlen)) return "out of memory resizing array";
        a->len = nlen;
        *out_num = (double)a->len;
        *out_kind = TY_U64;
        return NULL;
    }
    if (!strcmp(method, ".grow") || !strcmp(method, ".jmina")) {
        if (nargs != 1) return ".grow(delta) expects 1 argument";
        if (!isfinite(args[0]) || trunc(args[0]) != args[0])
            return "array grow delta must be an integer";
        long long next = (long long)a->len + (long long)args[0];
        if (next < 0) next = 0;
        if (next > MAX_ARRAY_LEN) return "array length exceeds 4096";
        size_t nlen = (size_t)next;
        uint64_t np = arena_realloc(a->ptr, nlen * esz, nlen * esz);
        if (!np) return "out of memory growing array";
        a->ptr = np;
        if (nlen > a->cap && !ensure_backing(a, nlen)) return "out of memory growing array";
        a->len = nlen;
        *out_num = (double)a->len;
        *out_kind = TY_U64;
        return NULL;
    }
    return "unknown array method";
}

static int parse_type_word(const char *w, int *out_kind) {
    int k = type_parse(w);
    if (k < 0 || k == TY_VOID) return -1;
    if (out_kind) *out_kind = k;
    if (k == TY_STR) return ARR_STR;
    if (k == TY_BOOL) return ARR_BOOL;
    return ARR_NUM;
}

static int is_ident(const char *s) {
    if (!*s || (!isalpha((unsigned char)*s) && *s != '_')) return 0;
    for (const char *p = s; *p; ++p)
        if (!isalnum((unsigned char)*p) && *p != '_') return 0;
    return 1;
}

static const char *trim(const char *s, char *out, size_t cap) {
    while (isspace((unsigned char)*s)) ++s;
    size_t len = strlen(s);
    while (len && isspace((unsigned char)s[len - 1])) --len;
    if (len >= cap) return NULL;
    memcpy(out, s, len);
    out[len] = 0;
    return out;
}

const char *array_decl(const char *line, size_t depth) {
    /* Syntax: cnino liste <name> [vasru <n>] <type> */
    char buf[1025];
    if (!trim(line, buf, sizeof buf)) return "array declaration too long";
    char *toks[64];
    int n = 0;
    for (char *p = buf; *p && n < 64; ) {
        while (isspace((unsigned char)*p)) ++p;
        if (!*p) break;
        toks[n++] = p;
        while (*p && !isspace((unsigned char)*p)) ++p;
        if (*p) *p++ = 0;
    }
    if (n < 3 || strcmp(toks[0], "cnino"))
        return "expected: cnino liste <name> [vasru <n>] <type>, cnino porsi <name>, or cnino mapti <name>";
    int is_list = !strcmp(toks[1], "porsi");
    int is_map = !strcmp(toks[1], "mapti");
    if (!is_list && !is_map && strcmp(toks[1], "liste"))
        return "expected: cnino liste <name> [vasru <n>] <type>, cnino porsi <name>, or cnino mapti <name>";
    const char *name = toks[2];
    if (strlen(name) >= 64 || !is_ident(name)) return "invalid collection name";
    if (find_array(name) >= 0) return "array, list or map already declared";
    if (narrays == MAX_ARRAYS) return "too many collections";

    if (is_map) {
        if (n != 3) return "expected: cnino mapti <name>";
        Array *a = &arrays[narrays++];
        strcpy(a->name, name);
        a->type = -1;
        a->is_list = 0;
        a->is_map = 1;
        a->len = 0;
        a->cap = 0;
        a->nums = NULL;
        a->strs = NULL;
        a->items = NULL;
        a->entries = NULL;
        return NULL;
    }

    if (is_list) {
        size_t count_elems = 0;
        if (n != 3) {
            if (n < 5 || strcmp(toks[3], "vasru"))
                return "expected: cnino porsi <name> [vasru <n>]";
            char expr[1025] = {0};
            size_t used = 0;
            for (int i = 4; i < n; ++i) {
                size_t tl = strlen(toks[i]);
                if (used + tl + 2 >= sizeof expr) return "list size expression too long";
                if (used) expr[used++] = ' ';
                memcpy(expr + used, toks[i], tl);
                used += tl;
            }
            expr[used] = 0;
            double d = 0;
            int is_bool = 0;
            const char *err = eval_expr(expr, depth, &d, &is_bool);
            if (err) return err;
            if (is_bool || !isfinite(d) || d < 0 || d > MAX_ARRAY_LEN || trunc(d) != d)
                return "list length must be an integer 0..4096";
            count_elems = (size_t)d;
        }
        Array *a = &arrays[narrays++];
        strcpy(a->name, name);
        a->type = -1;
        a->is_list = 1;
        a->is_map = 0;
        a->len = count_elems;
        a->cap = count_elems;
        a->nums = NULL;
        a->strs = NULL;
        a->items = NULL;
        a->entries = NULL;
        if (count_elems) {
            a->items = calloc(count_elems, sizeof *a->items);
            if (!a->items) return "out of memory allocating list";
            for (size_t k = 0; k < count_elems; ++k) a->items[k].type = -1;
        }
        return NULL;
    }

    if (n < 4)
        return "expected: cnino liste <name> [vasru <n>] <type>";

    size_t count_elems = 0;
    int type_idx = 3;
    if (!strcmp(toks[3], "vasru")) {
        if (n < 6) return "expected: cnino liste <name> vasru <n> <type>";
        /* Join tokens between vasru and type word to allow expressions like 3 * 4. */
        char expr[1025] = {0};
        size_t used = 0;
        for (int i = 4; i < n - 1; ++i) {
            size_t tl = strlen(toks[i]);
            if (used + tl + 2 >= sizeof expr) return "array size expression too long";
            if (used) expr[used++] = ' ';
            memcpy(expr + used, toks[i], tl);
            used += tl;
        }
        expr[used] = 0;
        double d = 0;
        int is_bool = 0;
        const char *err = eval_expr(expr, depth, &d, &is_bool);
        if (err) return err;
        if (is_bool || !isfinite(d) || d < 0 || d > MAX_ARRAY_LEN || trunc(d) != d)
            return "array length must be an integer 0..4096";
        count_elems = (size_t)d;
        type_idx = n - 1;
    } else if (n != 4) {
        return "expected: cnino liste <name> [vasru <n>] <type>";
    }

    int elem_kind = TY_F64;
    int type = -1;
    if (toks[type_idx][0] == '.') {
        int sdef = struct_find_def_by_raw(toks[type_idx]);
        if (sdef < 0) return "undefined struct type for array elements";
        elem_kind = TY_STRUCT_BASE + sdef;
        type = ARR_NUM;
    } else {
        type = parse_type_word(toks[type_idx], &elem_kind);
    }
    if (type < 0) return "unknown array element type (use i8..i64, u8..u64, f32, f64, namcu, .lerfu, .struct or jetnu)";

    Array *a = &arrays[narrays++];
    strcpy(a->name, name);
    a->type = type;
    a->elem_kind = elem_kind;
    a->is_list = 0;
    a->is_map = 0;
    a->len = count_elems;
    a->cap = count_elems;
    a->ptr = arena_alloc(count_elems * elem_byte_size(elem_kind), (count_elems ? count_elems : 4) * elem_byte_size(elem_kind));
    if (!a->ptr) { --narrays; return "out of memory allocating array (exceeded --max-memory limit)"; }
    a->nums = NULL;
    a->strs = NULL;
    a->items = NULL;
    a->entries = NULL;
    if (count_elems && elem_kind < TY_STRUCT_BASE) {
        if (type == ARR_STR) {
            a->strs = calloc(count_elems, sizeof *a->strs);
            if (!a->strs) return "out of memory allocating string array";
        } else {
            a->nums = calloc(count_elems, sizeof *a->nums);
            if (!a->nums) return "out of memory allocating array";
        }
    }
    return NULL;
}

static const char *eval_index(const Array *a, const char *idx_expr, size_t depth, size_t *out) {
    double d = 0;
    int is_bool = 0;
    const char *err = eval_expr(idx_expr, depth, &d, &is_bool);
    if (err) return err;
    if (is_bool || !isfinite(d) || trunc(d) != d) return "array index must be an integer";
    if (d < 0 || (size_t)d >= a->len) return "array index out of bounds";
    *out = (size_t)d;
    return NULL;
}

static int parse_quoted_string(const char *val, char *out, size_t cap) {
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

static const char *list_ensure(Array *a, size_t idx) {
    if (idx >= MAX_ARRAY_LEN) return "list index out of bounds (max 4095)";
    if (idx >= a->cap) {
        size_t new_cap = a->cap ? a->cap : 8;
        while (new_cap <= idx) new_cap *= 2;
        if (new_cap > MAX_ARRAY_LEN) new_cap = MAX_ARRAY_LEN;
        ListItem *next = realloc(a->items, new_cap * sizeof *next);
        if (!next) return "out of memory growing list";
        for (size_t k = a->cap; k < new_cap; ++k) {
            next[k].type = -1;
            next[k].num = 0;
            next[k].str[0] = 0;
        }
        a->items = next;
        a->cap = new_cap;
    }
    if (idx >= a->len) a->len = idx + 1;
    return NULL;
}

static int keys_equal(const ListItem *a, const ListItem *b) {
    if (a->type != b->type) return 0;
    if (a->type == ARR_STR) return !strcmp(a->str, b->str);
    return a->num == b->num;
}

static const char *parse_any_item(const char *raw, size_t depth, ListItem *out) {
    char buf[1025];
    if (!trim(raw, buf, sizeof buf)) return "value too long";
    char sbuf[MAX_ARRAY_STR];
    int quoted = parse_quoted_string(buf, sbuf, sizeof sbuf);
    if (quoted < 0) return "string exceeds 127 characters";
    if (quoted) {
        out->type = ARR_STR;
        out->num = 0;
        strcpy(out->str, sbuf);
        return NULL;
    }
    double d = 0;
    int is_bool = 0;
    const char *err = eval_expr(buf, depth, &d, &is_bool);
    if (err) return err;
    if (is_bool) {
        out->type = ARR_BOOL;
        out->num = d > 0 ? 1.0 : 0.0;
    } else {
        out->type = ARR_NUM;
        out->num = d;
    }
    out->str[0] = 0;
    return NULL;
}

const char *array_assign(const char *name, const char *idx_expr, const char *val_expr, size_t depth) {
    int id = find_array(name);
    if (id < 0) return "undefined array/list/map";
    Array *a = &arrays[id];

    if (a->is_map) {
        ListItem key = {0}, val = {0};
        const char *err = parse_any_item(idx_expr, depth, &key);
        if (err) return err;
        err = parse_any_item(val_expr, depth, &val);
        if (err) return err;
        for (size_t k = 0; k < a->len; ++k) {
            if (keys_equal(&a->entries[k].key, &key)) {
                a->entries[k].val = val;
                return NULL;
            }
        }
        if (a->len == MAX_ARRAY_LEN) return "map capacity exceeded (max 4096)";
        if (a->len == a->cap) {
            size_t new_cap = a->cap ? a->cap * 2 : 8;
            if (new_cap > MAX_ARRAY_LEN) new_cap = MAX_ARRAY_LEN;
            MapEntry *next = realloc(a->entries, new_cap * sizeof *next);
            if (!next) return "out of memory growing map";
            a->entries = next;
            a->cap = new_cap;
        }
        a->entries[a->len].key = key;
        a->entries[a->len].val = val;
        ++a->len;
        return NULL;
    }

    char vbuf[1025];
    if (!trim(val_expr, vbuf, sizeof vbuf)) return "value too long";
    char sbuf[MAX_ARRAY_STR];
    int quoted = parse_quoted_string(vbuf, sbuf, sizeof sbuf);
    if (quoted < 0) return "string exceeds 127 characters";

    if (a->is_list) {
        double idxd = 0;
        int idx_bool = 0;
        const char *err = eval_expr(idx_expr, depth, &idxd, &idx_bool);
        if (err) return err;
        if (idx_bool || !isfinite(idxd) || idxd < 0 || trunc(idxd) != idxd)
            return "list index must be a non-negative integer";
        size_t idx = (size_t)idxd;
        err = list_ensure(a, idx);
        if (err) return err;
        if (quoted) {
            a->items[idx].type = ARR_STR;
            strcpy(a->items[idx].str, sbuf);
        } else {
            double d = 0;
            int is_bool = 0;
            err = eval_expr(vbuf, depth, &d, &is_bool);
            if (err) return err;
            if (is_bool) {
                a->items[idx].type = ARR_BOOL;
                a->items[idx].num = d > 0 ? 1.0 : 0.0;
            } else {
                a->items[idx].type = ARR_NUM;
                a->items[idx].num = d;
            }
        }
        return NULL;
    }

    size_t idx = 0;
    const char *err = eval_index(a, idx_expr, depth, &idx);
    if (err) return err;

    if (a->type == ARR_STR) {
        if (!quoted) return "type mismatch: string array requires a quoted string";
        strcpy(a->strs[idx], sbuf);
        return NULL;
    }
    if (quoted) return "type mismatch: cannot assign string to numeric/boolean array";
    double d = 0;
    int is_bool = 0;
    err = eval_expr(vbuf, depth, &d, &is_bool);
    if (err) return err;
    if (a->type == ARR_BOOL) {
        a->nums[idx] = d > 0 ? 1.0 : 0.0;
    } else {
        double cast = 0;
        err = type_check_and_cast(a->elem_kind, d, is_bool, &cast);
        if (err) return err;
        a->nums[idx] = cast;
    }
    return NULL;
}

const char *array_read(const char *name, const char *idx_expr, size_t depth,
                       int *out_type, double *out_num, const char **out_str) {
    int id = find_array(name);
    if (id < 0) return "undefined array/list/map";
    Array *a = &arrays[id];
    if (a->is_map) {
        ListItem key = {0};
        const char *err = parse_any_item(idx_expr, depth, &key);
        if (err) return err;
        for (size_t k = 0; k < a->len; ++k) {
            if (keys_equal(&a->entries[k].key, &key)) {
                const ListItem *v = &a->entries[k].val;
                *out_type = v->type;
                if (v->type == ARR_STR) *out_str = v->str;
                else *out_num = v->num;
                return NULL;
            }
        }
        *out_type = -1;
        *out_str = "";
        return NULL;
    }
    size_t idx = 0;
    const char *err = eval_index(a, idx_expr, depth, &idx);
    if (err) return err;
    *out_type = a->is_list ? a->items[idx].type : a->type;
    if (a->is_list) {
        if (a->items[idx].type == ARR_STR) *out_str = a->items[idx].str;
        else if (a->items[idx].type < 0) *out_str = "";
        else *out_num = a->items[idx].num;
    } else if (a->type == ARR_STR) *out_str = a->strs[idx];
    else *out_num = a->nums[idx];
    return NULL;
}

const char *array_len_stmt(const char *name, size_t *out_len) {
    int id = find_array(name);
    if (id < 0) return "undefined array";
    *out_len = arrays[id].len;
    return NULL;
}

static int emit_print(const char *text) {
    if (!reserve_instruction()) return 0;
    snprintf(messages[count], sizeof messages[0], "%s", text);
    code[count++] = (Instruction){PRINT, 0, 0, 0};
    return 1;
}

static int split_index(const char *s, char *name, size_t ncap, char *idx, size_t icap, const char **rest) {
    /* Verbal array indexing: cmima <idx> pe <name> (English: element <idx> of <name>) */
    if (!strncmp(s, "cmima", 5) && isspace((unsigned char)s[5])) {
        const char *ip = s + 5;
        while (isspace((unsigned char)*ip)) ++ip;
        const char *pe = strstr(ip, " pe ");
        if (!pe) return 0;
        size_t il = (size_t)(pe - ip);
        while (il && isspace((unsigned char)ip[il - 1])) --il;
        if (!il || il >= icap) return 0;
        memcpy(idx, ip, il);
        idx[il] = 0;
        const char *np = pe + 4;
        while (isspace((unsigned char)*np)) ++np;
        if (*np == '.') ++np;
        const char *ne = np;
        while (*ne && (isalnum((unsigned char)*ne) || *ne == '_')) ++ne;
        size_t nl = (size_t)(ne - np);
        if (!nl || nl >= ncap) return 0;
        memcpy(name, np, nl);
        name[nl] = 0;
        if (!is_ident(name)) return 0;
        *rest = ne;
        return 1;
    }
    const char *lb = strchr(s, '[');
    if (!lb) return 0;
    const char *rb = strchr(lb + 1, ']');
    if (!rb) return 0;
    size_t nl = (size_t)(lb - s);
    while (nl && isspace((unsigned char)s[nl - 1])) --nl;
    if (!nl || nl >= ncap) return 0;
    memcpy(name, s, nl);
    name[nl] = 0;
    if (!is_ident(name)) return 0;
    const char *ip = lb + 1;
    size_t il = (size_t)(rb - ip);
    while (il && isspace((unsigned char)*ip)) { ++ip; --il; }
    while (il && isspace((unsigned char)ip[il - 1])) --il;
    if (!il || il >= icap) return 0;
    memcpy(idx, ip, il);
    idx[il] = 0;
    *rest = rb + 1;
    return 1;
}

int array_is_stmt(const char *line) {
    if (!strncmp(line, "cnino", 5) && (!line[5] || isspace((unsigned char)line[5]))) return 1;
    if (!strncmp(line, "klani", 5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line, "jmina", 5) && isspace((unsigned char)line[5])) return 1;
    char name[64], idx[1025];
    const char *rest = NULL;
    if (split_index(line, name, sizeof name, idx, sizeof idx, &rest)) {
        while (isspace((unsigned char)*rest)) ++rest;
        if (!*rest || (*rest == '=' && rest[1] != '=')) return 1;
    }
    return 0;
}

const char *array_stmt(const char *line, size_t depth) {
    if (!strncmp(line, "cnino", 5) && (!line[5] || isspace((unsigned char)line[5])))
        return array_decl(line, depth);
    if (!strncmp(line, "jmina", 5) && isspace((unsigned char)line[5])) {
        const char *p = line + 5;
        while (isspace((unsigned char)*p)) ++p;
        const char *sp = p;
        while (*sp && !isspace((unsigned char)*sp)) ++sp;
        size_t nl = (size_t)(sp - p);
        if (!nl || nl >= 64) return "invalid list name";
        char name[64];
        memcpy(name, p, nl);
        name[nl] = 0;
        int id = find_array(name);
        if (id < 0) return "undefined list";
        if (!arrays[id].is_list) return "jmina requires a heterogeneous list (cnino porsi)";
        char idx_buf[32];
        snprintf(idx_buf, sizeof idx_buf, "%zu", arrays[id].len);
        return array_assign(name, idx_buf, sp, depth);
    }
    if (!strncmp(line, "klani", 5) && isspace((unsigned char)line[5])) {
        char name[64];
        if (!trim(line + 5, name, sizeof name)) return "invalid array name";
        size_t len = 0;
        const char *err = array_len_stmt(name, &len);
        if (err) return err;
        char buf[64];
        snprintf(buf, sizeof buf, "%zu", len);
        return emit_print(buf) ? NULL : "too many statements";
    }
    char name[64], idx[1025];
    const char *rest = NULL;
    if (!split_index(line, name, sizeof name, idx, sizeof idx, &rest))
        return "invalid array statement";
    while (isspace((unsigned char)*rest)) ++rest;
    if (*rest == '=' && rest[1] != '=')
        return array_assign(name, idx, rest + 1, depth);
    int type = 0;
    double num = 0;
    const char *str = NULL;
    const char *err = array_read(name, idx, depth, &type, &num, &str);
    if (err) return err;
    if (type == ARR_STR || type < 0) return emit_print(str) ? NULL : "too many statements";
    if (type == ARR_BOOL) return emit_print(num > 0 ? "true" : "false") ? NULL : "too many statements";
    char buf[64];
    if (trunc(num) == num && fabs(num) <= 9007199254740991.0)
        snprintf(buf, sizeof buf, "%.0f", num == 0 ? 0 : num);
    else
        snprintf(buf, sizeof buf, "%.15g", num);
    return emit_print(buf) ? NULL : "too many statements";
}
