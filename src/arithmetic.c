#include "compiler.h"
#include "mempool.h"
#include "array.h"
#include "types.h"
#include "struct.h"
#include "package.h"
#include "ffi_runtime.h"
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern FfiContext *g_ffi_ctx;

/* Expressions have no runtime inputs. Parse and fold them in source order. */
typedef struct {
    double n;
    int boolean;
    int kind;
    char inst[256];
    void *ptr;
    const char *str;
    unsigned char from_c;
    unsigned char gc_enabled;
} Value;
typedef struct { char name[64]; Value value; size_t level; int fixed_type; } Binding;
static Binding bindings[MAX_CODE];
static size_t nbindings, statements;

/* Interned string pool for inline string literals and C-returned strings in FFI calls. */
typedef struct PinnedString {
    struct PinnedString *next;
    size_t len;
    char data[];
} PinnedString;
static PinnedString *strings[1024];

static void free_strings(void) {
    for (size_t i = 0; i < 1024; ++i) {
        while (strings[i]) {
            PinnedString *entry = strings[i];
            strings[i] = entry->next;
            free(entry);
        }
    }
}

static size_t ffi_unescape_str(const char *src, size_t len, char *dst, size_t cap) {
    size_t di = 0;
    for (size_t si = 0; si < len && di + 1 < cap; ++si) {
        char ch = src[si];
        if (ch == '\\' && si + 1 < len) {
            ++si;
            switch (src[si]) {
            case 'n':  ch = '\n'; break;
            case 'r':  ch = '\r'; break;
            case 't':  ch = '\t'; break;
            case '\\': ch = '\\'; break;
            case '"':  ch = '"';  break;
            default:   ch = src[si]; break;
            }
        }
        dst[di++] = ch;
    }
    if (cap) dst[di] = 0;
    return di;
}

static const char *ffi_pin_str(const char *unesc, size_t ulen) {
    static int registered;
    if (!unesc || ulen > SIZE_MAX - sizeof(PinnedString) - 1) return NULL;
    if (!registered && atexit(free_strings)) return NULL;
    registered = 1;
    size_t hash = 0;
    for (size_t i = 0; i < ulen; ++i) hash = hash * 33 + (unsigned char)unesc[i];
    PinnedString **bucket = &strings[hash % 1024];
    for (PinnedString *e = *bucket; e; e = e->next)
        if (e->len == ulen && !memcmp(e->data, unesc, ulen)) return e->data;
    PinnedString *e = malloc(sizeof *e + ulen + 1);
    if (!e) return NULL;
    e->next = *bucket;
    e->len = ulen;
    memcpy(e->data, unesc, ulen);
    e->data[ulen] = 0;
    *bucket = e;
    return e->data;
}

static const char *ffi_intern_str(const char *s, size_t len) {
    if (!s || len == SIZE_MAX) return NULL;
    if (!memchr(s, '\\', len)) return ffi_pin_str(s, len);
    char *tmp = malloc(len + 1);
    if (!tmp) return NULL;
    size_t n = ffi_unescape_str(s, len, tmp, len + 1);
    const char *result = ffi_pin_str(tmp, n);
    free(tmp);
    return result;
}

enum { MAX_ARGS = 16, MAX_FUNCTIONS = 256, MAX_OVERLOADS = 128, TY_PTR = 99, TY_FUNC_BASE = 300 };
typedef struct {
    char name[256], params[MAX_ARGS][64];
    int param_types[MAX_ARGS];
    int param_arity[MAX_ARGS];
    size_t start, lines;
    size_t arity, level, visible;
    int ret_type;
    int has_return;
    int owner_type; /* -1 for regular function, TypeKind or TY_STRUCT_BASE+def_id for method */
} Function;
typedef struct {
    char op[8];
    int is_unary;
    int lhs_type, rhs_type, ret_type;
    char lhs_name[64], rhs_name[64];
    size_t start, lines;
    int has_return;
} OpOverload;
static OpOverload overloads[MAX_OVERLOADS];
static size_t noverloads;
static OpOverload *pending_op;
static int in_overload_exec;
static Function functions[MAX_FUNCTIONS];
static size_t nfunctions, calls, nlines;
static char body_lines[MAX_CODE][1025];
static Function *pending;

int in_function(void) { return pending != NULL || pending_op != NULL; }

void math_leave(size_t level) {
    while (nfunctions && functions[nfunctions-1].level == level) --nfunctions;
    while (nbindings && bindings[nbindings-1].level == level) --nbindings;
}

enum Op {
    END, NUM, NAME, DOTTED, COMMA, TRUE_LIT, FALSE_LIT, NULL_LIT, STR_LIT, OPEN, CLOSE, SET,
    ADD, SUB, MUL, DIVIDE, FLOOR_DIV, MOD, POWER, INC, DEC,
    LT, LE, GT, GE, EQ, NE, BAND, BOR, BXOR, BNOT, SHL, SHR,
    NEGATE, BOTH, EITHER, XOR, NAND, NOR, XNOR, IMPLIES, IFF
};
typedef struct { const char *text; enum Op op; int precedence; } Token;
/* Longest symbolic spelling first. Compound assignments share their base op. */
static const Token operators[] = {
    {"&&=",BOTH,1},{"||=",EITHER,1},{"^^=",XOR,1},
    {"**=",POWER,1},{"//=",FLOOR_DIV,1},{"<<=",SHL,1},{">>=",SHR,1},
    {"<=>",IFF,2},{"=>",IMPLIES,3},{"++",INC,16},{"--",DEC,16},
    {"+=",ADD,1},{"-=",SUB,1},{"*=",MUL,1},{"/=",DIVIDE,1},{"%=",MOD,1},
    {"&=",BAND,1},{"|=",BOR,1},{"^=",BXOR,1},
    {"**",POWER,15},{"//",FLOOR_DIV,13},{"==",EQ,10},{"!=",NE,10},
    {"<=",LE,10},{">=",GE,10},{"<<",SHL,11},{">>",SHR,11},
    {"!&",NAND,6},{"!|",NOR,4},{"!^",XNOR,5},
    {"&&",BOTH,6},{"||",EITHER,4},{"^^",XOR,5},
    {"=",SET,1},{"<",LT,10},{">",GT,10},
    {"+",ADD,12},{"-",SUB,12},{"*",MUL,13},{"/",DIVIDE,13},{"%",MOD,13},
    {"&",BAND,9},{"|",BOR,7},{"^",BXOR,8},{"~",BNOT,0},{"!",NEGATE,0},
    {",",COMMA,0},{"(",OPEN,0},{")",CLOSE,0},
    {"true",TRUE_LIT,0},{"false",FALSE_LIT,0},
    {"null",NULL_LIT,0},
    {"yes",TRUE_LIT,0},{"no",FALSE_LIT,0},
    {"positive",TRUE_LIT,0},{"negative",FALSE_LIT,0},
    {"jetnu",TRUE_LIT,0},{"jitfa",FALSE_LIT,0},
    {"not",NEGATE,0},
    {"and",BOTH,6},{"or",EITHER,4},{"xor",XOR,5},{"nand",NAND,6},
    {"nor",NOR,4},{"xnor",XNOR,5},{"implies",IMPLIES,3},{"iff",IFF,2},
    {"sumji",ADD,12},{"vimcu",SUB,12},{"pilji",MUL,13},{"dilcu",DIVIDE,13},{"tenfa",POWER,15}
};

typedef struct {
    const char *cursor, *error;
    size_t level;
    /* Function bodies see their local frame and the definition environment. */
    size_t base, visible, function_limit;
    Token token;
    char dotted[256];
    char name[64];
    double literal;
    const char *str_lit;
} Parser;

static int truthy(double n) { return n > 0; }
static Value number(double x) { Value v = {0}; v.n = x; v.kind = TY_F64; return v; }
static Value boolean(int x) { Value v = {0}; v.n = !!x; v.boolean = 1; v.kind = TY_BOOL; return v; }
static Value typed_val(double x, int kind) { Value v = {0}; v.n = x; v.boolean = (kind == TY_BOOL); v.kind = kind; return v; }
static Value ptr_val(void *p) {
    Value v = {0};
    v.kind = TY_PTR;
    v.ptr = p;
    v.from_c = 1;
    v.gc_enabled = 0;
    return v;
}
static Value str_val(const char *s, int from_c) {
    Value v = {0};
    v.kind = TY_STR;
    v.str = s;
    v.from_c = (unsigned char)(from_c ? 1 : 0);
    v.gc_enabled = 0;
    return v;
}
static Value struct_val(int def_id, const char *inst_name) {
    Value v = {0};
    v.kind = TY_STRUCT_BASE + def_id;
    snprintf(v.inst, sizeof v.inst, "%s", inst_name);
    return v;
}
static Value fail(Parser *p, const char *message) {
    if (!p->error) p->error = message;
    return number(0);
}

static int word_char(unsigned char c) { return isalnum(c) || c == '_'; }

static void next(Parser *p) {
    const char *s = p->cursor;
    while (isspace((unsigned char)*s)) ++s;
    p->token = (Token){NULL,END,0};
    if (!*s || p->error) return;
    if (*s == '"') {
        const char *start = ++s;
        while (*s) {
            if (*s == '\\' && s[1]) { s += 2; continue; }
            if (*s == '"') break;
            ++s;
        }
        if (*s != '"') { fail(p, "unterminated string literal"); return; }
        p->str_lit = ffi_intern_str(start, (size_t)(s - start));
        if (!p->str_lit) fail(p, "out of memory interning FFI string");
        p->cursor = s + 1;
        p->token.op = STR_LIT;
        return;
    }
    if (isdigit((unsigned char)*s) || (*s == '.' && isdigit((unsigned char)s[1]))) {
        char *end;
        p->literal = strtod(s, &end);
        if (!isfinite(p->literal)) fail(p,"numeric literal out of range");
        p->cursor = end;
        p->token.op = NUM;
        return;
    }
    if (*s == '.' && (isalpha((unsigned char)s[1]) || s[1] == '_')) {
        size_t used = 0;
        for (;;) {
            const char *start = s++;
            while (word_char((unsigned char)*s)) ++s;
            size_t n = (size_t)(s-start);
            if (used + n + 1 > sizeof p->dotted) {
                fail(p,"function name exceeds 127 characters");
                return;
            }
            memcpy(p->dotted + used,start,n);
            used += n;
            const char *end = s;
            while (isspace((unsigned char)*s)) ++s;
            if (s == end || *s != '.' || !(isalpha((unsigned char)s[1]) || s[1] == '_')) break;
            if (used == sizeof p->dotted-1) { fail(p,"function name too long"); return; }
            p->dotted[used++] = ' ';
        }
        p->dotted[used] = 0;
        p->cursor = s;
        p->token.op = DOTTED;
        return;
    }
    static const struct { const char *text; enum Op op; } lojban_bools[] = {
        {"go'i",TRUE_LIT},{"ja'a",TRUE_LIT},{"je'a",TRUE_LIT},
        {"na'e",FALSE_LIT},{"to'e",FALSE_LIT},{"no'e",FALSE_LIT}
    };
    for (size_t i = 0; i < sizeof lojban_bools / sizeof *lojban_bools; ++i) {
        size_t n = strlen(lojban_bools[i].text);
        if (!strncmp(s, lojban_bools[i].text, n) && !word_char((unsigned char)s[n]) && s[n] != '\'') {
            p->cursor = s + n;
            p->token = (Token){lojban_bools[i].text, lojban_bools[i].op, 0};
            return;
        }
    }
    /* Verbal Lojban integer/decimal literals: no(0), pa(1), re(2), ci(3), vo(4),
       mu(5), xa(6), ze(7), bi(8), so(9), pi(.), e.g. pano=10, papi xa=1.6 */
    if (isalpha((unsigned char)*s)) {
        static const char *const jdigs[10] = {"no","pa","re","ci","vo","mu","xa","ze","bi","so"};
        size_t wlen = 0;
        while (word_char((unsigned char)s[wlen])) ++wlen;
        if (wlen >= 2 && !(wlen == 2 && !memcmp(s, "no", 2)) && (wlen % 2 == 0 || (wlen >= 4 && !memcmp(s, "pi", 2)))) {
            char dbuf[64];
            size_t di = 0, si = 0;
            int has_pi = 0, ok = 1;
            while (si < wlen && di + 1 < sizeof dbuf) {
                if (!memcmp(s + si, "pi", 2) && !has_pi && di > 0 && si + 2 < wlen) {
                    dbuf[di++] = '.';
                    has_pi = 1;
                    si += 2;
                    continue;
                }
                int found = -1;
                if (si + 2 <= wlen) {
                    for (int d = 0; d < 10; ++d) {
                        if (!memcmp(s + si, jdigs[d], 2)) { found = d; break; }
                    }
                }
                if (found < 0) { ok = 0; break; }
                dbuf[di++] = (char)('0' + found);
                si += 2;
            }
            if (ok && si == wlen && di > 0) {
                dbuf[di] = 0;
                p->literal = strtod(dbuf, NULL);
                p->cursor = s + wlen;
                p->token.op = NUM;
                return;
            }
        }
    }
    size_t length = 0;
    while (word_char((unsigned char)s[length])) ++length;
    for (size_t i = 0; i < sizeof operators / sizeof *operators; ++i) {
        Token t = operators[i];
        size_t n = strlen(t.text);
        if ((!length || n == length) && !strncmp(s,t.text,n)) {
            p->cursor = s+n;
            p->token = t;
            return;
        }
    }
    if (!length) { fail(p,"unexpected character in expression"); return; }
    if (length >= sizeof p->name) { fail(p,"variable name exceeds 63 characters"); return; }
    memcpy(p->name, s, length);
    p->name[length] = 0;
    p->cursor = s + length;
    p->token.op = NAME;
}

static Binding *find_name(Parser *p, const char *name) {
    for (size_t i = nbindings; i > p->base; --i)
        if (!strcmp(bindings[i-1].name,name)) return &bindings[i-1];
    for (size_t i = p->visible; i; --i)
        if (!strcmp(bindings[i-1].name, name)) return &bindings[i-1];
    return NULL;
}

static void store(Parser *p, const char *name, Value value) {
    Binding *b = find_name(p,name);
    if (!b || b < bindings + p->base || b->level < p->level) {
        if (nbindings == MAX_CODE) { fail(p,"too many numeric bindings"); return; }
        b = &bindings[nbindings++];
        strcpy(b->name,name);
        b->level = p->level;
        b->fixed_type = 0;
    }
    if (b->fixed_type) {
        double cast = 0;
        const char *err = type_check_and_cast(b->value.kind, value.n, value.boolean, &cast);
        if (err) { fail(p, err); return; }
        value = typed_val(cast, b->value.kind);
    }
    b->value = value;
}

static int integer(double n) {
    return n >= INT32_MIN && n <= INT32_MAX && trunc(n) == n;
}

static Value bits(uint32_t x) {
    return number(x > INT32_MAX ? (double)x - 4294967296.0 : (double)x);
}

static Value apply(Parser *p, enum Op op, double a, double b) {
    double result;
    if ((op == DIVIDE || op == FLOOR_DIV || op == MOD) && b == 0)
        return fail(p,"division or modulo by zero");
    switch (op) {
    case ADD: result = a+b; break;
    case SUB: result = a-b; break;
    case MUL: result = a*b; break;
    case DIVIDE: result = a/b; break;
    case FLOOR_DIV: result = floor(a/b); break;
    case MOD:
        result = fmod(a,b);
        if (result && (result < 0) != (b < 0)) result += b;
        break;
    case POWER: result = pow(a,b); break;
    case LT: return boolean(a<b);
    case LE: return boolean(a<=b);
    case GT: return boolean(a>b);
    case GE: return boolean(a>=b);
    case EQ: return boolean(a==b);
    case NE: return boolean(a!=b);
    case BOTH: return boolean(truthy(a) && truthy(b));
    case EITHER: return boolean(truthy(a) || truthy(b));
    case XOR: return boolean(truthy(a) != truthy(b));
    case NAND: return boolean(!(truthy(a) && truthy(b)));
    case NOR: return boolean(!(truthy(a) || truthy(b)));
    case XNOR: case IFF: return boolean(truthy(a) == truthy(b));
    case IMPLIES: return boolean(!truthy(a) || truthy(b));
    case SHL: case SHR: case BAND: case BOR: case BXOR: case BNOT: {
        if (!integer(a) || !integer(b)) return fail(p,"bitwise operators require signed 32-bit integers");
        uint32_t x = (uint32_t)(int32_t)a, y = (uint32_t)(int32_t)b;
        if (op == BAND) return bits(x & y);
        if (op == BOR) return bits(x | y);
        if (op == BXOR) return bits(x ^ y);
        if (op == BNOT) return bits(~x);
        if (y >= 32) return fail(p,"shift count must be 0..31");
        if (op == SHL) return bits(x << y);
        return bits(a < 0 ? ~(~x >> y) : x >> y);
    }
    default: return fail(p,"invalid binary operator");
    }
    if (!isfinite(result)) return fail(p,"non-finite result or invalid power");
    return number(result);
}

static Value parse(Parser *, int, int, int, int *);
static int parse_any_type(const char *w);

static Function *find_function_exact(const char *name, size_t limit) {
    while (limit) {
        Function *f = &functions[--limit];
        if (f->owner_type < 0 && !strcmp(f->name,name)) return f;
    }
    return NULL;
}

static int fn_exists_cb(const char *cand, void *ctx) {
    size_t limit = *(const size_t *)ctx;
    return find_function_exact(cand, limit) != NULL;
}

static Function *find_function(const char *name, size_t limit) {
    char resolved[256];
    if (!package_resolve(name, fn_exists_cb, &limit, resolved, sizeof resolved))
        return NULL;
    return find_function_exact(resolved, limit);
}

static Function *find_method_exact(const char *name, int owner_type, size_t limit) {
    while (limit) {
        Function *f = &functions[--limit];
        if (f->owner_type == owner_type && !strcmp(f->name, name)) return f;
    }
    return NULL;
}

static Function *find_method(const char *name, int owner_type, size_t limit, int rec_depth) {
    if (rec_depth > 16) return NULL;
    Function *f = find_method_exact(name, owner_type, limit);
    if (f) return f;
    if (owner_type >= TY_STRUCT_BASE) {
        const int *tmpls = NULL;
        size_t ntmpls = 0;
        if (struct_get_templates(owner_type - TY_STRUCT_BASE, &tmpls, &ntmpls)) {
            for (size_t i = 0; i < ntmpls; ++i) {
                f = find_method(name, TY_STRUCT_BASE + tmpls[i], limit, rec_depth + 1);
                if (f) return f;
            }
        }
    }
    return NULL;
}

typedef struct { const char *name; int op; size_t arity; } Builtin;
static const Builtin *find_builtin(const char *name) {
    static const Builtin table[] = {
        {".gpio .output",  PIN_OUT,      1},
        {".gpio .high",    PIN_HIGH,     1},
        {".gpio .low",     PIN_LOW,      1},
        {".delay",         WAIT_MS,      1},
        {".cam .sccb",     CAM_SCCB,     2},
        {".cam .sync",     CAM_SYNC,     4},
        {".cam .data",     CAM_DATA,     8},
        {".cam .sensor",   CAM_SENSOR,   1},
        {".cam .init",     CAM_INIT,     1},
        {".cam .reg",      CAM_REG,      3},
        {".cam .capture",  CAM_CAPTURE,  0},
        {".display .spi",  DISP_SPI,     5},
        {".display .i2c",  DISP_I2C,     2},
        {".display .init", DISP_INIT,    1},
        {".display .clear",DISP_CLEAR,   1},
        {".display .pixel",DISP_PIXEL,   3},
        {".display .rect", DISP_RECT,    5},
        {".antenna .mode", ANTENNA_MODE, 2},
        {".matrix .set",   MATRIX_SET,   3},
        {".matrix .clear", MATRIX_CLEAR, 0},
        {".matrix .show",  MATRIX_SHOW,  0},
        {".rf .init",       RF_INIT,      1},
        {".rf .reg",        RF_REG,       2},
        {".lora .spi",      LORA_SPI,     7},
        {".lora .init",     LORA_INIT,    1},
        {".lora .tx",       LORA_TX,      2},
        {".servo .set",     SERVO_SET,    2},
        {".motor .set",     MOTOR_SET,    2},
    };
    for (size_t i = 0; i < sizeof table / sizeof *table; ++i)
        if (!strcmp(name, table[i].name)) return &table[i];
    return NULL;
}

static int is_s3_target(const char *t) {
    return t && (!strcmp(t,"esp32-s3") || !strcmp(t,"esp32-s3-n8r8") ||
                 !strcmp(t,"esp32-s3-n16r8") || !strcmp(t,"heltec-lora-v4") ||
                 !strcmp(t,"thinknode-m2") || !strcmp(t,"waveshare-s3-watch") ||
                 !strcmp(t,"waveshare-s3-epaper") || !strcmp(t,"klayers-s3-349") ||
                 !strcmp(t,"nano-esp32") || !strcmp(t,"esp32-s3-eth-poe") || !strcmp(t,"esp32-s3-cam-ov3660") || !strcmp(t,"m5sticks3"));
}

static int valid_s3_gpio(int n) {
    return n >= 0 && n <= 48 && ((0x000187c00027fffeULL & (1ULL << n)) != 0);
}

static int valid_esp32_gpio(int n) {
    /* Output-capable ESP32-WROOM-32 GPIOs (exclude flash 6..11, UART0 1/3, input-only 34..39). */
    return n >= 0 && n <= 33 && ((0x000000030eeff034ULL & (1ULL << n)) != 0);
}

static int valid_c5_gpio(int n) {
    /* ESP32-C5 safe GPIOs (exclude strapping/USB/UART0/flash). */
    return n >= 0 && n <= 28 && ((0x0000000007c3c7cfULL & (1ULL << n)) != 0);
}

static int valid_c6_gpio(int n) {
    return n >= 0 && n <= 30 && ((0x0000000000fc4ccfULL & (1ULL << n)) != 0);
}

static int valid_c3_gpio(int n) {
    return n >= 0 && n <= 10 && ((0x00000000000004fbULL & (1ULL << n)) != 0);
}

static int valid_pin_for_target(int n, const char *t, const char **err) {
    if (is_s3_target(t)) {
        *err = "use ESP32-S3 GPIO 1..18, 21, 38..42, 47 or 48";
        return valid_s3_gpio(n);
    }
    if (t && (!strcmp(t,"esp32-c6") || !strcmp(t,"m5stack-nanoc6") || !strcmp(t,"esp32-c6-watch"))) {
        *err = "use GPIO 0, 1, 2, 3, 6, 7, 10, 11, 14 or 18..23";
        return valid_c6_gpio(n);
    }
    if (t && (!strcmp(t,"esp32-p4") || !strcmp(t,"esp32-p4-nano") || !strcmp(t,"klayers-p4-eth"))) {
        *err = "use ESP32-P4 GPIO 0..54";
        return n >= 0 && n <= 54;
    }
    if (t && !strcmp(t,"uno-q-mcu")) {
        *err = "use STM32U585 GPIO 0..15 (PA0..PA15)";
        return n >= 0 && n <= 15;
    }
    if (t && !strcmp(t,"artemis-atp")) {
        *err = "use SparkFun Artemis ATP pin 0..47";
        return n >= 0 && n <= 47;
    }
    if (t && !strcmp(t,"adf4351-rf")) {
        *err = "use ADF4351 RF board GPIO 0..15";
        return n >= 0 && n <= 15;
    }
    if (t && !strcmp(t,"nucleo-l010rb")) {
        *err = "use STM32L010RB GPIO 0..15 (PA0..PA15)";
        return n >= 0 && n <= 15;
    }
    if (t && !strcmp(t,"microbit-wukong")) {
        *err = "use micro:bit nRF52833 P0 pin 0..31";
        return n >= 0 && n <= 31;
    }
    if (t && (!strcmp(t,"esp8266") || !strcmp(t,"esp8266-nodemcu") || !strcmp(t,"esp8266-d1-mini"))) {
        *err = "use ESP8266 GPIO 0, 2, 4, 5, 12, 13, 14, 15 or 16";
        return n >= 0 && n <= 16 && ((0x1f035u & (1u << n)) != 0);
    }
    if (t && !strcmp(t,"rak4631")) {
        *err = "use RAK4631 nRF52840 GPIO 0..47";
        return n >= 0 && n <= 47;
    }
    if (t && !strcmp(t,"esp32-c5")) {
        *err = "use ESP32-C5 GPIO 0..3, 6..10, 14..17 or 22..26";
        return valid_c5_gpio(n);
    }
    if (t && (!strcmp(t,"esp32-c3") || !strcmp(t,"xteink-x3"))) {
        *err = "use GPIO 0, 1, 3, 4, 5, 6, 7 or 10";
        return valid_c3_gpio(n);
    }
    if (t && (!strcmp(t,"nrf54l15-dk") || !strcmp(t,"an54lq-db-15") || !strcmp(t,"an54lq-uat"))) {
        *err = "use nRF54L15 GPIO 0..31";
        return n >= 0 && n <= 31;
    }
    if (t && !strcmp(t,"teensy41")) {
        *err = "use Teensy 4.1 pin 0..41";
        return n >= 0 && n <= 41;
    }
    if (t && (!strcmp(t,"esp32") || !strcmp(t,"esp32-devkitc-32") || !strcmp(t,"esp32-d1-mini") || !strcmp(t,"esp32-st7789-19") || !strcmp(t,"esp32-2432s028r"))) {
        *err = "use ESP32 GPIO 2, 4, 5, 12..19, 21..23, 25..27, 32 or 33";
        return valid_esp32_gpio(n);
    }
    if (t && (!strcmp(t,"rp2040") || !strcmp(t,"rp2350-geek") || !strcmp(t,"rp2350b-plus-w") || !strcmp(t,"rp2350-matrix"))) {
        *err = "use RP2040/RP2350 GPIO 0..29";
        return n >= 0 && n <= 29;
    }
    if (t && !strcmp(t,"xiao-mg24")) {
        *err = "use XIAO MG24 pin 0..19";
        return n >= 0 && n <= 19;
    }
    if (t && !strcmp(t,"xiao-samd21")) {
        *err = "use XIAO SAMD21 pin 0..10";
        return n >= 0 && n <= 10;
    }
    if (t && !strcmp(t,"uno-r3")) {
        *err = "use Arduino UNO R3 pin 0..19 (D0..D13, A0..A5)";
        return n >= 0 && n <= 19;
    }
    if (t && !strcmp(t,"teensy2pp")) {
        *err = "use Teensy 2.0++ pin 0..19 (PORTD/B/C)";
        return n >= 0 && n <= 19;
    }
    if (t && !strcmp(t,"uno-r4-wifi")) {
        *err = "use Arduino UNO R4 WiFi pin 0..19 (D0..D13, A0..A5)";
        return n >= 0 && n <= 19;
    }
    if (t && !strcmp(t,"zynq-7010")) {
        *err = "use Zynq-7010 MIO GPIO 0..53";
        return n >= 0 && n <= 53;
    }
    *err = "use a supported GPIO pin for the selected target";
    return n >= 0 && n <= 53;
}

static Value device_call(Parser *p, int op, Value *args, size_t nargs) {
    static uint64_t configured, cam_pins;
    int vals[MAX_ARGS];
    for (size_t i = 0; i < nargs; ++i) {
        if (!integer(args[i].n)) return fail(p,"hardware arguments must be integers");
        vals[i] = (int)args[i].n;
    }
    Instruction ins = {op, 0, 0, 0};
    if (op == WAIT_MS) {
        int n = vals[0];
        if (n < 0 || n > 60000) return fail(p,"delay must be 0..60000 milliseconds");
        ins.x = n;
    } else if (op == PIN_OUT || op == PIN_HIGH || op == PIN_LOW) {
        int n = vals[0];
        const char *msg = NULL;
        if (!valid_pin_for_target(n, selected_target, &msg)) return fail(p, msg);
        if (op == PIN_OUT) configured |= 1ULL << n;
        else if (!(configured & (1ULL << n))) return fail(p,"configure pin with .gpio .output first");
        ins.x = n;
    } else if (op == CAM_SCCB || op == CAM_SYNC || op == CAM_DATA) {
        if ((op == CAM_SCCB && cam_cfg.has_sccb) ||
            (op == CAM_SYNC && cam_cfg.has_sync) ||
            (op == CAM_DATA && cam_cfg.has_data))
            return fail(p,"camera pin group already configured");
        uint64_t group = 0;
        for (size_t i = 0; i < nargs; ++i) {
            if (!valid_s3_gpio(vals[i]))
                return fail(p,"use ESP32-S3 GPIO 1..18, 21, 38..42, 47 or 48");
            uint64_t bit = 1ULL << vals[i];
            if ((cam_pins | group) & bit) return fail(p,"duplicate camera GPIO pin");
            group |= bit;
        }
        cam_pins |= group;
        if (op == CAM_SCCB) {
            cam_cfg.has_sccb = 1;
            cam_cfg.siod = vals[0];
            cam_cfg.sioc = vals[1];
            ins.x = vals[0];
            ins.y = vals[1];
        } else if (op == CAM_SYNC) {
            cam_cfg.has_sync = 1;
            cam_cfg.xclk = vals[0];
            cam_cfg.pclk = vals[1];
            cam_cfg.vsync = vals[2];
            cam_cfg.href = vals[3];
        } else {
            cam_cfg.has_data = 1;
            for (int i = 0; i < 8; ++i) cam_cfg.data[i] = vals[i];
        }
        has_cam_ops = 1;
    } else if (op == CAM_SENSOR) {
        if (vals[0] != 2640 && vals[0] != 3660)
            return fail(p,"camera sensor must be 2640 (OV2640) or 3660 (OV3660)");
        cam_cfg.sensor = vals[0];
        ins.x = vals[0];
        has_cam_ops = 1;
    } else if (op == CAM_INIT) {
        if (!cam_cfg.has_sccb || !cam_cfg.has_sync || !cam_cfg.has_data)
            return fail(p,"configure .cam .sccb, .cam .sync and .cam .data before .cam .init");
        if (vals[0] < 1 || vals[0] > 20) return fail(p,"camera XCLK must be 1..20 MHz");
        if (!cam_cfg.sensor) cam_cfg.sensor = 2640;
        cam_cfg.initialized = 1;
        ins.x = vals[0];
        ins.y = cam_cfg.sensor;
        has_cam_ops = 1;
    } else if (op == CAM_REG) {
        if (!cam_cfg.has_sccb) return fail(p,"configure .cam .sccb before .cam .reg");
        if (vals[0] < 0 || vals[0] > 127) return fail(p,"SCCB address must be 0..127");
        if (vals[1] < 0 || vals[1] > 65535 || vals[2] < 0 || vals[2] > 255)
            return fail(p,"camera register must be 0..65535 and value 0..255");
        ins.verb = vals[0];
        ins.x = vals[1];
        ins.y = vals[2];
        has_cam_ops = 1;
    } else if (op == CAM_CAPTURE) {
        if (!cam_cfg.initialized) return fail(p,"call .cam .init before .cam .capture");
        has_cam_ops = 1;
    } else if (op == DISP_SPI) {
        const char *msg = NULL;
        uint64_t used = 0;
        for (size_t i = 0; i < 5; ++i) {
            if (!valid_pin_for_target(vals[i], selected_target, &msg)) return fail(p, msg);
            if (used & (1ULL << vals[i])) return fail(p,"duplicate display SPI GPIO pin");
            used |= 1ULL << vals[i];
        }
        disp_cfg.has_spi = 1;
        disp_cfg.sclk = vals[0];
        disp_cfg.mosi = vals[1];
        disp_cfg.cs = vals[2];
        disp_cfg.dc = vals[3];
        disp_cfg.rst = vals[4];
        has_display_ops = 1;
    } else if (op == DISP_I2C) {
        const char *msg = NULL;
        if (!valid_pin_for_target(vals[0], selected_target, &msg) ||
            !valid_pin_for_target(vals[1], selected_target, &msg)) return fail(p, msg);
        if (vals[0] == vals[1]) return fail(p,"duplicate display I2C GPIO pin");
        disp_cfg.has_i2c = 1;
        disp_cfg.sda = vals[0];
        disp_cfg.scl = vals[1];
        has_display_ops = 1;
    } else if (op == DISP_INIT) {
        if (vals[0] < 0 || vals[0] > 4)
            return fail(p,"display type must be 0 (SSD1306), 1 (ST7789), 2 (ILI9341), 3 (E6 e-paper) or 4 (172x640 IPS)");
        if (vals[0] == 0 && !disp_cfg.has_i2c)
            return fail(p,"configure .display .i2c before SSD1306 init");
        if (vals[0] >= 1 && !disp_cfg.has_spi)
            return fail(p,"configure .display .spi before SPI display init");
        disp_cfg.initialized = 1;
        disp_cfg.type = vals[0];
        disp_cfg.w = vals[0] == 0 ? 128 : vals[0] == 3 ? 400 : vals[0] == 4 ? 172 : 240;
        disp_cfg.h = vals[0] == 0 ? 64 : vals[0] == 1 ? 240 : vals[0] == 3 ? 400 : vals[0] == 4 ? 640 : 320;
        ins.x = vals[0];
        has_display_ops = 1;
    } else if (op == DISP_CLEAR || op == DISP_PIXEL || op == DISP_RECT) {
        if (!disp_cfg.initialized) return fail(p,"call .display .init first");
        if (disp_op_count >= 256) return fail(p,"too many display drawing commands");
        DisplayOp dop = {0, 0, 1, 1, 0};
        if (op == DISP_CLEAR) {
            dop.w = disp_cfg.w;
            dop.h = disp_cfg.h;
            dop.color = vals[0] & 0xffff;
        } else if (op == DISP_PIXEL) {
            if (vals[0] < 0 || vals[0] >= disp_cfg.w || vals[1] < 0 || vals[1] >= disp_cfg.h)
                return fail(p,"display pixel coordinates out of bounds");
            dop.x = vals[0];
            dop.y = vals[1];
            dop.color = vals[2] & 0xffff;
        } else {
            if (vals[0] < 0 || vals[1] < 0 || vals[2] <= 0 || vals[3] <= 0 ||
                vals[0] + vals[2] > disp_cfg.w || vals[1] + vals[3] > disp_cfg.h)
                return fail(p,"display rect out of bounds");
            dop.x = vals[0];
            dop.y = vals[1];
            dop.w = vals[2];
            dop.h = vals[3];
            dop.color = vals[4] & 0xffff;
        }
        ins.x = (int)disp_op_count;
        disp_ops[disp_op_count++] = dop;
        has_display_ops = 1;
    } else if (op == ANTENNA_MODE) {
        const char *msg = NULL;
        if (!valid_pin_for_target(vals[0], selected_target, &msg)) return fail(p, msg);
        if (vals[1] != 0 && vals[1] != 1) return fail(p,"antenna mode must be 0 (internal) or 1 (external)");
        ins.x = vals[0];
        ins.y = vals[1];
    } else if (op == MATRIX_SET) {
        if (vals[0] < 0 || vals[0] > 7 || vals[1] < 0 || vals[1] > 11 || (vals[2] != 0 && vals[2] != 1))
            return fail(p,"matrix requires row 0..7, col 0..11 and value 0..1");
        ins.verb = vals[0];
        ins.x = vals[1];
        ins.y = vals[2];
        has_matrix_ops = 1;
    } else if (op == MATRIX_CLEAR || op == MATRIX_SHOW) {
        has_matrix_ops = 1;
    } else if (op == RF_INIT) {
        if (vals[0] < 70 || vals[0] > 6000)
            return fail(p,"AD9363 frequency must be 70..6000 MHz");
        ins.x = vals[0];
        has_rf_ops = 1;
    } else if (op == RF_REG) {
        if (vals[0] < 0 || vals[0] > 1023 || vals[1] < 0 || vals[1] > 255)
            return fail(p,"AD9363 reg must be 0..1023 and val 0..255");
        ins.x = vals[0];
        ins.y = vals[1];
        has_rf_ops = 1;
    } else if (op == LORA_SPI) {
        const char *msg = NULL;
        uint64_t used = 0;
        for (size_t i = 0; i < 7; ++i) {
            if (!valid_pin_for_target(vals[i], selected_target, &msg)) return fail(p, msg);
            if (used & (1ULL << vals[i])) return fail(p,"duplicate LoRa GPIO pin");
            used |= 1ULL << vals[i];
        }
        lora_cfg.configured = 1;
        lora_cfg.sclk = vals[0];
        lora_cfg.mosi = vals[1];
        lora_cfg.miso = vals[2];
        lora_cfg.cs = vals[3];
        lora_cfg.rst = vals[4];
        lora_cfg.busy = vals[5];
        lora_cfg.dio1 = vals[6];
        has_lora_ops = 1;
    } else if (op == LORA_INIT) {
        if (!lora_cfg.configured) return fail(p,"configure .lora .spi before .lora .init");
        if (vals[0] < 150 || vals[0] > 960) return fail(p,"SX1262 LoRa frequency must be 150..960 MHz");
        lora_cfg.initialized = 1;
        lora_cfg.freq_mhz = vals[0];
        ins.x = vals[0];
        has_lora_ops = 1;
    } else if (op == LORA_TX) {
        if (!lora_cfg.initialized) return fail(p,"call .lora .init before .lora .tx");
        if (vals[0] < 0 || vals[0] > 255 || vals[1] < 0 || vals[1] > 255)
            return fail(p,"LoRa opcode and byte must be 0..255");
        ins.x = vals[0];
        ins.y = vals[1];
        has_lora_ops = 1;
    } else if (op == SERVO_SET) {
        if (vals[0] < 0 || vals[0] > 7 || vals[1] < 0 || vals[1] > 180)
            return fail(p,"servo requires channel 0..7 and angle 0..180");
        ins.x = vals[0];
        ins.y = vals[1];
        has_wukong_ops = 1;
    } else if (op == MOTOR_SET) {
        if (vals[0] < 1 || vals[0] > 2 || vals[1] < -100 || vals[1] > 100)
            return fail(p,"motor requires channel 1..2 and speed -100..100");
        ins.x = vals[0];
        ins.y = vals[1];
        has_wukong_ops = 1;
    }
    if (!reserve_instruction()) return fail(p,"instruction storage exhausted");
    code[count++] = ins;
    has_device_ops = 1;
    return number(0);
}

static const char *op_symbol(enum Op op) {
    switch (op) {
    case ADD: return "+"; case SUB: return "-"; case MUL: return "*";
    case DIVIDE: return "/"; case FLOOR_DIV: return "//"; case MOD: return "%";
    case POWER: return "**"; case LT: return "<"; case LE: return "<=";
    case GT: return ">"; case GE: return ">="; case EQ: return "=="; case NE: return "!=";
    case BAND: return "&"; case BOR: return "|"; case BXOR: return "^";
    case BNOT: return "~"; case SHL: return "<<"; case SHR: return ">>";
    case NEGATE: return "!"; case BOTH: return "&&"; case EITHER: return "||";
    case XOR: return "^^"; case NAND: return "!&"; case NOR: return "!|";
    case XNOR: return "!^"; case IMPLIES: return "=>"; case IFF: return "<=>";
    default: return NULL;
    }
}

static OpOverload *find_overload(const char *sym, int is_unary, int lhs_type, int rhs_type) {
    if (!sym || in_overload_exec) return NULL;
    for (size_t i = noverloads; i > 0; --i) {
        OpOverload *ov = &overloads[i - 1];
        if (ov->is_unary == is_unary && !strcmp(ov->op, sym) &&
            ov->lhs_type == lhs_type && (is_unary || ov->rhs_type == rhs_type))
            return ov;
    }
    return NULL;
}

static unsigned ov_temp_seq;

static Value exec_overload(Parser *p, OpOverload *ov, Value a, Value b, int depth) {
    if (!no_loop_limit && ++calls > 65536) return fail(p, "operator overload call budget exceeded");
    Parser body = {.level=p->level+1, .base=nbindings,
                   .visible=0, .function_limit=nfunctions};
    int saved_in_ov = in_overload_exec;
    in_overload_exec = 1;
    int aliased_lhs = 0, aliased_rhs = 0;
    if (a.kind >= TY_STRUCT_BASE) {
        const char *e = struct_alias_inst(ov->lhs_name, a.inst);
        if (e) { in_overload_exec = saved_in_ov; return fail(p, e); }
        aliased_lhs = 1;
    } else {
        store(&body, ov->lhs_name, a);
    }
    if (!ov->is_unary) {
        if (b.kind >= TY_STRUCT_BASE) {
            const char *e = struct_alias_inst(ov->rhs_name, b.inst);
            if (e) {
                if (aliased_lhs) struct_drop_inst(ov->lhs_name);
                in_overload_exec = saved_in_ov;
                return fail(p, e);
            }
            aliased_rhs = 1;
        } else {
            store(&body, ov->rhs_name, b);
        }
    }
    Value value = typed_val(0, ov->ret_type);
    int returned = 0;
    char local_insts[16][64];
    size_t nlocal = 0;
    for (size_t i = 0; i < ov->lines && !body.error; ++i) {
        const char *line = body_lines[ov->start + i];
        int is_ret = !strncmp(line, "xruti", 5) && (!line[5] || isspace((unsigned char)line[5]));
        if (is_ret) {
            body.cursor = line + 5;
            next(&body);
            int assignment;
            value = parse(&body, 1, 1, depth + 1, &assignment);
            if (!body.error) {
                if (ov->ret_type >= TY_STRUCT_BASE) {
                    if (value.kind != ov->ret_type || !value.inst[0]) {
                        body.error = "struct return type mismatch";
                    } else {
                        char tname[64];
                        snprintf(tname, sizeof tname, "__ov%u", ++ov_temp_seq);
                        const char *e = struct_alias_inst(tname, value.inst);
                        if (e) body.error = e;
                        else value = struct_val(ov->ret_type - TY_STRUCT_BASE, tname);
                    }
                } else {
                    double cast = 0;
                    const char *err = type_check_and_cast(ov->ret_type, value.n, value.boolean, &cast);
                    if (err) body.error = err;
                    else value = typed_val(cast, ov->ret_type);
                }
            }
            returned = 1;
            break;
        }
        if (struct_is_stmt(line)) {
            if (!strncmp(line, "cnino ", 6) && nlocal < 16) {
                const char *sp = line + strlen(line);
                while (sp > line && isspace((unsigned char)sp[-1])) --sp;
                const char *st = sp;
                while (st > line && !isspace((unsigned char)st[-1])) --st;
                size_t nl = (size_t)(sp - st);
                if (nl > 0 && nl < 64) {
                    memcpy(local_insts[nlocal], st, nl);
                    local_insts[nlocal][nl] = 0;
                    ++nlocal;
                }
            }
            const char *err = struct_stmt(line, body.level);
            if (err) body.error = err;
            continue;
        }
        body.cursor = line;
        next(&body);
        int assignment;
        parse(&body, 1, 1, depth + 1, &assignment);
    }
    for (size_t k = 0; k < nlocal; ++k) struct_drop_inst(local_insts[k]);
    if (aliased_rhs) struct_drop_inst(ov->rhs_name);
    if (aliased_lhs) struct_drop_inst(ov->lhs_name);
    in_overload_exec = saved_in_ov;
    nbindings = body.base;
    if (body.error) return fail(p, body.error);
    if (!returned) return fail(p, "operator overload exited without xruti");
    return value;
}

static void param_key(const char *raw, char *out, size_t cap) {
    const char *src = (raw[0] == '.' && !strchr(raw, ' ')) ? raw + 1 : raw;
    snprintf(out, cap, "%s", src);
}

static Value parse_array_ctor(Parser *p, int active, int depth) {
    /* Current token is 'cnino'. Expect: liste [pe] <type> [vasru <len>] */
    next(p);
    if (p->token.op != NAME || strcmp(p->name, "liste"))
        return fail(p, "expected 'liste' after 'cnino' in array constructor");
    next(p);
    if (p->token.op == NAME && !strcmp(p->name, "pe")) next(p);
    int ek = -1;
    if (p->token.op == DOTTED) ek = parse_any_type(p->dotted);
    else if (p->token.op == NAME) ek = type_parse(p->name);
    else if (p->token.op == TRUE_LIT && p->token.text && !strcmp(p->token.text, "jetnu")) ek = TY_BOOL;
    if (ek < 0 || ek == TY_VOID)
        return fail(p, "invalid element type in array constructor");
    next(p);
    size_t len = 0;
    if (p->token.op == NAME && !strcmp(p->name, "vasru")) {
        next(p);
        int assign_tmp;
        Value szv = parse(p, 1, active, depth + 1, &assign_tmp);
        if (p->error) return number(0);
        if (active) {
            if (szv.boolean || !isfinite(szv.n) || szv.n < 0 || szv.n > MAX_ARRAY_LEN || trunc(szv.n) != szv.n)
                return fail(p, "array length must be an integer 0..4096");
            len = (size_t)szv.n;
        }
    }
    if (!active) return number(0);
    char aname[64];
    if (!array_create_anon(ek, len, aname, sizeof aname))
        return fail(p, "failed to allocate array");
    Value v = {0};
    v.kind = TY_ARRAY_BASE + ek;
    snprintf(v.inst, sizeof v.inst, "%s", aname);
    return v;
}

static Value call_function(Parser *p, int active, int depth, int verbal) {
    char pkey[64];
    param_key(p->dotted, pkey, sizeof pkey);
    Binding *fb = find_name(p, pkey);
    Function *f = NULL;
    if (fb && fb->value.kind == TY_FUNC_BASE)
        f = find_function_exact(fb->value.inst, nfunctions);
    if (!f) f = find_function(p->dotted, p->function_limit);
    const Builtin *b = find_builtin(p->dotted);
    if (!f && !b) return fail(p,"undefined function");
    size_t arity = b ? b->arity : f->arity;
    next(p);
    Value args[MAX_ARGS];
    size_t n = 0;
    if (verbal) {
        if (p->token.op == NAME && !strcmp(p->name, "be")) {
            next(p);
            for (;;) {
                if (n >= arity) return fail(p,"too many function arguments");
                int nested;
                args[n++] = parse(p,1,active,depth+1,&nested);
                if (p->error || p->token.op != COMMA) break;
                next(p);
            }
        }
        if (p->token.op != NAME || strcmp(p->name, "fanmo"))
            return fail(p,"expected 'fanmo minde' (end call) after arguments");
        next(p);
        if (p->token.op != NAME || strcmp(p->name, "minde"))
            return fail(p,"expected 'fanmo minde' (end call) after arguments");
        if (n != arity) return fail(p,"too few function arguments");
        next(p);
    } else {
        if (p->token.op != OPEN) return fail(p,"expected '(' after function name");
        next(p);
        if (p->token.op != CLOSE) {
            for (;;) {
                if (n >= arity) return fail(p,"too many function arguments");
                int nested;
                args[n++] = parse(p,1,active,depth+1,&nested);
                if (p->error || p->token.op != COMMA) break;
                next(p);
            }
        }
        if (p->token.op != CLOSE) return fail(p,"expected ')' after arguments");
        if (n != arity) return fail(p,"too few function arguments");
        next(p);
    }
    if (!active || p->error) return number(0);
    if (b) return device_call(p,b->op,args,n);
    if (0 && !no_loop_limit && ++calls > 65536) return fail(p,"function call budget exceeded");
    Parser body = {.level=f->level+1, .base=nbindings,
                   .visible=f->visible, .function_limit=(size_t)(f-functions)+1};
    for (size_t i = 0; i < n; ++i) {
        if (f->param_types[i] == TY_FUNC_BASE) {
            if (args[i].kind != TY_FUNC_BASE) {
                nbindings = body.base;
                return fail(p, "expected a function argument");
            }
            Function *cb = find_function_exact(args[i].inst, nfunctions);
            if (!cb) { nbindings = body.base; return fail(p, "undefined callback function"); }
            if (f->param_arity[i] >= 0 && (int)cb->arity != f->param_arity[i]) {
                nbindings = body.base;
                return fail(p, "callback function arity mismatch");
            }
        } else if (f->param_types[i] >= 0 && f->param_types[i] < TY_STRUCT_BASE) {
            double cast = 0;
            const char *err = type_check_and_cast(f->param_types[i], args[i].n, args[i].boolean, &cast);
            if (err) { nbindings = body.base; return fail(p, err); }
            args[i] = typed_val(cast, f->param_types[i]);
        }
        store(&body,f->params[i],args[i]);
    }
    Value value = number(0);
    int returned = 0;
    for (size_t i = 0; i < f->lines && !body.error; ++i) {
        const char *line = body_lines[f->start+i];
        int is_ret = !strncmp(line, "xruti", 5) && (!line[5] || isspace((unsigned char)line[5]));
        if (!is_ret && !strncmp(line, "ro ", 3)) {
            /* For-each loop inside function body: ro <elem> vi <arr> gasnu ... fanmo ro */
            const char *vi = strstr(line, " vi ");
            const char *gn = strstr(line, " gasnu");
            if (vi && gn && vi < gn) {
                size_t elen = (size_t)(vi - (line + 3));
                char elem_raw[128], elem_k[64], arr_expr[256];
                if (elen >= sizeof elem_raw) { body.error = "loop element name too long"; break; }
                memcpy(elem_raw, line + 3, elen); elem_raw[elen] = 0;
                while (elen && isspace((unsigned char)elem_raw[elen - 1])) elem_raw[--elen] = 0;
                size_t alen = (size_t)(gn - (vi + 4));
                if (alen >= sizeof arr_expr) { body.error = "loop iterable expression too long"; break; }
                memcpy(arr_expr, vi + 4, alen); arr_expr[alen] = 0;
                body.cursor = elem_raw;
                next(&body);
                if (body.token.op == DOTTED) param_key(body.dotted, elem_k, sizeof elem_k);
                else if (body.token.op == NAME) snprintf(elem_k, sizeof elem_k, "%s", body.name);
                else { body.error = "expected element name in for-in loop"; break; }
                body.cursor = arr_expr;
                next(&body);
                int assign_tmp;
                Value av = parse(&body, 1, 1, depth + 1, &assign_tmp);
                if (body.error) break;
                if (av.kind < TY_ARRAY_BASE) { body.error = "for-in requires an array iterable"; break; }
                size_t start_j = i + 1;
                size_t end_j = start_j;
                int nest = 0;
                while (end_j < f->lines) {
                    const char *bl = body_lines[f->start + end_j];
                    if (!strncmp(bl, "ro ", 3)) ++nest;
                    else if (!strcmp(bl, "fanmo ro")) {
                        if (!nest) break;
                        --nest;
                    }
                    ++end_j;
                }
                if (end_j >= f->lines) { body.error = "missing fanmo ro in function body"; break; }
                size_t arr_n = array_get_len(av.inst);
                for (size_t idx = 0; idx < arr_n && !body.error; ++idx) {
                    double enumv = 0;
                    int ek = TY_F64;
                    array_get_elem_num(av.inst, idx, &enumv, &ek);
                    Value ev = typed_val(enumv, ek);
                    store(&body, elem_k, ev);
                    for (size_t j = start_j; j < end_j && !body.error; ++j) {
                        body.cursor = body_lines[f->start + j];
                        next(&body);
                        int assign2;
                        parse(&body, 1, 1, depth + 1, &assign2);
                    }
                }
                i = end_j;
                continue;
            }
        }
        if (is_ret) {
            if (f->ret_type == TY_VOID) {
                returned = 1;
                break;
            }
            const char *rexpr = line + 5;
            while (isspace((unsigned char)*rexpr)) ++rexpr;
            if (f->ret_type >= TY_ARRAY_BASE && !strncmp(rexpr, "cnino ", 6)) {
                body.cursor = rexpr;
                next(&body);
                value = parse_array_ctor(&body, 1, depth + 1);
                if (body.error) break;
                returned = 1;
                break;
            }
            body.cursor = rexpr;
            next(&body);
            int assignment;
            value = parse(&body,1,1,depth+1,&assignment);
            if (!body.error && f->ret_type == TY_PTR) {
                if (value.kind != TY_PTR) body.error = "expected pointer return value";
            } else if (!body.error && f->ret_type < TY_STRUCT_BASE) {
                double cast = 0;
                const char *err = type_check_and_cast(f->ret_type, value.n, value.boolean, &cast);
                if (err) body.error = err;
                else value = typed_val(cast, f->ret_type);
            }
            returned = 1;
            break;
        }
        body.cursor = line;
        next(&body);
        int assignment;
        parse(&body,1,1,depth+1,&assignment);
    }
    nbindings = body.base;
    if (body.error) return fail(p,body.error);
    if (f->ret_type != TY_VOID && !returned)
        return fail(p,"function exited without xruti return statement");
    return f->ret_type == TY_VOID ? typed_val(0, TY_VOID) : value;
}

static Value call_method(Parser *p, int active, int depth) {
    next(p);
    if (p->token.op != DOTTED) return fail(p, "expected a dotted method name after gasnu");
    char mname[128];
    strcpy(mname, p->dotted);
    next(p);
    Value args[MAX_ARGS];
    size_t n = 0;
    if (p->token.op == OPEN) {
        next(p);
        if (p->token.op != CLOSE) {
            for (;;) {
                if (n >= MAX_ARGS) return fail(p, "too many method arguments");
                int nested;
                args[n++] = parse(p, 1, active, depth + 1, &nested);
                if (p->error || p->token.op != COMMA) break;
                next(p);
            }
        }
        if (p->token.op != CLOSE) return fail(p, "expected ')' after method arguments");
        next(p);
    } else if (p->token.op == NAME && !strcmp(p->name, "be")) {
        next(p);
        for (;;) {
            if (n >= MAX_ARGS) return fail(p, "too many method arguments");
            int nested;
            args[n++] = parse(p, 1, active, depth + 1, &nested);
            if (p->error || p->token.op != COMMA) break;
            next(p);
        }
    } else if (!(p->token.op == NAME && !strcmp(p->name, "fi"))) {
        return fail(p, "expected '(', 'be', or 'fi' after method name");
    }
    if (p->token.op != NAME || strcmp(p->name, "fi"))
        return fail(p, "expected fi followed by receiver after method call");
    next(p);
    /* Static clean/gc method per struct type: gasnu .clean fi .StructType */
    if ((!strcmp(mname, ".clean") || !strcmp(mname, ".gc")) && p->token.op == DOTTED) {
        int did = struct_find_def_by_raw(p->dotted);
        if (did < 0) return fail(p, "undefined struct type for .clean/.gc");
        next(p);
        if (!active || p->error) return number(0);
        size_t swept = struct_clean_def(did) + jbo_gc_collect(TY_STRUCT_BASE + did);
        return typed_val((double)swept, TY_U64);
    }
    /* Built-in malloc equivalent connected to per-type memory table in global pool */
    if (!strcmp(mname, ".malloc") && p->token.op == DOTTED) {
        int did = struct_find_def_by_raw(p->dotted);
        if (did < 0) return fail(p, "undefined struct type for .malloc");
        next(p);
        if (!active || p->error) return number(0);
        size_t bytes = n >= 1 ? (size_t)args[0].n : 1;
        MemEntry *e = jbo_malloc(TY_STRUCT_BASE + did, bytes);
        if (!e) return fail(p, "out of memory in global memory pool");
        return typed_val((double)(uintptr_t)e->ptr, TY_U64);
    }
    /* Built-in recursive free equivalent: gasnu .free fi inst */
    if (!strcmp(mname, ".free") && p->token.op == NAME) {
        char fname[64];
        strcpy(fname, p->name);
        next(p);
        if (!active || p->error) return number(0);
        return typed_val((double)struct_free_inst(fname), TY_U64);
    }
    /* Per-type memory table live count: gasnu .pool_live fi .StructType */
    if (!strcmp(mname, ".pool_live") && p->token.op == DOTTED) {
        int did = struct_find_def_by_raw(p->dotted);
        if (did < 0) return fail(p, "undefined struct type for .pool_live");
        next(p);
        if (!active || p->error) return number(0);
        return typed_val((double)struct_type_live(did), TY_U64);
    }
    /* Refcount inspection method: gasnu .refcount fi inst */
    if (!strcmp(mname, ".refcount") && p->token.op == NAME) {
        char rname[64];
        strcpy(rname, p->name);
        next(p);
        if (!active || p->error) return number(0);
        return typed_val((double)struct_get_refcount(rname), TY_U64);
    }
    /* Real C pointer address inspection: gasnu .addr fi inst */
    if (!strcmp(mname, ".addr") && p->token.op == NAME) {
        char rname[64];
        strcpy(rname, p->name);
        next(p);
        if (!active || p->error) return number(0);
        return typed_val((double)struct_get_ptr(rname), TY_U64);
    }
    /* Built-in sized arena methods on cnino liste arrays: gasnu .grow(4) fi arr */
    if (p->token.op == NAME && array_exists(p->name) && struct_inst_def(p->name) < 0) {
        char aname[64];
        strcpy(aname, p->name);
        next(p);
        if (!active || p->error) return number(0);
        double dargs[MAX_ARGS];
        for (size_t i = 0; i < n; ++i) dargs[i] = args[i].n;
        double out_num = 0;
        int out_kind = TY_U64;
        const char *err = array_sized_method(aname, mname, dargs, n, &out_num, &out_kind);
        if (err) return fail(p, err);
        return typed_val(out_num, out_kind);
    }
    int nested;
    Value recv = parse(p, 14, active, depth + 1, &nested);
    if (!active || p->error) return number(0);
    if (recv.kind >= TY_ARRAY_BASE) {
        if (!strcmp(mname, ".extend")) {
            if (n != 1 || args[0].kind < TY_ARRAY_BASE)
                return fail(p, ".extend() expects 1 array argument");
            size_t new_len = 0;
            const char *err = array_extend(recv.inst, args[0].inst, &new_len);
            if (err) return fail(p, err);
            return typed_val((double)new_len, TY_U64);
        }
        double dargs[MAX_ARGS];
        for (size_t i = 0; i < n; ++i) dargs[i] = args[i].n;
        double out_num = 0;
        int out_kind = TY_U64;
        const char *err = array_sized_method(recv.inst, mname, dargs, n, &out_num, &out_kind);
        if (err) return fail(p, err);
        return typed_val(out_num, out_kind);
    }
    Function *f = find_method(mname, recv.kind, nfunctions, 0);
    if (!f && recv.kind == TY_STRUCT_BASE + struct_lerfu_def_id()) {
        double dargs[MAX_ARGS];
        for (size_t i = 0; i < n; ++i) dargs[i] = args[i].n;
        double out_num = 0;
        int out_kind = TY_U64;
        const char *err = struct_lerfu_method(recv.inst, mname, dargs, n, &out_num, &out_kind);
        if (err) return fail(p, err);
        return typed_val(out_num, out_kind);
    }
    if (!f) return fail(p, "undefined method for receiver type");
    if (n != f->arity) return fail(p, "method argument count mismatch");
    if (0 && !no_loop_limit && ++calls > 65536) return fail(p, "function call budget exceeded");

    int aliased_sevzi = 0;
    if (recv.kind >= TY_STRUCT_BASE) {
        const char *e = struct_bind_alias("sevzi", recv.inst);
        if (e) return fail(p, e);
        aliased_sevzi = 1;
    }

    Parser body = {.level=f->level+1, .base=nbindings,
                   .visible=f->visible, .function_limit=nfunctions};
    if (!aliased_sevzi) store(&body, "sevzi", recv);
    for (size_t i = 0; i < n; ++i) store(&body, f->params[i], args[i]);

    char local_insts[16][64];
    size_t nlocal = 0;
    Value value = number(0);
    int returned = 0;
    for (size_t i = 0; i < f->lines && !body.error; ++i) {
        const char *line = body_lines[f->start + i];
        int is_ret = !strncmp(line, "xruti", 5) && (!line[5] || isspace((unsigned char)line[5]));
        if (is_ret) {
            if (f->ret_type == TY_VOID) {
                returned = 1;
                break;
            }
            body.cursor = line + 5;
            next(&body);
            int assignment;
            value = parse(&body, 1, 1, depth + 1, &assignment);
            if (!body.error) {
                if (f->ret_type == TY_PTR || f->ret_type >= TY_STRUCT_BASE) {
                    if (value.kind != f->ret_type)
                        body.error = "method return type mismatch";
                } else {
                    double cast = 0;
                    const char *err = type_check_and_cast(f->ret_type, value.n, value.boolean, &cast);
                    if (err) body.error = err;
                    else value = typed_val(cast, f->ret_type);
                }
            }
            returned = 1;
            break;
        }
        if (struct_is_stmt(line)) {
            if (!strncmp(line, "cnino ", 6) && nlocal < 16) {
                const char *sp = line + strlen(line);
                while (sp > line && isspace((unsigned char)sp[-1])) --sp;
                const char *st = sp;
                while (st > line && !isspace((unsigned char)st[-1])) --st;
                size_t len = (size_t)(sp - st);
                if (len && len < 64) {
                    memcpy(local_insts[nlocal], st, len);
                    local_insts[nlocal][len] = 0;
                    ++nlocal;
                }
            }
            const char *err = struct_stmt(line, body.level);
            if (err) body.error = err;
            continue;
        }
        body.cursor = line;
        next(&body);
        int assignment;
        parse(&body, 1, 1, depth + 1, &assignment);
    }

    for (size_t k = 0; k < nlocal; ++k) struct_drop_inst(local_insts[k]);
    if (aliased_sevzi) struct_unbind_alias("sevzi");
    nbindings = body.base;
    if (body.error) return fail(p, body.error);
    if (f->ret_type != TY_VOID && !returned)
        return fail(p, "method exited without xruti return statement");
    return f->ret_type == TY_VOID ? typed_val(0, TY_VOID) : value;
}

static int parse_ret_type(const char *w) {
    if (!strcmp(w, "ptr")) return TY_PTR;
    return type_parse(w);
}

static int parse_any_type(const char *w) {
    if (w[0] == '.') {
        int did = struct_find_def_by_raw(w);
        return did < 0 ? -1 : TY_STRUCT_BASE + did;
    }
    return type_parse(w);
}

static size_t read_type_tok(const char *s, char *out, size_t cap) {
    size_t i = 0;
    if (s[i] == '.') {
        while (s[i] && s[i] != ')' && !isspace((unsigned char)s[i])) {
            if (i + 1 >= cap) return 0;
            out[i] = s[i]; ++i;
        }
        while (s[i] && isspace((unsigned char)s[i])) {
            size_t j = i;
            while (isspace((unsigned char)s[j])) ++j;
            if (s[j] != '.') break;
            if (i + 1 >= cap) return 0;
            out[i++] = ' ';
            i = j;
            while (s[i] && s[i] != ')' && !isspace((unsigned char)s[i])) {
                if (i + 1 >= cap) return 0;
                out[i] = s[i]; ++i;
            }
        }
        out[i] = 0;
        return i;
    }
    while (word_char((unsigned char)s[i])) {
        if (i + 1 >= cap) return 0;
        out[i] = s[i]; ++i;
    }
    out[i] = 0;
    return i;
}

static const char *define_overload(const char *cursor) {
    /* Syntax:
       Binary: pamei (lhs: <type>) <op> (rhs: <type>) <ret_type> gasnu
       Unary:  pamei <op> (lhs: <type>) <ret_type> gasnu */
    if (noverloads == MAX_OVERLOADS) return "too many operator overloads";
    const char *s = cursor;
    while (isspace((unsigned char)*s)) ++s;
    OpOverload *ov = &overloads[noverloads];
    memset(ov, 0, sizeof *ov);
    if (*s == '(') {
        ov->is_unary = 0;
        ++s;
        while (isspace((unsigned char)*s)) ++s;
        size_t nl = 0;
        while (word_char((unsigned char)s[nl])) ++nl;
        if (!nl || nl >= 64) return "expected parameter name in pamei header";
        memcpy(ov->lhs_name, s, nl); ov->lhs_name[nl] = 0; s += nl;
        while (isspace((unsigned char)*s)) ++s;
        if (*s != ':') return "expected ':' after parameter name in pamei header";
        ++s; while (isspace((unsigned char)*s)) ++s;
        char tbuf[128];
        size_t tl = read_type_tok(s, tbuf, sizeof tbuf);
        if (!tl) return "expected lhs type in pamei header";
        s += tl;
        ov->lhs_type = parse_any_type(tbuf);
        if (ov->lhs_type < 0) return "unknown lhs type in pamei header";
        while (isspace((unsigned char)*s)) ++s;
        if (*s != ')') return "expected ')' after lhs parameter in pamei header";
        ++s; while (isspace((unsigned char)*s)) ++s;
        size_t ol = 0;
        while (s[ol] && !isspace((unsigned char)s[ol]) && s[ol] != '(') ++ol;
        if (!ol || ol >= sizeof ov->op) return "expected operator symbol in pamei header";
        memcpy(ov->op, s, ol); ov->op[ol] = 0; s += ol;
        while (isspace((unsigned char)*s)) ++s;
        if (*s != '(') return "expected '(' for rhs parameter in pamei header";
        ++s; while (isspace((unsigned char)*s)) ++s;
        nl = 0;
        while (word_char((unsigned char)s[nl])) ++nl;
        if (!nl || nl >= 64) return "expected rhs parameter name in pamei header";
        memcpy(ov->rhs_name, s, nl); ov->rhs_name[nl] = 0; s += nl;
        while (isspace((unsigned char)*s)) ++s;
        if (*s != ':') return "expected ':' after rhs parameter name in pamei header";
        ++s; while (isspace((unsigned char)*s)) ++s;
        tl = read_type_tok(s, tbuf, sizeof tbuf);
        if (!tl) return "expected rhs type in pamei header";
        s += tl;
        ov->rhs_type = parse_any_type(tbuf);
        if (ov->rhs_type < 0) return "unknown rhs type in pamei header";
        while (isspace((unsigned char)*s)) ++s;
        if (*s != ')') return "expected ')' after rhs parameter in pamei header";
        ++s;
    } else {
        ov->is_unary = 1;
        size_t ol = 0;
        while (s[ol] && !isspace((unsigned char)s[ol]) && s[ol] != '(') ++ol;
        if (!ol || ol >= sizeof ov->op) return "expected operator symbol in pamei header";
        memcpy(ov->op, s, ol); ov->op[ol] = 0; s += ol;
        while (isspace((unsigned char)*s)) ++s;
        if (*s != '(') return "expected '(' for operand in pamei header";
        ++s; while (isspace((unsigned char)*s)) ++s;
        size_t nl = 0;
        while (word_char((unsigned char)s[nl])) ++nl;
        if (!nl || nl >= 64) return "expected operand name in pamei header";
        memcpy(ov->lhs_name, s, nl); ov->lhs_name[nl] = 0; s += nl;
        while (isspace((unsigned char)*s)) ++s;
        if (*s != ':') return "expected ':' after operand name in pamei header";
        ++s; while (isspace((unsigned char)*s)) ++s;
        char tbuf[128];
        size_t tl = read_type_tok(s, tbuf, sizeof tbuf);
        if (!tl) return "expected operand type in pamei header";
        s += tl;
        ov->lhs_type = parse_any_type(tbuf);
        if (ov->lhs_type < 0) return "unknown operand type in pamei header";
        while (isspace((unsigned char)*s)) ++s;
        if (*s != ')') return "expected ')' after operand in pamei header";
        ++s;
    }
    while (isspace((unsigned char)*s)) ++s;
    char tbuf[128];
    size_t tl = read_type_tok(s, tbuf, sizeof tbuf);
    if (!tl) return "expected return type before gasnu in pamei header";
    s += tl;
    ov->ret_type = parse_any_type(tbuf);
    if (ov->ret_type < 0 || ov->ret_type == TY_VOID) return "invalid return type in pamei header";
    while (isspace((unsigned char)*s)) ++s;
    if (strcmp(s, "gasnu")) return "expected gasnu at end of pamei header";
    ov->start = nlines;
    ov->lines = 0;
    ov->has_return = 0;
    pending_op = ov;
    ++noverloads;
    return NULL;
}

static const char *parse_param_type(Parser *p, Function *f) {
    if (p->token.op == NAME && !strcmp(p->name, "fancu")) {
        next(p);
        int cb_arity = 0;
        if (p->token.op == OPEN) {
            next(p);
            if (p->token.op != CLOSE) {
                for (;;) {
                    if (p->token.op != DOTTED && p->token.op != NAME)
                        return "expected parameter name in function type";
                    next(p);
                    if (p->token.op == NAME && !strcmp(p->name, "du")) {
                        next(p);
                        if (p->token.op == NAME && !strcmp(p->name, "liste")) {
                            next(p);
                            if (p->token.op == NAME && !strcmp(p->name, "pe")) next(p);
                        }
                        if (p->token.op == DOTTED || p->token.op == NAME || p->token.op == TRUE_LIT) next(p);
                    }
                    ++cb_arity;
                    if (p->token.op != COMMA) break;
                    next(p);
                }
            }
            if (p->token.op != CLOSE) return "expected ')' in function type";
            next(p);
        } else if (p->token.op == NAME && !strcmp(p->name, "sepi")) {
            next(p);
            if (!(p->token.op == NAME && (!strcmp(p->name, "jalge") || !strcmp(p->name, "pe") || !strcmp(p->name, "noda") || !strcmp(p->name, "gasnu")))) {
                for (;;) {
                    if (p->token.op != DOTTED && p->token.op != NAME)
                        return "expected parameter name in function type";
                    next(p);
                    if (p->token.op == NAME && !strcmp(p->name, "du")) {
                        next(p);
                        if (p->token.op == NAME && !strcmp(p->name, "liste")) {
                            next(p);
                            if (p->token.op == NAME && !strcmp(p->name, "pe")) next(p);
                        }
                        if (p->token.op == DOTTED || p->token.op == NAME || p->token.op == TRUE_LIT) next(p);
                    }
                    ++cb_arity;
                    if (p->token.op == NAME && (!strcmp(p->name, "e") || !strcmp(p->name, "je"))) {
                        next(p);
                        continue;
                    }
                    if (p->token.op == BOTH) {
                        next(p);
                        continue;
                    }
                    break;
                }
            }
        } else {
            return "expected '(' or sepi/expects after fancu in parameter type";
        }
        if (p->token.op == NAME && !strcmp(p->name, "jalge")) next(p);
        if (p->token.op == NAME && !strcmp(p->name, "liste")) {
            next(p);
            if (p->token.op == NAME && !strcmp(p->name, "pe")) next(p);
        }
        if (p->token.op == DOTTED || p->token.op == NAME || p->token.op == TRUE_LIT) next(p);
        f->param_types[f->arity] = TY_FUNC_BASE;
        f->param_arity[f->arity] = cb_arity;
        return NULL;
    }
    if (p->token.op == NAME && !strcmp(p->name, "liste")) {
        next(p);
        if (p->token.op == NAME && !strcmp(p->name, "pe")) next(p);
        int ek = -1;
        if (p->token.op == DOTTED) ek = parse_any_type(p->dotted);
        else if (p->token.op == NAME) ek = type_parse(p->name);
        else if (p->token.op == TRUE_LIT && p->token.text && !strcmp(p->token.text, "jetnu")) ek = TY_BOOL;
        if (ek < 0 || ek == TY_VOID) return "invalid array parameter element type";
        f->param_types[f->arity] = TY_ARRAY_BASE + ek;
        next(p);
        return NULL;
    }
    int pt = -1;
    if (p->token.op == DOTTED) pt = parse_any_type(p->dotted);
    else if (p->token.op == NAME) pt = type_parse(p->name);
    else if (p->token.op == TRUE_LIT && p->token.text && !strcmp(p->token.text, "jetnu")) pt = TY_BOOL;
    if (pt < 0 || pt == TY_VOID) return "invalid parameter type after du/is";
    f->param_types[f->arity] = pt;
    next(p);
    return NULL;
}

static const char *define_function(Parser *p) {
    char raw_name[256];
    if (p->token.op == DOTTED) {
        strcpy(raw_name, p->dotted);
    } else if (p->token.op == NAME) {
        snprintf(raw_name, sizeof raw_name, ".%s", p->name);
    } else {
        return "expected a function name after fancu";
    }
    if (find_builtin(raw_name)) return "reserved hardware built-in";
    if (nfunctions == MAX_FUNCTIONS) return "too many function definitions";
    Function *f = &functions[nfunctions];
    f->arity = 0;
    f->visible = nbindings;
    f->level = p->level;
    f->owner_type = -1;
    strcpy(f->name, raw_name);
    next(p);
    if (p->token.op == OPEN) {
        next(p);
        if (p->token.op != CLOSE) {
            for (;;) {
                if (f->arity == MAX_ARGS) return "too many parameters";
                char pname[64];
                if (p->token.op == DOTTED) param_key(p->dotted, pname, sizeof pname);
                else if (p->token.op == NAME) strcpy(pname, p->name);
                else return "expected a parameter name";
                for (size_t i = 0; i < f->arity; ++i)
                    if (!strcmp(f->params[i], pname)) return "duplicate parameter";
                strcpy(f->params[f->arity], pname);
                f->param_types[f->arity] = -1;
                f->param_arity[f->arity] = -1;
                next(p);
                if (p->token.op == NAME && !strcmp(p->name, "du")) {
                    next(p);
                    const char *terr = parse_param_type(p, f);
                    if (terr) return terr;
                }
                ++f->arity;
                if (p->token.op != COMMA) break;
                next(p);
            }
        }
        if (p->token.op != CLOSE) return "expected ')' after parameters";
        next(p);
    } else if (p->token.op == NAME && !strcmp(p->name, "sepi")) {
        /* Word-form parameter list: sepi <p1> [du <t1>] e|je <p2> [du <t2>] ... */
        next(p);
        if (!(p->token.op == NAME && (!strcmp(p->name, "jalge") || !strcmp(p->name, "pe") || !strcmp(p->name, "noda") || !strcmp(p->name, "gasnu")))) {
            for (;;) {
                if (f->arity == MAX_ARGS) return "too many parameters";
                char pname[64];
                if (p->token.op == DOTTED) param_key(p->dotted, pname, sizeof pname);
                else if (p->token.op == NAME) strcpy(pname, p->name);
                else return "expected a parameter name after sepi/expects";
                for (size_t i = 0; i < f->arity; ++i)
                    if (!strcmp(f->params[i], pname)) return "duplicate parameter";
                strcpy(f->params[f->arity], pname);
                f->param_types[f->arity] = -1;
                f->param_arity[f->arity] = -1;
                next(p);
                if (p->token.op == NAME && !strcmp(p->name, "du")) {
                    next(p);
                    const char *terr = parse_param_type(p, f);
                    if (terr) return terr;
                }
                ++f->arity;
                if (p->token.op == NAME && (!strcmp(p->name, "e") || !strcmp(p->name, "je"))) {
                    next(p);
                    continue;
                }
                if (p->token.op == BOTH) {
                    next(p);
                    continue;
                }
                break;
            }
        }
    } else {
        return "expected '(' or sepi/expects before parameters";
    }
    if (p->token.op == NAME && !strcmp(p->name, "jalge")) next(p);
    if (p->token.op == NAME && !strcmp(p->name, "pe")) {
        next(p);
        int otype = -1;
        if (p->token.op == DOTTED) {
            int did = struct_find_def_by_raw(p->dotted);
            if (did < 0) return "undefined struct type after pe";
            otype = TY_STRUCT_BASE + did;
        } else if (p->token.op == NAME) {
            otype = type_parse(p->name);
        } else if (p->token.op == TRUE_LIT && p->token.text && !strcmp(p->token.text, "jetnu")) {
            otype = TY_BOOL;
        }
        if (otype < 0 || otype == TY_VOID)
            return "expected valid receiver type after pe";
        f->owner_type = otype;
        Function *prior_m = find_method_exact(f->name, otype, nfunctions);
        if (prior_m && prior_m->level == p->level)
            return "method already defined for this type in this scope";
        next(p);
    } else {
        char qname[256];
        if (!package_qualify(f->name, qname, sizeof qname))
            return "qualified function name too long";
        strcpy(f->name, qname);
        Function *prior = find_function_exact(f->name, nfunctions);
        if (prior && prior->level == p->level) return "function already defined in this scope";
    }
    if (p->token.op == CLOSE) return "expected return type (i8..i64, u8..u64, f32, f64, namcu, jetnu, lerfu or noda) before gasnu";
    int rtype = -1;
    if (p->token.op == NAME && !strcmp(p->name, "liste")) {
        next(p);
        if (p->token.op == NAME && !strcmp(p->name, "pe")) next(p);
        int ek = -1;
        if (p->token.op == DOTTED) ek = parse_any_type(p->dotted);
        else if (p->token.op == NAME) ek = type_parse(p->name);
        else if (p->token.op == TRUE_LIT && p->token.text && !strcmp(p->token.text, "jetnu")) ek = TY_BOOL;
        if (ek < 0 || ek == TY_VOID)
            return "invalid element type in array return type";
        rtype = TY_ARRAY_BASE + ek;
    } else if (p->token.op == DOTTED) rtype = parse_any_type(p->dotted);
    else if (p->token.op == NAME) rtype = parse_ret_type(p->name);
    else if (p->token.op == TRUE_LIT && p->token.text && !strcmp(p->token.text, "jetnu")) rtype = TY_BOOL;
    if (rtype < 0)
        return "expected return type (i8..i64, u8..u64, f32, f64, namcu, jetnu, lerfu or noda) before gasnu";
    f->ret_type = rtype;
    f->has_return = 0;
    next(p);
    if (p->token.op != NAME || strcmp(p->name,"gasnu"))
        return "expected gasnu after return type";
    next(p);
    if (p->error || p->token.op != END) return "gasnu must end the header";
    f->start = nlines;
    f->lines = 0;
    pending = f;
    ++nfunctions;
    return NULL;
}

const char *function_line(const char *line) {
    if (!strcmp(line,"fanmo pamei")) {
        if (!pending_op) return "unmatched fanmo pamei";
        if (!pending_op->has_return) return "operator overload requires an xruti return statement";
        pending_op = NULL;
        return NULL;
    }
    if (!strcmp(line,"fanmo fancu")) {
        if (!pending) return "unmatched fanmo fancu";
        if (pending->ret_type != TY_VOID && !pending->has_return)
            return "function with return type requires an xruti return statement";
        pending = NULL;
        return NULL;
    }
    if (nlines == MAX_CODE) return "too many function/overload body lines";
    int is_ret = !strncmp(line, "xruti", 5) && (!line[5] || isspace((unsigned char)line[5]));
    if (pending_op) {
        if (is_ret) {
            const char *expr = line + 5;
            while (isspace((unsigned char)*expr)) ++expr;
            if (!*expr) return "expected return expression after xruti";
            pending_op->has_return = 1;
        }
        strcpy(body_lines[nlines++], line);
        ++pending_op->lines;
        return NULL;
    }
    int has_cb_param = 0;
    if (pending) {
        for (size_t i = 0; i < pending->arity; ++i)
            if (pending->param_types[i] == TY_FUNC_BASE) { has_cb_param = 1; break; }
    }
    if (pending && (has_cb_param || pending->owner_type >= 0 || pending->ret_type >= TY_ARRAY_BASE || !strncmp(line, "ro ", 3) || !strcmp(line, "fanmo ro") || strstr(line, " du ") || !strncmp(line, "gasnu ", 6))) {
        if (is_ret) {
            const char *expr = line + 5;
            while (isspace((unsigned char)*expr)) ++expr;
            if (pending->ret_type == TY_VOID) {
                if (*expr && strcmp(expr, "noda")) return "noda method cannot return a value";
            } else {
                if (!*expr) return "expected return expression after xruti";
                pending->has_return = 1;
            }
        }
        strcpy(body_lines[nlines++], line);
        ++pending->lines;
        return NULL;
    }
    if (is_ret) {
        const char *expr = line + 5;
        while (isspace((unsigned char)*expr)) ++expr;
        if (pending->ret_type == TY_VOID) {
            if (*expr && strcmp(expr, "noda")) return "noda function cannot return a value";
        } else {
            if (!*expr) return "expected return expression after xruti";
            if (pending->ret_type >= TY_ARRAY_BASE && !strncmp(expr, "cnino ", 6)) {
                pending->has_return = 1;
            } else {
                Parser p = {.cursor=expr,.function_limit=nfunctions};
                next(&p);
                int assignment;
                parse(&p,1,0,1,&assignment);
                if (p.error) return p.error;
                if (p.token.op != END) return "unexpected text after xruti expression";
                pending->has_return = 1;
            }
        }
        strcpy(body_lines[nlines++],line);
        ++pending->lines;
        return NULL;
    }
    if (!is_ret && !strncmp(line, "cusku", 5) && (!line[5] || isspace((unsigned char)line[5]))) {
        const char *q = line + 5;
        while (isspace((unsigned char)*q)) ++q;
        size_t ql = strlen(q);
        if (ql >= 2 && q[0] == '"' && q[ql - 1] == '"') {
            if (!reserve_instruction()) return "instruction storage exhausted";
            ffi_unescape_str(q + 1, ql - 2, messages[count], sizeof messages[0]);
            code[count++] = (Instruction){PRINT, 0, 0, 0};
            strcpy(body_lines[nlines++], line);
            ++pending->lines;
            return NULL;
        }
        if (struct_is_lerfu(q)) {
            if (!reserve_instruction()) return "instruction storage exhausted";
            if (!struct_get_lerfu_str(q, messages[count], sizeof messages[0]))
                return "failed to read .lerfu string";
            code[count++] = (Instruction){PRINT, 0, 0, 0};
            strcpy(body_lines[nlines++], line);
            ++pending->lines;
            return NULL;
        }
        return "cusku/print requires a quoted string (\"...\") or a .lerfu string variable";
    }
    Parser p = {.cursor=line,.function_limit=nfunctions};
    next(&p);
    int assignment;
    parse(&p,1,0,1,&assignment);
    if (p.error) return p.error;
    if (p.token.op != END) return "unexpected text in function body";
    strcpy(body_lines[nlines++],line);
    ++pending->lines;
    return NULL;
}

static int is_ffi_helper(const char *name) {
    return !strcmp(name, "ffi_load_file") || !strcmp(name, "ffi_save_file") ||
           !strcmp(name, "ffi_alloc") || !strcmp(name, "ffi_free") ||
           !strcmp(name, "ffi_write_str") || !strcmp(name, "ffi_write_ptr") ||
           !strcmp(name, "ffi_read_ptr") ||
           !strcmp(name, "ffi_read_u8") || !strcmp(name, "ffi_write_u8") ||
           !strcmp(name, "ffi_write_i32") || !strcmp(name, "ffi_read_i32") ||
           !strcmp(name, "ffi_write_f32") || !strcmp(name, "ffi_read_f32") ||
           !strcmp(name, "ffi_write_f64") || !strcmp(name, "ffi_read_f64");
}

static Value jbo_to_parser_val(const JboValue *jv) {
    switch (jv->kind) {
    case JBO_VAL_VOID: return typed_val(0, TY_VOID);
    case JBO_VAL_I8:   return typed_val((double)jv->as.i8, TY_I8);
    case JBO_VAL_I16:  return typed_val((double)jv->as.i16, TY_I16);
    case JBO_VAL_I32:  return typed_val((double)jv->as.i32, TY_I32);
    case JBO_VAL_I64:  return typed_val((double)jv->as.i64, TY_I64);
    case JBO_VAL_U8:   return typed_val((double)jv->as.u8, TY_U8);
    case JBO_VAL_U16:  return typed_val((double)jv->as.u16, TY_U16);
    case JBO_VAL_U32:  return typed_val((double)jv->as.u32, TY_U32);
    case JBO_VAL_U64:  return typed_val((double)jv->as.u64, TY_U64);
    case JBO_VAL_F32:  return typed_val((double)jv->as.f32, TY_F32);
    case JBO_VAL_F64:  return typed_val(jv->as.f64, TY_F64);
    case JBO_VAL_BOOL: return boolean(jv->as.b);
    case JBO_VAL_STR:  return str_val(jv->as.str, 1);
    case JBO_VAL_PTR: {
        return ptr_val(jv->as.ptr);
    }
    default: return typed_val(0, TY_VOID);
    }
}

static JboValue parser_to_jbo_val(const Value *v) {
    if (v->kind == TY_PTR)  return jbo_val_c_ptr(v->ptr);
    if (v->kind == TY_STR || (v->kind >= TY_STRUCT_BASE && v->str))
        return jbo_val_str(v->str);
    if (v->kind == TY_BOOL) return jbo_val_bool(v->n != 0);
    return jbo_val_f64(v->n);
}

static Value call_ffi_or_helper(Parser *p, const char *fname, int active, int depth) {
    Value args[MAX_ARGS];
    size_t n = 0;
    next(p); /* consume '(' */
    if (p->token.op != CLOSE) {
        for (;;) {
            if (n >= MAX_ARGS) return fail(p, "too many FFI arguments");
            int nested;
            args[n++] = parse(p, 1, active, depth + 1, &nested);
            if (p->error || p->token.op != COMMA) break;
            next(p);
        }
    }
    if (p->token.op != CLOSE) return fail(p, "expected ')' after FFI arguments");
    next(p);
    if (!active || p->error) return number(0);

    if (!strcmp(fname, "ffi_load_file")) {
        if (n != 2 || args[0].kind != TY_STR || !args[0].str ||
            args[1].kind != TY_PTR || !args[1].ptr)
            return fail(p, "ffi_load_file expects (path, i32 size buffer)");
        ffi_write_i32(args[1].ptr, 0, 0);
        FILE *file = fopen(args[0].str, "rb");
        if (!file) return ptr_val(NULL);
        long size = fseek(file, 0, SEEK_END) ? -1 : ftell(file);
        unsigned char *data = NULL;
        if (size >= 0 && size <= INT32_MAX && !fseek(file, 0, SEEK_SET)) {
            data = ffi_alloc_buffer((size_t)size + 1);
            if (data && fread(data, 1, (size_t)size, file) != (size_t)size) {
                ffi_free_buffer(data);
                data = NULL;
            }
        }
        fclose(file);
        if (data) ffi_write_i32(args[1].ptr, 0, (int32_t)size);
        return ptr_val(data);
    }
    if (!strcmp(fname, "ffi_save_file")) {
        if (n != 3 || args[0].kind != TY_STR || !args[0].str ||
            args[1].kind != TY_PTR || !args[1].ptr || !type_is_numeric(args[2].kind) ||
            !(args[2].n >= 0 && args[2].n <= INT32_MAX) || floor(args[2].n) != args[2].n)
            return fail(p, "ffi_save_file expects (path, buffer, byte count)");
        FILE *file = fopen(args[0].str, "wb");
        if (!file) return typed_val(0, TY_I32);
        size_t size = (size_t)args[2].n;
        int ok = fwrite(args[1].ptr, 1, size, file) == size;
        return typed_val(fclose(file) == 0 && ok, TY_I32);
    }
    if (!strcmp(fname, "ffi_alloc")) {
        if (n != 1) return fail(p, "ffi_alloc expects 1 argument (byte size)");
        if (args[0].n < 0) return fail(p, "ffi_alloc size must be non-negative");
        void *buf = ffi_alloc_buffer((size_t)args[0].n);
        if (!buf) return fail(p, "ffi_alloc out of memory");
        return ptr_val(buf);
    }
    if (!strcmp(fname, "ffi_free")) {
        if (n != 1 || args[0].kind != TY_PTR) return fail(p, "ffi_free expects 1 pointer argument");
        ffi_free_buffer(args[0].ptr);
        return typed_val(0, TY_VOID);
    }
    if (!strcmp(fname, "ffi_read_u8") || !strcmp(fname, "ffi_write_u8")) {
        int read = !strcmp(fname, "ffi_read_u8");
        if (n != (read ? 2u : 3u) || args[0].kind != TY_PTR || !args[0].ptr ||
            !type_is_numeric(args[1].kind) || !(args[1].n >= 0 && args[1].n < (double)SIZE_MAX) ||
            floor(args[1].n) != args[1].n)
            return fail(p, "expected buffer and non-negative integer byte offset");
        unsigned char *byte = (unsigned char *)args[0].ptr + (size_t)args[1].n;
        if (read) return typed_val(*byte, TY_U8);
        if (!type_is_numeric(args[2].kind) || !(args[2].n >= 0 && args[2].n <= 255) ||
            floor(args[2].n) != args[2].n) return fail(p, "expected integer byte value");
        *byte = (unsigned char)args[2].n;
        return typed_val(1, TY_I32);
    }
    if (!strcmp(fname, "ffi_write_str") || !strcmp(fname, "ffi_write_ptr") ||
        !strcmp(fname, "ffi_read_ptr")) {
        int read = !strcmp(fname, "ffi_read_ptr");
        if (n != (read ? 2u : 3u) || args[0].kind != TY_PTR ||
            !type_is_numeric(args[1].kind) || !(args[1].n >= 0 && args[1].n < (double)SIZE_MAX) ||
            args[1].n != floor(args[1].n))
            return fail(p, "expected buffer and non-negative integer byte offset");
        size_t offset = (size_t)args[1].n;
        if (read) {
            void *out;
            if (!ffi_read_ptr(args[0].ptr, offset, &out))
                return fail(p, "ffi_read_ptr failed (null buffer)");
            JboValue value = jbo_val_c_ptr(out);
            return jbo_to_parser_val(&value);
        }
        if (!strcmp(fname, "ffi_write_ptr")) {
            if (args[2].kind != TY_PTR) return fail(p, "ffi_write_ptr expects a pointer");
            return typed_val(ffi_write_ptr(args[0].ptr, offset, args[2].ptr), TY_I32);
        }
        if (args[2].kind != TY_STR && !(args[2].kind >= TY_STRUCT_BASE && args[2].str))
            return fail(p, "ffi_write_str expects a string");
        const char *s = args[2].str;
        if (s) s = ffi_pin_str(s, strlen(s));
        return typed_val(ffi_write_str(args[0].ptr, offset, s), TY_I32);
    }
    if (!strcmp(fname, "ffi_write_i32")) {
        if (n != 3 || args[0].kind != TY_PTR) return fail(p, "ffi_write_i32 expects (ptr, byte_offset, val)");
        if (!ffi_write_i32(args[0].ptr, (size_t)args[1].n, (int32_t)args[2].n))
            return fail(p, "ffi_write_i32 failed (null buffer)");
        return typed_val(0, TY_VOID);
    }
    if (!strcmp(fname, "ffi_read_i32")) {
        if (n != 2 || args[0].kind != TY_PTR) return fail(p, "ffi_read_i32 expects (ptr, byte_offset)");
        int32_t out = 0;
        if (!ffi_read_i32(args[0].ptr, (size_t)args[1].n, &out))
            return fail(p, "ffi_read_i32 failed (null buffer)");
        return typed_val((double)out, TY_I32);
    }
    if (!strcmp(fname, "ffi_write_f32")) {
        if (n != 3 || args[0].kind != TY_PTR) return fail(p, "ffi_write_f32 expects (ptr, byte_offset, val)");
        if (!ffi_write_f32(args[0].ptr, (size_t)args[1].n, (float)args[2].n))
            return fail(p, "ffi_write_f32 failed (null buffer)");
        return typed_val(0, TY_VOID);
    }
    if (!strcmp(fname, "ffi_read_f32")) {
        if (n != 2 || args[0].kind != TY_PTR) return fail(p, "ffi_read_f32 expects (ptr, byte_offset)");
        float out = 0.0f;
        if (!ffi_read_f32(args[0].ptr, (size_t)args[1].n, &out))
            return fail(p, "ffi_read_f32 failed (null buffer)");
        return typed_val((double)out, TY_F32);
    }
    if (!strcmp(fname, "ffi_write_f64")) {
        if (n != 3 || args[0].kind != TY_PTR) return fail(p, "ffi_write_f64 expects (ptr, byte_offset, val)");
        if (!ffi_write_f64(args[0].ptr, (size_t)args[1].n, args[2].n))
            return fail(p, "ffi_write_f64 failed (null buffer)");
        return typed_val(0, TY_VOID);
    }
    if (!strcmp(fname, "ffi_read_f64")) {
        if (n != 2 || args[0].kind != TY_PTR) return fail(p, "ffi_read_f64 expects (ptr, byte_offset)");
        double out = 0.0;
        if (!ffi_read_f64(args[0].ptr, (size_t)args[1].n, &out))
            return fail(p, "ffi_read_f64 failed (null buffer)");
        return typed_val(out, TY_F64);
    }

    JboValue jargs[MAX_ARGS];
    for (size_t i = 0; i < n; ++i)
        jargs[i] = parser_to_jbo_val(&args[i]);
    JboValue jret = jbo_val_void();
    if (!ffi_call_func(g_ffi_ctx, fname, n, jargs, &jret))
        return fail(p, ffi_last_error(g_ffi_ctx));
    return jbo_to_parser_val(&jret);
}

static Value parse(Parser *p, int min, int active, int depth, int *assignment) {
    if (depth > 64) return fail(p,"expression exceeds 64 levels");
    Token first = p->token;
    char name[64] = {0};
    Value left = number(0);
    int nested = 0;
    *assignment = 0;
    if (first.op == NAME && !strcmp(p->name, "cnino")) {
        left = parse_array_ctor(p, active, depth);
    } else if (first.op == DOTTED) {
        char pkey[64];
        param_key(p->dotted, pkey, sizeof pkey);
        const char *after = p->cursor;
        while (isspace((unsigned char)*after)) ++after;
        if (*after != '(') {
            Binding *b = find_name(p, pkey);
            if (b) {
                strcpy(name, pkey);
                left = b->value;
                next(p);
                if (p->token.op == NAME && !strcmp(p->name, "du")) {
                    next(p);
                    int assign2;
                    Value rv = parse(p, 1, active, depth + 1, &assign2);
                    if (active && !p->error) store(p, pkey, rv);
                    *assignment = 1;
                    return rv;
                }
            } else {
                Function *fn = find_function(p->dotted, p->function_limit);
                if (fn) {
                    left = (Value){0};
                    left.kind = TY_FUNC_BASE;
                    snprintf(left.inst, sizeof left.inst, "%s", fn->name);
                    next(p);
                } else {
                    strcpy(name, pkey);
                    next(p);
                    if (p->token.op == NAME && !strcmp(p->name, "du")) {
                        /* Local variable declaration: .planks du <expr> */
                        next(p);
                        int assign2;
                        Value rv = parse(p, 1, active, depth + 1, &assign2);
                        if (active && !p->error) store(p, pkey, rv);
                        *assignment = 1;
                        return rv;
                    }
                    if (active) return fail(p, "undefined variable or function");
                }
            }
        } else {
            left = call_function(p,active,depth,0);
        }
    } else if (first.op == NAME && !strcmp(p->name, "cmima")) {
        /* Verbal array element read: cmima <idx> pe [.]<name> */
        const char *ip = p->cursor;
        while (isspace((unsigned char)*ip)) ++ip;
        const char *pe = strstr(ip, " pe ");
        if (!pe) return fail(p, "expected 'pe' (of) in array element expression");
        size_t il = (size_t)(pe - ip);
        while (il && isspace((unsigned char)ip[il - 1])) --il;
        char idx_buf[1025];
        if (!il || il >= sizeof idx_buf) return fail(p, "invalid array index");
        memcpy(idx_buf, ip, il);
        idx_buf[il] = 0;
        const char *np = pe + 4;
        while (isspace((unsigned char)*np)) ++np;
        if (*np == '.') ++np;
        const char *ne = np;
        while (word_char((unsigned char)*ne)) ++ne;
        size_t nl = (size_t)(ne - np);
        if (!nl || nl >= sizeof name) return fail(p, "invalid array name after pe/of");
        memcpy(name, np, nl);
        name[nl] = 0;
        p->cursor = ne;
        next(p);
        if (active) {
            int type = 0;
            double num = 0;
            const char *str = NULL;
            const char *err = array_read(name, idx_buf, p->level, &type, &num, &str);
            if (err) return fail(p, err);
            if (type == ARR_STR) return fail(p, "cannot use string array element in numeric/boolean expression");
            left = type == ARR_BOOL ? boolean(num > 0) : number(num);
        }
        *name = 0;
    } else if (first.op == NAME && !strcmp(p->name, "minde")) {
        next(p);
        if (p->token.op != DOTTED) return fail(p,"expected function name after minde/call");
        left = call_function(p,active,depth,1);
    } else if (first.op == NAME && !strcmp(p->name, "gasnu")) {
        left = call_method(p,active,depth);
    } else if (first.op == NAME) {
        strcpy(name,p->name);
        if (p->cursor[0] == '.' && (isalpha((unsigned char)p->cursor[1]) || p->cursor[1] == '_')) {
            const char *fp = p->cursor + 1;
            size_t fl = 0;
            while (word_char((unsigned char)fp[fl])) ++fl;
            char fname[64];
            if (fl >= sizeof fname) return fail(p, "struct field name too long");
            memcpy(fname, fp, fl); fname[fl] = 0;
            p->cursor = fp + fl;
            next(p);
            if (active) {
                int kind = 0;
                double num = 0;
                const char *str = NULL;
                const char *err = struct_get_field(name, fname, &kind, &num, &str);
                if (err) return fail(p, err);
                if (kind == TY_STR) return fail(p, "cannot use string struct field in numeric/boolean expression");
                left = typed_val(num, kind);
            }
            *name = 0;
        } else {
        const char *after = p->cursor;
        while (isspace((unsigned char)*after)) ++after;
        if (*after == '(' && (is_ffi_helper(name) || (g_ffi_ctx && ffi_has_func(g_ffi_ctx, name)))) {
            next(p); /* advance to '(' */
            left = call_ffi_or_helper(p, name, active, depth);
            *name = 0;
        } else if (*after == '[') {
            const char *rb = strchr(after + 1, ']');
            if (!rb) return fail(p, "expected ']' after array index");
            size_t il = (size_t)(rb - (after + 1));
            char idx_buf[1025];
            if (!il || il >= sizeof idx_buf) return fail(p, "invalid array index");
            memcpy(idx_buf, after + 1, il);
            idx_buf[il] = 0;
            p->cursor = rb + 1;
            next(p);
            if (active) {
                int type = 0;
                double num = 0;
                const char *str = NULL;
                const char *err = array_read(name, idx_buf, p->level, &type, &num, &str);
                if (err) return fail(p, err);
                if (type == ARR_STR) return fail(p, "cannot use string array element in numeric/boolean expression");
                left = type == ARR_BOOL ? boolean(num > 0) : number(num);
            }
            *name = 0;
        } else {
            next(p);
            int sdef = struct_inst_def(name);
            Binding *b = find_name(p,name);
            if (sdef >= 0) {
                left = struct_val(sdef, name);
                if (struct_is_lerfu(name)) {
                    char sbuf[1024];
                    if (struct_get_lerfu_str(name, sbuf, sizeof sbuf))
                        left.str = ffi_intern_str(sbuf, strlen(sbuf));
                }
            }
            else if (active && !b && p->token.op != SET) return fail(p,"undefined variable");
            else if (b) left = b->value;
        }
        }
    } else if (first.op == NULL_LIT) {
        left = ptr_val(NULL);
        next(p);
    } else if (first.op == STR_LIT) {
        left = str_val(p->str_lit, 0);
        next(p);
    } else if (first.op == NUM || first.op == TRUE_LIT || first.op == FALSE_LIT) {
        left = first.op == NUM ? number(p->literal) : boolean(first.op == TRUE_LIT);
        next(p);
    } else if (first.op == OPEN) {
        next(p);
        left = parse(p,1,active,depth+1,&nested);
        if (p->token.op != CLOSE) return fail(p,"expected closing parenthesis");
        next(p);
    } else if (first.op == INC || first.op == DEC) {
        next(p);
        if (p->token.op != NAME) return fail(p,"prefix update requires a variable");
        if (active) {
            Binding *b = find_name(p,p->name);
            if (!b) return fail(p,"undefined variable");
            left = number(b->value.n + (first.op == INC ? 1 : -1));
            store(p,p->name,left);
        }
        next(p);
    } else if (first.op == ADD || first.op == SUB || first.op == NEGATE || first.op == BNOT) {
        next(p);
        Value v = parse(p,14,active,depth+1,&nested);
        if (active) {
            OpOverload *uov = find_overload(op_symbol(first.op), 1, v.kind, -1);
            if (uov) left = exec_overload(p, uov, v, v, depth + 1);
            else if (first.op == NEGATE) left = boolean(!truthy(v.n));
            else if (first.op == BNOT) left = apply(p,BNOT,v.n,0);
            else left = number(first.op == SUB ? -v.n : v.n);
        }
    } else return fail(p,"expected a number, variable or expression");

    while (!p->error && p->token.precedence >= min) {
        Token t = p->token;
        next(p);
        if (t.op == INC || t.op == DEC) {
            if (!*name) return fail(p,"postfix update requires a variable");
            if (active) store(p,name,number(left.n + (t.op == INC ? 1 : -1)));
            *name = 0;
            continue;
        }
        *assignment = t.precedence == 1;
        if (*assignment && !*name) return fail(p,"assignment requires a variable");
        int right_assoc = *assignment || t.op == POWER || t.op == IMPLIES;
        /* Skipped operands still have to parse, but cannot change bindings. */
        int skip = (!truthy(left.n) && (t.op == BOTH || t.op == NAND || t.op == IMPLIES))
                || (truthy(left.n) && (t.op == EITHER || t.op == NOR));
        Value right = parse(p,t.precedence + !right_assoc,active && !skip,depth+1,&nested);
        if (active && !p->error) {
            OpOverload *bov = (t.op == SET) ? NULL : find_overload(op_symbol(t.op), 0, left.kind, right.kind);
            if (bov) left = exec_overload(p, bov, left, right, depth + 1);
            else if (t.op == SET && left.kind >= TY_STRUCT_BASE && right.kind >= TY_STRUCT_BASE) {
                const char *err = struct_copy_inst(left.inst, right.inst);
                if (err) return fail(p, err);
            } else if ((t.op == EQ || t.op == NE) && (left.kind == TY_PTR || right.kind == TY_PTR)) {
                void *lp = (left.kind == TY_PTR) ? left.ptr : (void *)(uintptr_t)left.n;
                void *rp = (right.kind == TY_PTR) ? right.ptr : (void *)(uintptr_t)right.n;
                left = boolean(t.op == EQ ? (lp == rp) : (lp != rp));
            } else left = t.op == SET ? right : apply(p,t.op,left.n,right.n);
            if (*assignment && (left.kind < TY_STRUCT_BASE || left.kind >= TY_ARRAY_BASE) && !p->error) store(p,name,left);
        }
        *name = 0;
    }
    return left;
}

int math_line(const char *line) {
    if (!*line) return 0;
    if (!strncmp(line,".i",2) && isspace((unsigned char)line[2]) && !strchr(line,'('))
        return 0;
    if (!strncmp(line,"fancu",5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line,"minde",5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line,"cmima",5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line,"pamei",5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line,"gasnu",5) && isspace((unsigned char)line[5])) return 1;
    if (!strncmp(line,"math",4) && (!line[4] || isspace((unsigned char)line[4]))) return 1;
    if (strstr(line, " sumji ") || strstr(line, " vimcu ") ||
        strstr(line, " pilji ") || strstr(line, " dilcu ") || strstr(line, " tenfa ")) return 1;
    if (strpbrk(line,"+-*/^%=!<>&|~()") || isdigit((unsigned char)*line) || *line == '.') return 1;
    const char *s = line;
    while (word_char((unsigned char)*s) || *s == '\'') ++s;
    size_t n = (size_t)(s-line);
    if (!n || n >= 64) return 0;
    char word[64];
    memcpy(word,line,n);
    word[n] = 0;
    while (isspace((unsigned char)*s)) ++s;
    if (*s && (lookup(word,terms,MA+1) >= 0 || !strcmp(word,"xu"))) return 0;
    /* Standalone Lojban verbal number (e.g. pa, re, pano, papixa) */
    if (!*s && n >= 2 && !(n == 2 && !strcmp(word, "no")) && n % 2 == 0) {
        static const char *const jdigs[10] = {"no","pa","re","ci","vo","mu","xa","ze","bi","so"};
        int ok = 1;
        for (size_t si = 0; si < n; si += 2) {
            int found = 0;
            for (int d = 0; d < 10; ++d)
                if (!memcmp(word + si, jdigs[d], 2)) { found = 1; break; }
            if (!found && !(!memcmp(word + si, "pi", 2) && si > 0 && si + 2 < n)) { ok = 0; break; }
        }
        if (ok) return 1;
    }
    Parser p = {0};
    return find_name(&p,word) || !strcmp(word,"true") || !strcmp(word,"false") ||
           !strcmp(word,"null") ||
           !strcmp(word,"yes") || !strcmp(word,"no") ||
           !strcmp(word,"positive") || !strcmp(word,"negative") ||
           !strcmp(word,"jetnu") || !strcmp(word,"jitfa") ||
           !strcmp(word,"go'i") || !strcmp(word,"ja'a") || !strcmp(word,"je'a") ||
           !strcmp(word,"na'e") || !strcmp(word,"to'e") || !strcmp(word,"no'e") ||
           !strcmp(word,"not");
}

const char *eval_expr(const char *expr, size_t depth, double *out, int *out_bool) {
    Parser p = {.cursor=expr,.level=depth,.function_limit=nfunctions};
    next(&p);
    int assignment;
    Value value = parse(&p,1,1,1,&assignment);
    if (p.error) return p.error;
    if (p.token.op != END) return "unexpected token in expression";
    if (assignment) return "assignment not allowed in expression";
    *out = value.n;
    *out_bool = value.boolean;
    return NULL;
}

const char *eval_cond(const char *expr, size_t depth, int *result) {
    Parser p = {.cursor=expr,.level=depth,.function_limit=nfunctions};
    next(&p);
    int assignment;
    Value value = parse(&p,1,1,1,&assignment);
    if (p.error) return p.error;
    if (p.token.op != END) return "unexpected token in ganai condition";
    if (assignment) return "assignment not allowed in ganai condition";
    *result = truthy(value.n);
    return NULL;
}

const char *compile_math(const char *line, size_t depth) {
    if (!strncmp(line,"math",4) && (!line[4] || isspace((unsigned char)line[4]))) line += 4;
    if ((!no_loop_limit && ++statements > 1048576) || !reserve_instruction()) return "too many statements";
    if (!strncmp(line,"pamei",5) && isspace((unsigned char)line[5]))
        return define_overload(line + 5);
    /* Fixed bit-sized typed variable declaration: <type> <name> = <expr> */
    {
        const char *s = line;
        while (isspace((unsigned char)*s)) ++s;
        size_t tl = 0;
        while (word_char((unsigned char)s[tl])) ++tl;
        if (tl > 0 && tl < 32 && isspace((unsigned char)s[tl])) {
            char tbuf[32];
            memcpy(tbuf, s, tl); tbuf[tl] = 0;
            int kind = type_parse(tbuf);
            if (kind >= 0 && kind != TY_VOID && kind != TY_STR) {
                const char *np = s + tl;
                while (isspace((unsigned char)*np)) ++np;
                size_t nl = 0;
                while (word_char((unsigned char)np[nl])) ++nl;
                if (nl > 0 && nl < 64) {
                    const char *eq = np + nl;
                    while (isspace((unsigned char)*eq)) ++eq;
                    if (*eq == '=' && eq[1] != '=') {
                        char vname[64];
                        memcpy(vname, np, nl); vname[nl] = 0;
                        Parser vp = {.cursor=eq+1,.level=depth,.function_limit=nfunctions};
                        next(&vp);
                        int assign2;
                        Value v = parse(&vp, 1, 1, 1, &assign2);
                        if (vp.error) return vp.error;
                        if (vp.token.op != END) return "unexpected token after typed initializer";
                        double cast = 0;
                        const char *err = type_check_and_cast(kind, v.n, v.boolean, &cast);
                        if (err) return err;
                        Value tv = typed_val(cast, kind);
                        store(&vp, vname, tv);
                        Binding *b = find_name(&vp, vname);
                        if (b) { b->fixed_type = 1; b->value = tv; }
                        return vp.error;
                    }
                }
            }
        }
    }
    int defining = !strncmp(line,"fancu",5) && isspace((unsigned char)line[5]);
    Parser p = {.cursor=line + (defining ? 5 : 0),.level=depth,.function_limit=nfunctions};
    next(&p);
    if (defining) return define_function(&p);
    int assignment;
    size_t before = count;
    Value result = parse(&p,1,1,1,&assignment);
    if (p.error) return p.error;
    if (p.token.op != END) return "unexpected token after expression";
    if (assignment || !EVAL || result.kind == TY_VOID || count != before) return NULL;
    char *text = messages[count];
    if (result.kind == TY_PTR) {
        if (!result.ptr) strcpy(text, "null");
        else snprintf(text, sizeof messages[0], "0x%llx", (unsigned long long)(uintptr_t)result.ptr);
    } else if (result.kind == TY_STR) {
        snprintf(text, sizeof messages[0], "%s", result.str ? result.str : "(null)");
    } else if (result.boolean) strcpy(text, result.n ? "true" : "false");
    else if (trunc(result.n) == result.n && fabs(result.n) <= 9007199254740991.0)
        snprintf(text,sizeof messages[0],"%.0f",result.n == 0 ? 0 : result.n);
    else snprintf(text,sizeof messages[0],"%.15g",result.n);
    code[count++] = (Instruction){PRINT,0,0,0};
    return NULL;
}
