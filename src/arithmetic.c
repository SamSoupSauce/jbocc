#include "compiler.h"
#include "array.h"
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Expressions have no runtime inputs. Parse and fold them in source order. */
typedef struct { double n; int boolean; } Value;
typedef struct { char name[64]; Value value; size_t level; } Binding;
static Binding bindings[MAX_CODE];
static size_t nbindings, statements;

enum { MAX_ARGS = 16, MAX_FUNCTIONS = 256 };
enum { RET_NUM = 0, RET_BOOL = 1, RET_STR = 2, RET_VOID = 3 };
typedef struct {
    char name[128], params[MAX_ARGS][64];
    size_t start, lines;
    size_t arity, level, visible;
    int ret_type;
    int has_return;
} Function;
static Function functions[MAX_FUNCTIONS];
static size_t nfunctions, calls, nlines;
static char body_lines[MAX_CODE][1025];
static Function *pending;

int in_function(void) { return pending != NULL; }

void math_leave(size_t level) {
    while (nfunctions && functions[nfunctions-1].level == level) --nfunctions;
    while (nbindings && bindings[nbindings-1].level == level) --nbindings;
}

enum Op {
    END, NUM, NAME, DOTTED, COMMA, TRUE_LIT, FALSE_LIT, OPEN, CLOSE, SET,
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
    {"yes",TRUE_LIT,0},{"no",FALSE_LIT,0},
    {"positive",TRUE_LIT,0},{"negative",FALSE_LIT,0},
    {"jetnu",TRUE_LIT,0},{"jitfa",FALSE_LIT,0},
    {"not",NEGATE,0},
    {"and",BOTH,6},{"or",EITHER,4},{"xor",XOR,5},{"nand",NAND,6},
    {"nor",NOR,4},{"xnor",XNOR,5},{"implies",IMPLIES,3},{"iff",IFF,2}
};

typedef struct {
    const char *cursor, *error;
    size_t level;
    /* Function bodies see their local frame and the definition environment. */
    size_t base, visible, function_limit;
    Token token;
    char dotted[128];
    char name[64];
    double literal;
} Parser;

static int truthy(double n) { return n > 0; }
static Value number(double x) { return (Value){x,0}; }
static Value boolean(int x) { return (Value){!!x,1}; }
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

static Function *find_function(const char *name, size_t limit) {
    while (limit) {
        Function *f = &functions[--limit];
        if (!strcmp(f->name,name)) return f;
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

static Value call_function(Parser *p, int active, int depth) {
    Function *f = find_function(p->dotted,p->function_limit);
    const Builtin *b = find_builtin(p->dotted);
    if (!f && !b) return fail(p,"undefined function");
    size_t arity = b ? b->arity : f->arity;
    next(p);
    if (p->token.op != OPEN) return fail(p,"expected '(' after function name");
    next(p);
    Value args[MAX_ARGS];
    size_t n = 0;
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
    if (!active || p->error) return number(0);
    if (b) return device_call(p,b->op,args,n);
    if (++calls > 65536) return fail(p,"function call budget exceeded");
    Parser body = {.level=f->level+1, .base=nbindings,
                   .visible=f->visible, .function_limit=(size_t)(f-functions)+1};
    for (size_t i = 0; i < n; ++i) store(&body,f->params[i],args[i]);
    Value value = number(0);
    int returned = 0;
    for (size_t i = 0; i < f->lines && !body.error; ++i) {
        const char *line = body_lines[f->start+i];
        int is_ret = !strncmp(line, "xruti", 5) && (!line[5] || isspace((unsigned char)line[5]));
        if (is_ret) {
            if (f->ret_type == RET_VOID) {
                returned = 1;
                break;
            }
            body.cursor = line + 5;
            next(&body);
            int assignment;
            value = parse(&body,1,1,depth+1,&assignment);
            if (!body.error) {
                if (f->ret_type == RET_BOOL) value = boolean(truthy(value.n));
                else if (f->ret_type == RET_NUM && value.boolean) {
                    body.error = "type mismatch: expected namcu return value";
                }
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
    if (f->ret_type != RET_VOID && !returned)
        return fail(p,"function exited without xruti return statement");
    return value;
}

static int parse_ret_type(const char *w) {
    if (!strcmp(w,"namcu") || !strcmp(w,"number") || !strcmp(w,"int") || !strcmp(w,"float")) return RET_NUM;
    if (!strcmp(w,"jetnu") || !strcmp(w,"bool") || !strcmp(w,"boolean")) return RET_BOOL;
    if (!strcmp(w,"lerfu") || !strcmp(w,"string") || !strcmp(w,"text")) return RET_STR;
    if (!strcmp(w,"noda") || !strcmp(w,"void") || !strcmp(w,"none")) return RET_VOID;
    return -1;
}

static const char *define_function(Parser *p) {
    if (p->token.op != DOTTED) return "expected a dotted function name after fancu";
    if (find_builtin(p->dotted)) return "reserved hardware built-in";
    Function *prior = find_function(p->dotted,nfunctions);
    if (prior && prior->level == p->level) return "function already defined in this scope";
    if (nfunctions == MAX_FUNCTIONS) return "too many function definitions";
    Function *f = &functions[nfunctions];
    f->arity = 0;
    f->visible = nbindings;
    f->level = p->level;
    strcpy(f->name,p->dotted);
    next(p);
    if (p->token.op != OPEN) return "expected '(' before parameters";
    next(p);
    if (p->token.op != CLOSE) {
        for (;;) {
            if (p->token.op != NAME) return "expected a parameter name";
            if (f->arity == MAX_ARGS) return "too many parameters";
            for (size_t i = 0; i < f->arity; ++i)
                if (!strcmp(f->params[i],p->name)) return "duplicate parameter";
            strcpy(f->params[f->arity++],p->name);
            next(p);
            if (p->token.op != COMMA) break;
            next(p);
        }
    }
    if (p->token.op != CLOSE) return "expected ')' after parameters";
    next(p);
    if (p->token.op == CLOSE) return "expected return type (namcu, jetnu, lerfu or noda) before gasnu";
    int rtype = -1;
    if (p->token.op == NAME) rtype = parse_ret_type(p->name);
    else if (p->token.op == TRUE_LIT && p->token.text && !strcmp(p->token.text, "jetnu")) rtype = RET_BOOL;
    if (rtype < 0)
        return "expected return type (namcu, jetnu, lerfu or noda) before gasnu";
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
    if (!strcmp(line,"fanmo fancu")) {
        if (!pending) return "unmatched fanmo fancu";
        if (pending->ret_type != RET_VOID && !pending->has_return)
            return "function with return type requires an xruti return statement";
        pending = NULL;
        return NULL;
    }
    if (nlines == MAX_CODE) return "too many function body lines";
    int is_ret = !strncmp(line, "xruti", 5) && (!line[5] || isspace((unsigned char)line[5]));
    if (is_ret) {
        const char *expr = line + 5;
        while (isspace((unsigned char)*expr)) ++expr;
        if (pending->ret_type == RET_VOID) {
            if (*expr) return "noda function cannot return a value";
        } else {
            if (!*expr) return "expected return expression after xruti";
            Parser p = {.cursor=expr,.function_limit=nfunctions};
            next(&p);
            int assignment;
            parse(&p,1,0,1,&assignment);
            if (p.error) return p.error;
            if (p.token.op != END) return "unexpected text after xruti expression";
            pending->has_return = 1;
        }
        strcpy(body_lines[nlines++],line);
        ++pending->lines;
        return NULL;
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

static Value parse(Parser *p, int min, int active, int depth, int *assignment) {
    if (depth > 64) return fail(p,"expression exceeds 64 levels");
    Token first = p->token;
    char name[64] = {0};
    Value left = number(0);
    int nested = 0;
    *assignment = 0;
    if (first.op == DOTTED) {
        left = call_function(p,active,depth);
    } else if (first.op == NAME) {
        strcpy(name,p->name);
        const char *after = p->cursor;
        while (isspace((unsigned char)*after)) ++after;
        if (*after == '[') {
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
            Binding *b = find_name(p,name);
            if (active && !b && p->token.op != SET) return fail(p,"undefined variable");
            if (b) left = b->value;
        }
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
            if (first.op == NEGATE) left = boolean(!truthy(v.n));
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
            left = t.op == SET ? right : apply(p,t.op,left.n,right.n);
            if (*assignment && !p->error) store(p,name,left);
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
    if (!strncmp(line,"math",4) && (!line[4] || isspace((unsigned char)line[4]))) return 1;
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
    Parser p = {0};
    return find_name(&p,word) || !strcmp(word,"true") || !strcmp(word,"false") ||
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
    if (++statements > 1048576 || !reserve_instruction()) return "too many statements";
    int defining = !strncmp(line,"fancu",5) && isspace((unsigned char)line[5]);
    Parser p = {.cursor=line + (defining ? 5 : 0),.level=depth,.function_limit=nfunctions};
    next(&p);
    if (defining) return define_function(&p);
    int assignment;
    size_t before = count;
    Value result = parse(&p,1,1,1,&assignment);
    if (p.error) return p.error;
    if (p.token.op != END) return "unexpected token after expression";
    if (assignment || count != before) return NULL;
    char *text = messages[count];
    if (result.boolean) strcpy(text, result.n ? "true" : "false");
    else if (trunc(result.n) == result.n && fabs(result.n) <= 9007199254740991.0)
        snprintf(text,sizeof messages[0],"%.0f",result.n == 0 ? 0 : result.n);
    else snprintf(text,sizeof messages[0],"%.15g",result.n);
    code[count++] = (Instruction){PRINT,0,0,0};
    return NULL;
}
