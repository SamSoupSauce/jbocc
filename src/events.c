#include "events.h"
#include "compiler.h"
#include "mempool.h"
#include "struct.h"
#include "types.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_EVENTS = 64,
    MAX_EVENT_ARGS = 16,
    MAX_HANDLERS = 128,
    MAX_HANDLER_LINES = 512,
    MAX_EMIT_DEPTH = 16,
#ifdef JBOCC_MCU
    MAX_EVENT_QUEUE = 16
#else
    MAX_EVENT_QUEUE = 64
#endif
};

typedef struct {
    char name[64];
    int kind; /* TypeKind */
} EventParam;

typedef struct {
    char name[128];
    EventParam params[MAX_EVENT_ARGS];
    size_t nparams;
} EventDef;

typedef struct {
    int event_id;
    int active;
    size_t scope_level;
    char param_names[MAX_EVENT_ARGS][64];
    size_t nparams;
    size_t first_line;
    size_t nlines;
} EventHandler;

typedef struct {
    int event_id;
    double vals[MAX_EVENT_ARGS];
    int is_bool[MAX_EVENT_ARGS];
    MemEntry *refs[MAX_EVENT_ARGS];
    size_t nargs;
} QueuedEvent;

static EventDef ev_defs[MAX_EVENTS];
static size_t nev_defs;

static EventHandler handlers[MAX_HANDLERS];
static size_t nhandlers;

static char handler_lines[MAX_HANDLER_LINES][1025];
static size_t nhandler_lines;

static EventHandler *pending_handler;

static QueuedEvent queue[MAX_EVENT_QUEUE];
static size_t q_head, q_count;

static size_t emit_depth;

void event_reset(void) {
    while (q_count > 0) {
        QueuedEvent *qe = &queue[q_head];
        for (size_t i = 0; i < qe->nargs; ++i) {
            if (qe->refs[i]) {
                jbo_release(qe->refs[i]);
                qe->refs[i] = NULL;
            }
        }
        q_head = (q_head + 1) % MAX_EVENT_QUEUE;
        --q_count;
    }
    nev_defs = 0;
    nhandlers = 0;
    nhandler_lines = 0;
    pending_handler = NULL;
    q_head = 0;
    q_count = 0;
    emit_depth = 0;
}

int in_event_handler(void) { return pending_handler != NULL; }

static void trim_ws(char *s) {
    size_t len = strlen(s);
    while (len && isspace((unsigned char)s[len - 1])) s[--len] = 0;
    char *p = s;
    while (isspace((unsigned char)*p)) ++p;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

static int parse_dotted_name(const char **pp, char *out, size_t cap) {
    const char *s = *pp;
    while (isspace((unsigned char)*s)) ++s;
    if (*s != '.') return 0;
    size_t used = 0;
    for (;;) {
        if (*s != '.' || (!isalpha((unsigned char)s[1]) && s[1] != '_')) return 0;
        const char *seg = s++;
        while (isalnum((unsigned char)*s) || *s == '_') ++s;
        size_t n = (size_t)(s - seg);
        if (used + n + 1 >= cap) return 0;
        memcpy(out + used, seg, n);
        used += n;
        const char *sp = s;
        while (isspace((unsigned char)*sp)) ++sp;
        if (*sp == '.' && (isalpha((unsigned char)sp[1]) || sp[1] == '_')) {
            if (used + 2 >= cap) return 0;
            out[used++] = ' ';
            s = sp;
            continue;
        }
        break;
    }
    out[used] = 0;
    *pp = s;
    return used > 0;
}

static int find_event(const char *name) {
    for (size_t i = 0; i < nev_defs; ++i)
        if (!strcmp(ev_defs[i].name, name)) return (int)i;
    return -1;
}

static int match_kw(const char **pp, const char *kw) {
    const char *s = *pp;
    while (isspace((unsigned char)*s)) ++s;
    size_t kl = strlen(kw);
    if (!strncmp(s, kw, kl) && (!s[kl] || isspace((unsigned char)s[kl]) || s[kl] == ',')) {
        *pp = s + kl;
        return 1;
    }
    return 0;
}

static int skip_sep(const char **pp) {
    const char *s = *pp;
    while (isspace((unsigned char)*s)) ++s;
    if (*s == ',') { *pp = s + 1; return 1; }
    if (match_kw(&s, "je") || match_kw(&s, "e")) { *pp = s; return 1; }
    return 0;
}

static int emit_print_line(const char *text) {
    if (!reserve_instruction()) return 0;
    snprintf(messages[count], sizeof messages[0], "%s", text);
    code[count++] = (Instruction){PRINT, 0, 0, 0};
    return 1;
}

static void format_val(double num, int kind, int is_bool, char *out, size_t cap) {
    if (kind == TY_BOOL || is_bool) {
        snprintf(out, cap, "%s", (is_bool ? num > 0 : num > 0) ? "true" : "false");
    } else if (trunc(num) == num && fabs(num) <= 9007199254740991.0) {
        snprintf(out, cap, "%.0f", num == 0 ? 0 : num);
    } else {
        snprintf(out, cap, "%.15g", num);
    }
}

static int param_key_match(const char *param, const char *word, size_t wlen) {
    if (strlen(param) == wlen && !memcmp(param, word, wlen)) return 1;
    return 0;
}

static void substitute_params(const EventHandler *h, const EventDef *ev,
                              const double *vals, const int *is_bool,
                              const char *src, char *dst, size_t cap) {
    size_t used = 0;
    int in_str = 0;
    for (size_t i = 0; src[i] && used + 1 < cap; ) {
        if (in_str) {
            dst[used++] = src[i];
            if (src[i] == '"') in_str = 0;
            ++i;
            continue;
        }
        if (src[i] == '"') {
            in_str = 1;
            dst[used++] = src[i++];
            continue;
        }
        if (src[i] == '.' && (isalpha((unsigned char)src[i + 1]) || src[i + 1] == '_')) {
            char tok[128];
            const char *p = src + i;
            if (parse_dotted_name(&p, tok, sizeof tok)) {
                int matched = -1;
                for (size_t k = 0; k < h->nparams; ++k) {
                    if (param_key_match(h->param_names[k], tok, strlen(tok))) {
                        matched = (int)k;
                        break;
                    }
                }
                if (matched >= 0) {
                    char vbuf[64];
                    format_val(vals[matched], ev->params[matched].kind, is_bool[matched], vbuf, sizeof vbuf);
                    size_t vl = strlen(vbuf);
                    if (used + vl < cap) {
                        memcpy(dst + used, vbuf, vl);
                        used += vl;
                    }
                    i = (size_t)(p - src);
                    continue;
                }
            }
        }
        dst[used++] = src[i++];
    }
    dst[used] = 0;
}

static const char *dispatch_sync(int ev_id, const double *vals, const int *is_bool, size_t depth) {
    if (emit_depth >= MAX_EMIT_DEPTH)
        return "nested emit depth exceeds 16";
    /* Snapshot matching active handlers at dispatch start. */
    int snap[MAX_HANDLERS];
    size_t nsnap = 0;
    for (size_t i = 0; i < nhandlers; ++i) {
        if (handlers[i].active && handlers[i].event_id == ev_id)
            snap[nsnap++] = (int)i;
    }
    const EventDef *ev = &ev_defs[ev_id];
    ++emit_depth;
    for (size_t s = 0; s < nsnap; ++s) {
        const EventHandler *h = &handlers[snap[s]];
        if (!h->active) continue; /* invalidated during dispatch */
        for (size_t li = 0; li < h->nlines; ++li) {
            const char *raw = handler_lines[h->first_line + li];
            char line[1025];
            substitute_params(h, ev, vals, is_bool, raw, line, sizeof line);
            trim_ws(line);
            if (!line[0]) continue;
            if (!strncmp(line, "cusku", 5) && isspace((unsigned char)line[5])) {
                const char *q = line + 5;
                while (isspace((unsigned char)*q)) ++q;
                size_t ql = strlen(q);
                if (ql >= 2 && q[0] == '"' && q[ql - 1] == '"') {
                    if (memchr(q + 1, '"', ql - 2)) { --emit_depth; return "quotation marks cannot be escaped inside strings"; }
                    char sbuf[128];
                    size_t sl = ql - 2 < sizeof sbuf - 1 ? ql - 2 : sizeof sbuf - 1;
                    memcpy(sbuf, q + 1, sl); sbuf[sl] = 0;
                    if (!emit_print_line(sbuf)) { --emit_depth; return "instruction storage exhausted"; }
                } else {
                    double pv = 0; int pb = 0;
                    const char *err = eval_expr(q, depth, &pv, &pb);
                    if (err) { --emit_depth; return err; }
                    char vbuf[64];
                    format_val(pv, pb ? TY_BOOL : TY_F64, pb, vbuf, sizeof vbuf);
                    if (!emit_print_line(vbuf)) { --emit_depth; return "instruction storage exhausted"; }
                }
            } else if (!strncmp(line, "mrilu", 5) && isspace((unsigned char)line[5])) {
                const char *err = event_stmt(line, depth);
                if (err) { --emit_depth; return err; }
            } else {
                const char *err = compile_math(line, depth);
                if (err) { --emit_depth; return err; }
            }
        }
    }
    --emit_depth;
    return NULL;
}

const char *event_drain(size_t depth) {
    while (q_count > 0) {
        QueuedEvent qe = queue[q_head];
        q_head = (q_head + 1) % MAX_EVENT_QUEUE;
        --q_count;
        const char *err = dispatch_sync(qe.event_id, qe.vals, qe.is_bool, depth);
        for (size_t i = 0; i < qe.nargs; ++i) {
            if (qe.refs[i]) jbo_release(qe.refs[i]);
        }
        if (err) return err;
    }
    return NULL;
}

void event_scope_leave(size_t level) {
    for (size_t i = 0; i < nhandlers; ++i) {
        if (handlers[i].active && handlers[i].scope_level >= level)
            handlers[i].active = 0;
    }
}

int event_is_stmt(const char *line) {
    if (pending_handler) return 1;
    if (!strcmp(line, "fanmo ca")) return 1;
    if (!strncmp(line, "fasnu", 5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line, "ca", 2) && isspace((unsigned char)line[2])) return 1;
    if (!strncmp(line, "mrilu", 5) && isspace((unsigned char)line[5])) return 1;
    return 0;
}

const char *event_stmt(const char *line, size_t depth) {
    if (!strcmp(line, "fanmo ca")) {
        if (!pending_handler) return "unmatched fanmo ca / end when";
        pending_handler->active = 1;
        pending_handler = NULL;
        return NULL;
    }
    if (pending_handler) {
        if (nhandler_lines >= MAX_HANDLER_LINES) return "too many event handler lines";
        snprintf(handler_lines[nhandler_lines++], sizeof handler_lines[0], "%s", line);
        pending_handler->nlines++;
        return NULL;
    }

    /* Event declaration: fasnu .name [sepi .p du <type> (je|e|, .p du <type>)*] */
    if (!strncmp(line, "fasnu", 5) && isspace((unsigned char)line[5])) {
        if (nev_defs >= MAX_EVENTS) return "too many event declarations";
        const char *p = line + 5;
        char ename[128];
        if (!parse_dotted_name(&p, ename, sizeof ename))
            return "expected dotted event name after fasnu/event";
        if (find_event(ename) >= 0) return "event already declared";
        EventDef *ev = &ev_defs[nev_defs];
        memset(ev, 0, sizeof *ev);
        strcpy(ev->name, ename);
        if (match_kw(&p, "sepi")) {
            while (isspace((unsigned char)*p)) ++p;
            if (*p) {
                for (;;) {
                    if (ev->nparams >= MAX_EVENT_ARGS) return "too many event parameters";
                    char pname[64];
                    if (!parse_dotted_name(&p, pname, sizeof pname))
                        return "expected dotted parameter name in event declaration";
                    if (!match_kw(&p, "du"))
                        return "expected 'du'/'is' before event parameter type";
                    while (isspace((unsigned char)*p)) ++p;
                    const char *te = p;
                    while (*te && (isalnum((unsigned char)*te) || *te == '_' || *te == '.')) ++te;
                    size_t tl = (size_t)(te - p);
                    char tbuf[64];
                    if (!tl || tl >= sizeof tbuf) return "invalid event parameter type";
                    memcpy(tbuf, p, tl); tbuf[tl] = 0;
                    int kind = -1;
                    if (tbuf[0] == '.') {
                        int sdef = struct_find_def_by_raw(tbuf);
                        if (sdef < 0) return "undefined struct type in event parameter";
                        kind = TY_STRUCT_BASE + sdef;
                    } else {
                        kind = type_parse(tbuf);
                        if (kind < 0 || kind == TY_VOID) return "invalid event parameter type";
                    }
                    strcpy(ev->params[ev->nparams].name, pname);
                    ev->params[ev->nparams].kind = kind;
                    ev->nparams++;
                    p = te;
                    if (!skip_sep(&p)) break;
                }
            }
        }
        while (isspace((unsigned char)*p)) ++p;
        if (*p) return "unexpected trailing text in event declaration";
        ++nev_defs;
        return NULL;
    }

    /* Handler registration: ca .name [cpacu .p1 (je|e|, .p2)*] gasnu */
    if (!strncmp(line, "ca", 2) && isspace((unsigned char)line[2])) {
        if (nhandlers >= MAX_HANDLERS) return "too many event handlers";
        const char *p = line + 2;
        char ename[128];
        if (!parse_dotted_name(&p, ename, sizeof ename))
            return "expected dotted event name after ca/when";
        int eid = find_event(ename);
        if (eid < 0) return "undefined event in ca/when handler";
        EventHandler *h = &handlers[nhandlers];
        memset(h, 0, sizeof *h);
        h->event_id = eid;
        h->active = 0;
        h->scope_level = depth;
        h->first_line = nhandler_lines;
        h->nlines = 0;
        if (match_kw(&p, "cpacu")) {
            while (isspace((unsigned char)*p)) ++p;
            if (*p && strncmp(p, "gasnu", 5) != 0) {
                for (;;) {
                    if (h->nparams >= MAX_EVENT_ARGS) return "too many handler parameters";
                    if (!parse_dotted_name(&p, h->param_names[h->nparams], sizeof h->param_names[0]))
                        return "expected dotted parameter name after cpacu/receives";
                    h->nparams++;
                    if (!skip_sep(&p)) break;
                }
            }
        }
        if (h->nparams != ev_defs[eid].nparams)
            return "event handler parameter count does not match event declaration";
        if (!match_kw(&p, "gasnu"))
            return "expected 'gasnu'/'does' to begin event handler body";
        ++nhandlers;
        pending_handler = h;
        return NULL;
    }

    /* Emit: mrilu .name [be <v1> (je|e|, <v2>)*] [denpa] */
    if (!strncmp(line, "mrilu", 5) && isspace((unsigned char)line[5])) {
        const char *p = line + 5;
        char ename[128];
        if (!parse_dotted_name(&p, ename, sizeof ename))
            return "expected dotted event name after mrilu/emit";
        if (!strcmp(ename, ".drain")) return event_drain(depth);
        int eid = find_event(ename);
        if (eid < 0) return "undefined event in mrilu/emit";
        const EventDef *ev = &ev_defs[eid];

        int deferred = 0;
        size_t plen = strlen(p);
        char arg_buf[1025];
        snprintf(arg_buf, sizeof arg_buf, "%s", p);
        trim_ws(arg_buf);
        plen = strlen(arg_buf);
        if (plen >= 5 && !strcmp(arg_buf + plen - 5, "denpa") &&
            (plen == 5 || isspace((unsigned char)arg_buf[plen - 6]))) {
            deferred = 1;
            arg_buf[plen - 5] = 0;
            trim_ws(arg_buf);
        }

        const char *ap = arg_buf;
        double vals[MAX_EVENT_ARGS];
        int is_bool[MAX_EVENT_ARGS];
        size_t nargs = 0;
        if (match_kw(&ap, "be")) {
            trim_ws((char *)ap);
            while (*ap) {
                if (nargs >= MAX_EVENT_ARGS) return "too many emit arguments";
                /* Split on top-level ',', ' je ', or ' e ' */
                const char *start = ap;
                const char *end = ap;
                int pdepth = 0;
                int in_str = 0;
                while (*end) {
                    if (in_str) { if (*end == '"') in_str = 0; ++end; continue; }
                    if (*end == '"') { in_str = 1; ++end; continue; }
                    if (*end == '(') { ++pdepth; ++end; continue; }
                    if (*end == ')' && pdepth > 0) { --pdepth; ++end; continue; }
                    if (pdepth == 0) {
                        if (*end == ',') break;
                        if (!strncmp(end, " je ", 4)) break;
                        if (!strncmp(end, " e ", 3)) break;
                    }
                    ++end;
                }
                char one[256];
                size_t ol = (size_t)(end - start);
                if (ol >= sizeof one) return "emit argument too long";
                memcpy(one, start, ol); one[ol] = 0;
                trim_ws(one);
                double raw_v = 0;
                int raw_b = 0;
                const char *err = eval_expr(one, depth, &raw_v, &raw_b);
                if (err) return err;
                if (nargs >= ev->nparams) return "too many arguments in mrilu/emit";
                if (ev->params[nargs].kind < TY_STRUCT_BASE) {
                    double cast = 0;
                    err = type_check_and_cast(ev->params[nargs].kind, raw_v, raw_b, &cast);
                    if (err) return err;
                    vals[nargs] = cast;
                    is_bool[nargs] = (ev->params[nargs].kind == TY_BOOL);
                } else {
                    vals[nargs] = raw_v;
                    is_bool[nargs] = raw_b;
                }
                ++nargs;
                if (*end == ',') ap = end + 1;
                else if (!strncmp(end, " je ", 4)) ap = end + 4;
                else if (!strncmp(end, " e ", 3)) ap = end + 3;
                else ap = end;
                while (isspace((unsigned char)*ap)) ++ap;
            }
        }
        if (nargs != ev->nparams)
            return "emit argument count does not match event declaration";

        if (deferred) {
            if (q_count >= MAX_EVENT_QUEUE)
                return "deferred event queue overflow (dropped newest)";
            size_t slot = (q_head + q_count) % MAX_EVENT_QUEUE;
            QueuedEvent *qe = &queue[slot];
            memset(qe, 0, sizeof *qe);
            qe->event_id = eid;
            qe->nargs = nargs;
            for (size_t i = 0; i < nargs; ++i) {
                qe->vals[i] = vals[i];
                qe->is_bool[i] = is_bool[i];
                MemEntry *me = jbo_find_by_ptr((uintptr_t)(uint64_t)vals[i]);
                if (me) {
                    jbo_retain(me);
                    qe->refs[i] = me;
                }
            }
            ++q_count;
            return NULL;
        }
        return dispatch_sync(eid, vals, is_bool, depth);
    }

    return "invalid event statement";
}
