#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "interp.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__) && !defined(JBOCC_MCU)
#define JBO_INTERP_HAS_FORK 1
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

enum {
    MAX_INTERP_VARS = 64,
    MAX_INTERP_HOSTS = 32
};

typedef struct {
    char name[64];
    double value;
    int used;
} InterpVar;

typedef struct {
    char name[64];
    JboInterpHostFn fn;
    void *ctx;
    int used;
} InterpHostFn;

struct JboInterp {
    uint32_t caps;
    InterpVar vars[MAX_INTERP_VARS];
    size_t nvars;
    InterpHostFn hosts[MAX_INTERP_HOSTS];
    size_t nhosts;
    double last_result;
    char last_error[128];
};

/* Transitive capability dependency resolution (RFC-010 §2). */
uint32_t jbo_interp_resolve_caps(uint32_t req) {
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

const char *jbo_interp_isolation_mode(void) {
#if defined(JBO_INTERP_HAS_FORK)
    return "os-process (fork)";
#elif defined(__EMSCRIPTEN__)
    return "web-worker (browser fallback)";
#elif defined(JBOCC_MCU)
    return "vm-context (bare-metal fallback)";
#else
    return "vm-context (in-process fallback)";
#endif
}

JboInterp *jbo_interp_create(uint32_t requested_caps) {
    JboInterp *vm = calloc(1, sizeof *vm);
    if (!vm) return NULL;
    vm->caps = jbo_interp_resolve_caps(requested_caps);
    return vm;
}

int jbo_interp_has_cap(const JboInterp *vm, uint32_t cap) {
    return vm && (vm->caps & cap) == cap;
}

int jbo_interp_register_host(JboInterp *vm, const char *name, JboInterpHostFn fn, void *ctx) {
    if (!vm || !name || !fn) return 0;
    if (!jbo_interp_has_cap(vm, JBO_CAP_FFI)) {
        snprintf(vm->last_error, sizeof vm->last_error, "capability JBO_CAP_FFI not enabled");
        return 0;
    }
    for (size_t i = 0; i < vm->nhosts; ++i) {
        if (vm->hosts[i].used && !strcmp(vm->hosts[i].name, name)) {
            vm->hosts[i].fn = fn;
            vm->hosts[i].ctx = ctx;
            return 1;
        }
    }
    if (vm->nhosts >= MAX_INTERP_HOSTS) return 0;
    InterpHostFn *h = &vm->hosts[vm->nhosts++];
    snprintf(h->name, sizeof h->name, "%s", name);
    h->fn = fn;
    h->ctx = ctx;
    h->used = 1;
    return 1;
}

static InterpVar *find_var(JboInterp *vm, const char *name) {
    for (size_t i = 0; i < vm->nvars; ++i)
        if (vm->vars[i].used && !strcmp(vm->vars[i].name, name)) return &vm->vars[i];
    return NULL;
}

static void trim(char *s) {
    size_t len = strlen(s);
    while (len && isspace((unsigned char)s[len - 1])) s[--len] = 0;
    char *p = s;
    while (isspace((unsigned char)*p)) ++p;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

static double eval_atom(JboInterp *vm, const char *tok, int *ok) {
    char buf[128];
    snprintf(buf, sizeof buf, "%s", tok);
    trim(buf);
    if (!buf[0]) { *ok = 0; return 0; }
    char *end = NULL;
    double v = strtod(buf, &end);
    if (end && end != buf && !*end) { *ok = 1; return v; }
    InterpVar *var = find_var(vm, buf);
    if (var) { *ok = 1; return var->value; }
    *ok = 0;
    return 0;
}

const char *jbo_interp_eval(JboInterp *vm, const char *src, double *out_val) {
    if (!vm || !src) return "invalid interpreter state or source";
    if (!jbo_interp_has_cap(vm, JBO_CAP_EXEC))
        return "capability JBO_CAP_EXEC not enabled";
    char buf[256];
    snprintf(buf, sizeof buf, "%s", src);
    trim(buf);
    if (!buf[0]) return "empty expression";
    size_t len = strlen(buf);
    if (buf[len - 1] == '.') { buf[len - 1] = 0; trim(buf); }

    /* Assignment: <name> = <expr> */
    char *eq = strchr(buf, '=');
    if (eq && eq != buf && eq[1] != '=') {
        *eq = 0;
        char lhs[64], rhs[192];
        snprintf(lhs, sizeof lhs, "%s", buf);
        snprintf(rhs, sizeof rhs, "%s", eq + 1);
        trim(lhs);
        trim(rhs);
        double rv = 0;
        const char *err = jbo_interp_eval(vm, rhs, &rv);
        if (err) return err;
        InterpVar *v = find_var(vm, lhs);
        if (!v) {
            if (vm->nvars >= MAX_INTERP_VARS) return "interpreter variable table full";
            v = &vm->vars[vm->nvars++];
            snprintf(v->name, sizeof v->name, "%s", lhs);
            v->used = 1;
        }
        v->value = rv;
        vm->last_result = rv;
        if (out_val) *out_val = rv;
        return NULL;
    }

    /* Binary arithmetic (requires JBO_CAP_ARITH) */
    const char *op = NULL;
    char op_ch = 0;
    if ((op = strstr(buf, " sumji ")) != NULL) op_ch = '+';
    else if ((op = strstr(buf, " plus ")) != NULL) op_ch = '+';
    else if ((op = strstr(buf, " pilji ")) != NULL) op_ch = '*';
    else if ((op = strstr(buf, " times ")) != NULL) op_ch = '*';
    else if ((op = strstr(buf, "+")) != NULL) op_ch = '+';
    else if ((op = strstr(buf, "*")) != NULL) op_ch = '*';

    if (op) {
        if (!jbo_interp_has_cap(vm, JBO_CAP_ARITH))
            return "capability JBO_CAP_ARITH not enabled";
        char left[128], right[128];
        size_t ll = (size_t)(op - buf);
        if (ll >= sizeof left) return "left operand too long";
        memcpy(left, buf, ll); left[ll] = 0;
        const char *rp = op;
        if (*rp == '+' || *rp == '*') ++rp;
        else { while (*rp == ' ') ++rp; while (*rp && *rp != ' ') ++rp; }
        snprintf(right, sizeof right, "%s", rp);
        int ok1 = 0, ok2 = 0;
        double a = eval_atom(vm, left, &ok1);
        double b = eval_atom(vm, right, &ok2);
        if (!ok1 || !ok2) return "undefined variable or invalid operand";
        double r = (op_ch == '+') ? (a + b) : (a * b);
        vm->last_result = r;
        if (out_val) *out_val = r;
        return NULL;
    }

    int ok = 0;
    double v = eval_atom(vm, buf, &ok);
    if (!ok) return "undefined variable or unsupported expression";
    vm->last_result = v;
    if (out_val) *out_val = v;
    return NULL;
}

/* On POSIX, executes eval inside an isolated fork() child process. */
const char *jbo_interp_eval_isolated(JboInterp *vm, const char *src, double *out_val, int *out_used_fork) {
    if (out_used_fork) *out_used_fork = 0;
#if defined(JBO_INTERP_HAS_FORK)
    int fds[2];
    if (pipe(fds) != 0) return jbo_interp_eval(vm, src, out_val);
    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]); close(fds[1]);
        return jbo_interp_eval(vm, src, out_val);
    }
    if (pid == 0) {
        close(fds[0]);
        double res = 0;
        const char *err = jbo_interp_eval(vm, src, &res);
        struct { int ok; double val; char msg[128]; } pkt;
        memset(&pkt, 0, sizeof pkt);
        pkt.ok = (err == NULL);
        pkt.val = res;
        if (err) snprintf(pkt.msg, sizeof pkt.msg, "%s", err);
        ssize_t wr = write(fds[1], &pkt, sizeof pkt);
        (void)wr;
        close(fds[1]);
        _exit(err ? 1 : 0);
    }
    close(fds[1]);
    struct { int ok; double val; char msg[128]; } pkt;
    memset(&pkt, 0, sizeof pkt);
    ssize_t n = read(fds[0], &pkt, sizeof pkt);
    close(fds[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    if (out_used_fork) *out_used_fork = 1;
    if (n != (ssize_t)sizeof pkt) return "isolated child terminated abnormally";
    if (!pkt.ok) {
        snprintf(vm->last_error, sizeof vm->last_error, "%s", pkt.msg);
        return vm->last_error;
    }
    if (out_val) *out_val = pkt.val;
    return NULL;
#else
    return jbo_interp_eval(vm, src, out_val);
#endif
}

const char *jbo_interp_call(JboInterp *vm, const char *name, double arg, double *out_val) {
    if (!vm || !name) return "invalid call";
    if (!jbo_interp_has_cap(vm, JBO_CAP_FFI))
        return "capability JBO_CAP_FFI not enabled";
    for (size_t i = 0; i < vm->nhosts; ++i) {
        if (vm->hosts[i].used && !strcmp(vm->hosts[i].name, name)) {
            double r = vm->hosts[i].fn(arg, vm->hosts[i].ctx);
            if (out_val) *out_val = r;
            return NULL;
        }
    }
    return "unregistered host function";
}

/* Reset clears interpreted state while preserving registered host interfaces. */
void jbo_interp_reset(JboInterp *vm) {
    if (!vm) return;
    memset(vm->vars, 0, sizeof vm->vars);
    vm->nvars = 0;
    vm->last_result = 0;
    vm->last_error[0] = 0;
}

void jbo_interp_destroy(JboInterp *vm) {
    free(vm);
}
