#ifndef _WIN32
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#endif

#include "jbo_script.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__) && !defined(JBOCC_MCU)
#define JBO_SCRIPT_HAS_FORK 1
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

enum {
    SCRIPT_MAX_VARS     = 128,
    SCRIPT_MAX_HOSTS    = 64,
    SCRIPT_MAX_FUNCS    = 128,
    SCRIPT_MAX_PARAMS   = 16,
    SCRIPT_MAX_CODE     = 256,
    SCRIPT_MAX_CONSTS   = 128,
    SCRIPT_MAX_STACK    = 256,
    SCRIPT_DEFAULT_FUEL = 100000,
    SCRIPT_DEFAULT_DEPTH = 64,
    SCRIPT_DEFAULT_MEM  = 4u * 1024u * 1024u
};

/* Compact internal bytecode opcodes */
typedef enum {
    OP_CONST = 0,   /* push const[a] */
    OP_LOAD_LOCAL,  /* push frame local[a] */
    OP_STORE_LOCAL, /* pop into frame local[a] */
    OP_ADD,
    OP_SUB,
    OP_MUL,
    OP_DIV,
    OP_EQ,
    OP_LT,
    OP_GT,
    OP_JMP,         /* pc = a */
    OP_JMP_IF_ZERO, /* pop; if falsy pc = a */
    OP_CALL_NAME,   /* call const[a] (str) with b args */
    OP_RET          /* return top of stack */
} ScriptOp;

typedef struct {
    unsigned char op;
    uint16_t a;
    uint16_t b;
} ScriptInsn;

typedef struct {
    char name[64];
    size_t nargs;
    char params[SCRIPT_MAX_PARAMS][32];
    ScriptInsn code[SCRIPT_MAX_CODE];
    size_t ncode;
    JboValue consts[SCRIPT_MAX_CONSTS];
    char str_pool[SCRIPT_MAX_CONSTS][128];
    size_t nconsts;
    int used;
} ScriptFunc;

typedef struct {
    char name[64];
    JboValue val;
    char str_buf[128];
    int used;
} ScriptVar;

typedef struct {
    char name[64];
    JboScriptHostFn fn;
    void *ctx;
    int used;
} ScriptHost;

struct JboScriptVm {
    uint32_t caps;
    JboScriptLimits limits;
    JboScriptAlloc alloc;
    size_t mem_used;
    ScriptVar vars[SCRIPT_MAX_VARS];
    size_t nvars;
    ScriptHost hosts[SCRIPT_MAX_HOSTS];
    size_t nhosts;
    ScriptFunc funcs[SCRIPT_MAX_FUNCS];
    size_t nfuncs;
    uint64_t fuel_left;
    uint32_t call_depth;
    char last_error[256];
};

static void *vm_alloc(JboScriptVm *vm, size_t size) {
    if (vm && vm->limits.max_memory_bytes && vm->mem_used + size > vm->limits.max_memory_bytes)
        return NULL;
    void *p = (vm && vm->alloc.alloc) ? vm->alloc.alloc(size, vm->alloc.ud) : calloc(1, size);
    if (p && vm) vm->mem_used += size;
    return p;
}

static void vm_free(JboScriptVm *vm, void *ptr, size_t size) {
    if (!ptr) return;
    if (vm && vm->alloc.free) vm->alloc.free(ptr, vm->alloc.ud);
    else free(ptr);
    if (vm && vm->mem_used >= size) vm->mem_used -= size;
}

static void set_err(JboScriptVm *vm, const char *fmt, ...) {
    if (!vm) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(vm->last_error, sizeof vm->last_error, fmt, ap);
    va_end(ap);
}

static void trim_ws(char *s) {
    size_t len = strlen(s);
    while (len && isspace((unsigned char)s[len - 1])) s[--len] = 0;
    char *p = s;
    while (isspace((unsigned char)*p)) ++p;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

uint32_t jbo_script_resolve_caps(uint32_t req) {
    uint32_t caps = req;
    if (caps & JBO_CAP_SELF) caps = JBO_CAP_ALL;
    if (caps & JBO_CAP_EXEC) caps |= JBO_CAP_LEXER;
    if (caps & (JBO_CAP_ARITH | JBO_CAP_COLL | JBO_CAP_FUNCS | JBO_CAP_STRUCTS))
        caps |= JBO_CAP_EXEC | JBO_CAP_LEXER;
    if (caps & (JBO_CAP_COLL | JBO_CAP_STRUCTS | JBO_CAP_CONC))
        caps |= JBO_CAP_MEM;
    if (caps & (JBO_CAP_GPIO | JBO_CAP_FS | JBO_CAP_NET))
        caps |= JBO_CAP_FFI | JBO_CAP_EXEC | JBO_CAP_LEXER;
    return caps;
}

int jbo_script_has_cap(const JboScriptVm *vm, uint32_t cap) {
    return vm && (vm->caps & cap) == cap;
}

const char *jbo_script_isolation_mode(void) {
#if defined(JBO_SCRIPT_HAS_FORK)
    return "os-process (fork)";
#elif defined(__EMSCRIPTEN__)
    return "web-worker (browser fallback)";
#elif defined(JBOCC_MCU)
    return "vm-context (bare-metal fallback)";
#else
    return "vm-context (in-process fallback)";
#endif
}

JboScriptVm *jbo_script_create(uint32_t requested_caps,
                               const JboScriptLimits *limits,
                               const JboScriptAlloc *alloc) {
    size_t sz = sizeof(JboScriptVm);
    if (limits && limits->max_memory_bytes && sz > limits->max_memory_bytes)
        return NULL;
    JboScriptVm *vm = (alloc && alloc->alloc)
        ? (JboScriptVm *)alloc->alloc(sz, alloc->ud)
        : (JboScriptVm *)calloc(1, sz);
    if (!vm) return NULL;
    memset(vm, 0, sz);
    vm->caps = jbo_script_resolve_caps(requested_caps);
    vm->limits.max_fuel = (limits && limits->max_fuel) ? limits->max_fuel : SCRIPT_DEFAULT_FUEL;
    vm->limits.max_call_depth = (limits && limits->max_call_depth) ? limits->max_call_depth : SCRIPT_DEFAULT_DEPTH;
    vm->limits.max_memory_bytes = (limits && limits->max_memory_bytes) ? limits->max_memory_bytes : SCRIPT_DEFAULT_MEM;
    if (alloc) vm->alloc = *alloc;
    vm->mem_used = sz;
    return vm;
}

void jbo_script_destroy(JboScriptVm *vm) {
    if (!vm) return;
    JboScriptAlloc a = vm->alloc;
    if (a.free) a.free(vm, a.ud);
    else free(vm);
}

void jbo_script_reset(JboScriptVm *vm) {
    if (!vm) return;
    memset(vm->vars, 0, sizeof vm->vars);
    memset(vm->funcs, 0, sizeof vm->funcs);
    vm->nvars = 0;
    vm->nfuncs = 0;
    vm->call_depth = 0;
    vm->last_error[0] = 0;
}

const char *jbo_script_last_error(const JboScriptVm *vm) {
    return vm ? vm->last_error : "null VM";
}

void jbo_script_set_limits(JboScriptVm *vm, const JboScriptLimits *limits) {
    if (!vm || !limits) return;
    if (limits->max_fuel) vm->limits.max_fuel = limits->max_fuel;
    if (limits->max_call_depth) vm->limits.max_call_depth = limits->max_call_depth;
    if (limits->max_memory_bytes) vm->limits.max_memory_bytes = limits->max_memory_bytes;
}

size_t jbo_script_memory_used(const JboScriptVm *vm) {
    return vm ? vm->mem_used : 0;
}

int jbo_script_register_host(JboScriptVm *vm, const char *name,
                             JboScriptHostFn fn, void *ctx) {
    if (!vm || !name || !fn) return 0;
    if (!jbo_script_has_cap(vm, JBO_CAP_FFI)) {
        set_err(vm, "capability JBO_CAP_FFI not enabled");
        return 0;
    }
    for (size_t i = 0; i < vm->nhosts; ++i) {
        if (vm->hosts[i].used && !strcmp(vm->hosts[i].name, name)) {
            vm->hosts[i].fn = fn;
            vm->hosts[i].ctx = ctx;
            return 1;
        }
    }
    if (vm->nhosts >= SCRIPT_MAX_HOSTS) {
        set_err(vm, "host function table full");
        return 0;
    }
    ScriptHost *h = &vm->hosts[vm->nhosts++];
    snprintf(h->name, sizeof h->name, "%s", name);
    h->fn = fn;
    h->ctx = ctx;
    h->used = 1;
    return 1;
}

int jbo_script_set_global(JboScriptVm *vm, const char *name, JboValue val) {
    if (!vm || !name || !name[0]) return 0;
    ScriptVar *slot = NULL;
    for (size_t i = 0; i < vm->nvars; ++i) {
        if (vm->vars[i].used && !strcmp(vm->vars[i].name, name)) {
            slot = &vm->vars[i];
            break;
        }
    }
    if (!slot) {
        if (vm->nvars >= SCRIPT_MAX_VARS) {
            set_err(vm, "VM global variable table full");
            return 0;
        }
        slot = &vm->vars[vm->nvars++];
        snprintf(slot->name, sizeof slot->name, "%s", name);
        slot->used = 1;
    }
    if (val.kind == JBO_VAL_STR && val.as.str) {
        snprintf(slot->str_buf, sizeof slot->str_buf, "%s", val.as.str);
        val.as.str = slot->str_buf;
    }
    slot->val = val;
    return 1;
}

int jbo_script_get_global(const JboScriptVm *vm, const char *name, JboValue *out_val) {
    if (!vm || !name) return 0;
    for (size_t i = 0; i < vm->nvars; ++i) {
        if (vm->vars[i].used && !strcmp(vm->vars[i].name, name)) {
            if (out_val) *out_val = vm->vars[i].val;
            return 1;
        }
    }
    return 0;
}

static int find_func_idx(const JboScriptVm *vm, const char *name) {
    for (size_t i = 0; i < SCRIPT_MAX_FUNCS; ++i) {
        if (vm->funcs[i].used && !strcmp(vm->funcs[i].name, name))
            return (int)i;
    }
    return -1;
}

int jbo_script_has_func(const JboScriptVm *vm, const char *name) {
    if (!vm || !name) return 0;
    return find_func_idx(vm, name) >= 0;
}

size_t jbo_script_list_funcs(const JboScriptVm *vm, const char **out_names, size_t max_names) {
    if (!vm) return 0;
    size_t n = 0;
    for (size_t i = 0; i < SCRIPT_MAX_FUNCS; ++i) {
        if (vm->funcs[i].used) {
            if (out_names && n < max_names) out_names[n] = vm->funcs[i].name;
            ++n;
        }
    }
    return n;
}

int jbo_script_unload_func(JboScriptVm *vm, const char *name) {
    if (!vm || !name) return 0;
    int idx = find_func_idx(vm, name);
    if (idx < 0) return 0;
    memset(&vm->funcs[idx], 0, sizeof vm->funcs[idx]);
    if (vm->nfuncs > 0) --vm->nfuncs;
    return 1;
}

static int add_const(ScriptFunc *fn, JboValue v) {
    if (fn->nconsts >= SCRIPT_MAX_CONSTS) return -1;
    int idx = (int)fn->nconsts++;
    if (v.kind == JBO_VAL_STR && v.as.str) {
        snprintf(fn->str_pool[idx], sizeof fn->str_pool[idx], "%s", v.as.str);
        v.as.str = fn->str_pool[idx];
    }
    fn->consts[idx] = v;
    return idx;
}

static int emit_insn(ScriptFunc *fn, ScriptOp op, uint16_t a, uint16_t b) {
    if (fn->ncode >= SCRIPT_MAX_CODE) return 0;
    fn->code[fn->ncode++] = (ScriptInsn){ (unsigned char)op, a, b };
    return 1;
}

static int find_param(const ScriptFunc *fn, const char *tok) {
    for (size_t i = 0; i < fn->nargs; ++i) {
        if (!strcmp(fn->params[i], tok)) return (int)i;
    }
    return -1;
}

/* Compile a simple expression into bytecode on fn. */
static const char *compile_expr(const JboScriptVm *vm, ScriptFunc *fn, const char *src) {
    char buf[256];
    snprintf(buf, sizeof buf, "%s", src);
    trim_ws(buf);
    if (!buf[0]) return "empty expression in script function";

    /* String literal */
    size_t len = strlen(buf);
    if (len >= 2 && buf[0] == '"' && buf[len - 1] == '"') {
        buf[len - 1] = 0;
        int c = add_const(fn, jbo_val_str(buf + 1));
        if (c < 0 || !emit_insn(fn, OP_CONST, (uint16_t)c, 0)) return "bytecode overflow";
        return NULL;
    }

    /* Function call: name(arg1, arg2, ...) */
    char *lp = strchr(buf, '(');
    if (lp && buf[len - 1] == ')' && lp > buf) {
        *lp = 0;
        buf[len - 1] = 0;
        char cname[64], argstr[192];
        snprintf(cname, sizeof cname, "%s", buf);
        snprintf(argstr, sizeof argstr, "%s", lp + 1);
        trim_ws(cname);
        trim_ws(argstr);
        uint16_t nargs = 0;
        if (argstr[0]) {
            char *p = argstr;
            while (*p) {
                char *comma = strchr(p, ',');
                char one[128];
                if (comma) {
                    size_t ol = (size_t)(comma - p);
                    if (ol >= sizeof one) return "call argument too long";
                    memcpy(one, p, ol); one[ol] = 0;
                    p = comma + 1;
                } else {
                    snprintf(one, sizeof one, "%s", p);
                    p += strlen(p);
                }
                const char *err = compile_expr(vm, fn, one);
                if (err) return err;
                ++nargs;
            }
        }
        int ci = add_const(fn, jbo_val_str(cname));
        if (ci < 0 || !emit_insn(fn, OP_CALL_NAME, (uint16_t)ci, nargs))
            return "bytecode overflow";
        return NULL;
    }

    /* Binary operators */
    const char *op_str = NULL;
    ScriptOp op_code = OP_ADD;
    if ((op_str = strstr(buf, " sumji ")) != NULL || (op_str = strstr(buf, " plus ")) != NULL) {
        op_code = OP_ADD;
    } else if ((op_str = strstr(buf, " vimcu ")) != NULL || (op_str = strstr(buf, " minus ")) != NULL) {
        op_code = OP_SUB;
    } else if ((op_str = strstr(buf, " pilji ")) != NULL || (op_str = strstr(buf, " times ")) != NULL) {
        op_code = OP_MUL;
    } else if ((op_str = strstr(buf, " dilcu ")) != NULL) {
        op_code = OP_DIV;
    } else if ((op_str = strstr(buf, "==")) != NULL) {
        op_code = OP_EQ;
    } else if ((op_str = strchr(buf, '+')) != NULL) {
        op_code = OP_ADD;
    } else if ((op_str = strchr(buf, '-')) != NULL && op_str != buf) {
        op_code = OP_SUB;
    } else if ((op_str = strchr(buf, '*')) != NULL) {
        op_code = OP_MUL;
    } else if ((op_str = strchr(buf, '/')) != NULL) {
        op_code = OP_DIV;
    } else if ((op_str = strchr(buf, '<')) != NULL) {
        op_code = OP_LT;
    } else if ((op_str = strchr(buf, '>')) != NULL) {
        op_code = OP_GT;
    }

    if (op_str) {
        if (!jbo_script_has_cap(vm, JBO_CAP_ARITH))
            return "capability JBO_CAP_ARITH not enabled";
        char lhs[128], rhs[128];
        size_t ll = (size_t)(op_str - buf);
        if (ll >= sizeof lhs) return "left operand too long";
        memcpy(lhs, buf, ll); lhs[ll] = 0;
        const char *rp = op_str;
        if (*rp == '=' && rp[1] == '=') rp += 2;
        else if (*rp == '+' || *rp == '-' || *rp == '*' || *rp == '/' || *rp == '<' || *rp == '>') ++rp;
        else { while (*rp == ' ') ++rp; while (*rp && *rp != ' ') ++rp; }
        snprintf(rhs, sizeof rhs, "%s", rp);
        const char *e = compile_expr(vm, fn, lhs);
        if (e) return e;
        e = compile_expr(vm, fn, rhs);
        if (e) return e;
        if (!emit_insn(fn, op_code, 0, 0)) return "bytecode overflow";
        return NULL;
    }

    /* Local parameter? */
    int p = find_param(fn, buf);
    if (p >= 0) {
        if (!emit_insn(fn, OP_LOAD_LOCAL, (uint16_t)p, 0)) return "bytecode overflow";
        return NULL;
    }

    /* Boolean literals */
    if (!strcmp(buf, "true") || !strcmp(buf, "jetnu")) {
        int c = add_const(fn, jbo_val_bool(1));
        if (c < 0 || !emit_insn(fn, OP_CONST, (uint16_t)c, 0)) return "bytecode overflow";
        return NULL;
    }
    if (!strcmp(buf, "false") || !strcmp(buf, "jitfa")) {
        int c = add_const(fn, jbo_val_bool(0));
        if (c < 0 || !emit_insn(fn, OP_CONST, (uint16_t)c, 0)) return "bytecode overflow";
        return NULL;
    }

    /* Numeric literal */
    char *end = NULL;
    double dv = strtod(buf, &end);
    if (end && end != buf && !*end) {
        int c = add_const(fn, jbo_val_f64(dv));
        if (c < 0 || !emit_insn(fn, OP_CONST, (uint16_t)c, 0)) return "bytecode overflow";
        return NULL;
    }

    return "syntax error or undefined identifier in script function";
}

/* Compile into a temporary ScriptFunc, then atomically swap into the pool. */
const char *jbo_script_define_func(JboScriptVm *vm, const char *name,
                                   size_t nargs, const char *const *param_names,
                                   const char *body_src) {
    if (!vm || !name || !name[0] || !body_src) return "invalid function definition";
    if (!jbo_script_has_cap(vm, JBO_CAP_FUNCS)) {
        set_err(vm, "capability JBO_CAP_FUNCS not enabled");
        return vm->last_error;
    }
    if (nargs > SCRIPT_MAX_PARAMS) {
        set_err(vm, "too many parameters (max %d)", SCRIPT_MAX_PARAMS);
        return vm->last_error;
    }

    ScriptFunc *tmp = (ScriptFunc *)vm_alloc(vm, sizeof *tmp);
    if (!tmp) {
        set_err(vm, "VM memory limit exceeded compiling '%s'", name);
        return vm->last_error;
    }
    memset(tmp, 0, sizeof *tmp);
    snprintf(tmp->name, sizeof tmp->name, "%s", name);
    tmp->nargs = nargs;
    for (size_t i = 0; i < nargs; ++i) {
        snprintf(tmp->params[i], sizeof tmp->params[i], "%s", param_names[i]);
    }

    /* Support simple single-expression body or loop marker for fuel testing:
     * "loop" compiles to an unconditional self-jump to verify fuel enforcement. */
    char clean[256];
    snprintf(clean, sizeof clean, "%s", body_src);
    trim_ws(clean);
    if (!strcmp(clean, "__infinite_loop__")) {
        emit_insn(tmp, OP_JMP, 0, 0);
    } else {
        const char *err = compile_expr(vm, tmp, clean);
        if (err) {
            set_err(vm, "%s", err);
            vm_free(vm, tmp, sizeof *tmp);
            return vm->last_error;
        }
        emit_insn(tmp, OP_RET, 0, 0);
    }
    tmp->used = 1;

    /* Atomic swap into existing slot (hot-reload) or allocate new slot */
    int idx = find_func_idx(vm, name);
    if (idx < 0) {
        for (int i = 0; i < SCRIPT_MAX_FUNCS; ++i) {
            if (!vm->funcs[i].used) { idx = i; break; }
        }
        if (idx < 0) {
            set_err(vm, "VM function pool full (max %d)", SCRIPT_MAX_FUNCS);
            vm_free(vm, tmp, sizeof *tmp);
            return vm->last_error;
        }
        ++vm->nfuncs;
    }
    vm->funcs[idx] = *tmp;
    vm_free(vm, tmp, sizeof *tmp);
    vm->last_error[0] = 0;
    return NULL;
}

static const char *exec_func(JboScriptVm *vm, const ScriptFunc *fn,
                             size_t nargs, const JboValue *args,
                             JboValue *out_val) {
    if (vm->call_depth >= vm->limits.max_call_depth) {
        set_err(vm, "call stack depth limit exceeded (%u)", vm->limits.max_call_depth);
        return vm->last_error;
    }
    if (nargs != fn->nargs) {
        set_err(vm, "arity mismatch calling '%s': expected %zu, got %zu", fn->name, fn->nargs, nargs);
        return vm->last_error;
    }

    JboValue locals[SCRIPT_MAX_PARAMS];
    JboValue stack[SCRIPT_MAX_STACK];
    size_t sp = 0;
    size_t pc = 0;
    for (size_t i = 0; i < nargs; ++i) locals[i] = args[i];

    ++vm->call_depth;
    while (pc < fn->ncode) {
        if (vm->fuel_left == 0) {
            --vm->call_depth;
            set_err(vm, "instruction fuel budget exhausted");
            return vm->last_error;
        }
        --vm->fuel_left;
        ScriptInsn ins = fn->code[pc++];
        switch (ins.op) {
        case OP_CONST:
            if (sp >= SCRIPT_MAX_STACK) { --vm->call_depth; set_err(vm, "VM operand stack overflow"); return vm->last_error; }
            stack[sp++] = fn->consts[ins.a];
            break;
        case OP_LOAD_LOCAL:
            if (sp >= SCRIPT_MAX_STACK) { --vm->call_depth; set_err(vm, "VM operand stack overflow"); return vm->last_error; }
            stack[sp++] = locals[ins.a];
            break;
        case OP_STORE_LOCAL:
            if (sp == 0) { --vm->call_depth; set_err(vm, "VM stack underflow"); return vm->last_error; }
            locals[ins.a] = stack[--sp];
            break;
        case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:
        case OP_EQ:  case OP_LT:  case OP_GT: {
            if (sp < 2) { --vm->call_depth; set_err(vm, "VM stack underflow"); return vm->last_error; }
            double b = jbo_val_to_double(stack[--sp]);
            double a = jbo_val_to_double(stack[--sp]);
            JboValue r = jbo_val_void();
            switch (ins.op) {
            case OP_ADD: r = jbo_val_f64(a + b); break;
            case OP_SUB: r = jbo_val_f64(a - b); break;
            case OP_MUL: r = jbo_val_f64(a * b); break;
            case OP_DIV:
                if (b == 0.0) { --vm->call_depth; set_err(vm, "division by zero in script VM"); return vm->last_error; }
                r = jbo_val_f64(a / b);
                break;
            case OP_EQ:  r = jbo_val_bool(a == b); break;
            case OP_LT:  r = jbo_val_bool(a < b); break;
            case OP_GT:  r = jbo_val_bool(a > b); break;
            default: break;
            }
            stack[sp++] = r;
            break;
        }
        case OP_JMP:
            pc = ins.a;
            break;
        case OP_JMP_IF_ZERO:
            if (sp == 0) { --vm->call_depth; set_err(vm, "VM stack underflow"); return vm->last_error; }
            if (!jbo_val_is_truthy(stack[--sp])) pc = ins.a;
            break;
        case OP_CALL_NAME: {
            const char *cname = fn->consts[ins.a].as.str;
            if (sp < ins.b) { --vm->call_depth; set_err(vm, "VM stack underflow on call"); return vm->last_error; }
            JboValue cargs[SCRIPT_MAX_PARAMS];
            size_t cn = ins.b;
            if (cn > SCRIPT_MAX_PARAMS) { --vm->call_depth; set_err(vm, "too many call args"); return vm->last_error; }
            for (size_t i = cn; i > 0; --i) cargs[i - 1] = stack[--sp];
            JboValue cr = jbo_val_void();
            int fidx = find_func_idx(vm, cname);
            if (fidx >= 0) {
                const char *err = exec_func(vm, &vm->funcs[fidx], cn, cargs, &cr);
                if (err) { --vm->call_depth; return err; }
            } else {
                /* Try host binding (requires JBO_CAP_FFI) */
                if (!jbo_script_has_cap(vm, JBO_CAP_FFI)) {
                    --vm->call_depth;
                    set_err(vm, "capability JBO_CAP_FFI not enabled calling '%s'", cname);
                    return vm->last_error;
                }
                int found = 0;
                for (size_t i = 0; i < vm->nhosts; ++i) {
                    if (vm->hosts[i].used && !strcmp(vm->hosts[i].name, cname)) {
                        cr = vm->hosts[i].fn(cn, cargs, vm->hosts[i].ctx);
                        found = 1;
                        break;
                    }
                }
                if (!found) {
                    --vm->call_depth;
                    set_err(vm, "undefined function '%s'", cname);
                    return vm->last_error;
                }
            }
            stack[sp++] = cr;
            break;
        }
        case OP_RET:
            --vm->call_depth;
            if (out_val) *out_val = sp ? stack[--sp] : jbo_val_void();
            return NULL;
        default:
            --vm->call_depth;
            set_err(vm, "invalid bytecode opcode %u", (unsigned)ins.op);
            return vm->last_error;
        }
    }
    --vm->call_depth;
    if (out_val) *out_val = sp ? stack[--sp] : jbo_val_void();
    return NULL;
}

const char *jbo_script_call(JboScriptVm *vm, const char *name,
                            size_t nargs, const JboValue *args,
                            JboValue *out_val) {
    if (!vm || !name) return "invalid script call";
    vm->fuel_left = vm->limits.max_fuel;
    int fidx = find_func_idx(vm, name);
    if (fidx >= 0) {
        if (!jbo_script_has_cap(vm, JBO_CAP_EXEC)) {
            set_err(vm, "capability JBO_CAP_EXEC not enabled");
            return vm->last_error;
        }
        return exec_func(vm, &vm->funcs[fidx], nargs, args, out_val);
    }
    if (!jbo_script_has_cap(vm, JBO_CAP_FFI)) {
        set_err(vm, "capability JBO_CAP_FFI not enabled");
        return vm->last_error;
    }
    for (size_t i = 0; i < vm->nhosts; ++i) {
        if (vm->hosts[i].used && !strcmp(vm->hosts[i].name, name)) {
            JboValue r = vm->hosts[i].fn(nargs, args, vm->hosts[i].ctx);
            if (out_val) *out_val = r;
            return NULL;
        }
    }
    set_err(vm, "undefined function '%s'", name);
    return vm->last_error;
}

const char *jbo_script_eval(JboScriptVm *vm, const char *src, JboValue *out_val) {
    if (!vm || !src) return "invalid VM or source";
    if (!jbo_script_has_cap(vm, JBO_CAP_EXEC)) {
        set_err(vm, "capability JBO_CAP_EXEC not enabled");
        return vm->last_error;
    }
    char buf[256];
    snprintf(buf, sizeof buf, "%s", src);
    trim_ws(buf);
    if (!buf[0]) { set_err(vm, "empty expression"); return vm->last_error; }
    size_t len = strlen(buf);
    if (buf[len - 1] == '.') { buf[len - 1] = 0; trim_ws(buf); }

    /* Assignment: name = expr */
    char *eq = strchr(buf, '=');
    if (eq && eq != buf && eq[1] != '=' && eq[-1] != '!' && eq[-1] != '<' && eq[-1] != '>') {
        *eq = 0;
        char lhs[64], rhs[192];
        snprintf(lhs, sizeof lhs, "%s", buf);
        snprintf(rhs, sizeof rhs, "%s", eq + 1);
        trim_ws(lhs);
        trim_ws(rhs);
        JboValue rv = jbo_val_void();
        const char *err = jbo_script_eval(vm, rhs, &rv);
        if (err) return err;
        if (!jbo_script_set_global(vm, lhs, rv)) return vm->last_error;
        if (out_val) *out_val = rv;
        return NULL;
    }

    /* Compile as anonymous expression into temp ScriptFunc & execute */
    ScriptFunc tmp;
    memset(&tmp, 0, sizeof tmp);
    snprintf(tmp.name, sizeof tmp.name, "<eval>");
    tmp.used = 1;

    /* Substitute simple global references if exact match */
    JboValue gv;
    if (jbo_script_get_global(vm, buf, &gv)) {
        if (out_val) *out_val = gv;
        return NULL;
    }

    /* Expand single leading global on binary expression if present */
    char expanded[256];
    snprintf(expanded, sizeof expanded, "%s", buf);
    for (size_t i = 0; i < vm->nvars; ++i) {
        if (!vm->vars[i].used) continue;
        size_t nl = strlen(vm->vars[i].name);
        if (!strncmp(expanded, vm->vars[i].name, nl) && isspace((unsigned char)expanded[nl])) {
            char num[64];
            snprintf(num, sizeof num, "%.15g", jbo_val_to_double(vm->vars[i].val));
            char next[256];
            snprintf(next, sizeof next, "%s%s", num, expanded + nl);
            snprintf(expanded, sizeof expanded, "%s", next);
            break;
        }
    }

    const char *err = compile_expr(vm, &tmp, expanded);
    if (err) { set_err(vm, "%s", err); return vm->last_error; }
    emit_insn(&tmp, OP_RET, 0, 0);
    vm->fuel_left = vm->limits.max_fuel;
    return exec_func(vm, &tmp, 0, NULL, out_val);
}

const char *jbo_script_eval_isolated(JboScriptVm *vm, const char *src,
                                     JboValue *out_val, int *out_used_fork) {
    if (out_used_fork) *out_used_fork = 0;
#if defined(JBO_SCRIPT_HAS_FORK)
    int fds[2];
    if (pipe(fds) != 0) return jbo_script_eval(vm, src, out_val);
    pid_t pid = fork();
    if (pid < 0) { close(fds[0]); close(fds[1]); return jbo_script_eval(vm, src, out_val); }
    if (pid == 0) {
        close(fds[0]);
        JboValue res = jbo_val_void();
        const char *err = jbo_script_eval(vm, src, &res);
        struct { int ok; double num; char msg[128]; } pkt;
        memset(&pkt, 0, sizeof pkt);
        pkt.ok = (err == NULL);
        pkt.num = jbo_val_to_double(res);
        if (err) snprintf(pkt.msg, sizeof pkt.msg, "%s", err);
        ssize_t wr = write(fds[1], &pkt, sizeof pkt);
        (void)wr;
        close(fds[1]);
        _exit(err ? 1 : 0);
    }
    close(fds[1]);
    struct { int ok; double num; char msg[128]; } pkt;
    memset(&pkt, 0, sizeof pkt);
    ssize_t n = read(fds[0], &pkt, sizeof pkt);
    close(fds[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    if (out_used_fork) *out_used_fork = 1;
    if (n != (ssize_t)sizeof pkt) {
        set_err(vm, "isolated child terminated abnormally");
        return vm->last_error;
    }
    if (!pkt.ok) {
        set_err(vm, "%s", pkt.msg);
        return vm->last_error;
    }
    if (out_val) *out_val = jbo_val_f64(pkt.num);
    return NULL;
#else
    return jbo_script_eval(vm, src, out_val);
#endif
}
