#include "compiler.h"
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
typedef struct {
    char name[128], params[MAX_ARGS][64];
    size_t start, lines;
    size_t arity, level, visible;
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
    {"true",TRUE_LIT,0},{"false",FALSE_LIT,0},{"not",NEGATE,0},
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
    case BOTH: return boolean(a && b);
    case EITHER: return boolean(a || b);
    case XOR: return boolean((a!=0) != (b!=0));
    case NAND: return boolean(!(a && b));
    case NOR: return boolean(!(a || b));
    case XNOR: case IFF: return boolean((a!=0) == (b!=0));
    case IMPLIES: return boolean(!a || b);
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

static int builtin(const char *name) {
    static const char *names[] = {".gpio .output", ".gpio .high", ".gpio .low", ".delay"};
    int i = lookup(name,names,4);
    return i < 0 ? 0 : PIN_OUT+i;
}

static Value device_call(Parser *p, int op, Value arg) {
    static unsigned configured;
    if (!integer(arg.n)) return fail(p,"hardware arguments must be integers");
    int n = (int)arg.n;
    if (op == WAIT_MS) {
        if (n < 0 || n > 60000) return fail(p,"delay must be 0..60000 milliseconds");
    } else {
        if (n < 0 || n > 10 || n == 2 || n == 8 || n == 9)
            return fail(p,"use GPIO 0, 1, 3, 4, 5, 6, 7 or 10");
        if (op == PIN_OUT) configured |= 1u << n;
        else if (!(configured & (1u << n))) return fail(p,"configure pin with .gpio .output first");
    }
    if (!reserve_instruction()) return fail(p,"instruction storage exhausted");
    code[count++] = (Instruction){op,0,n,0};
    has_device_ops = 1;
    return number(0);
}

static Value call_function(Parser *p, int active, int depth) {
    Function *f = find_function(p->dotted,p->function_limit);
    int op = builtin(p->dotted);
    if (!f && !op) return fail(p,"undefined function");
    size_t arity = op ? 1 : f->arity;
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
    if (op) return device_call(p,op,args[0]);
    if (++calls > 65536) return fail(p,"function call budget exceeded");
    Parser body = {.level=f->level+1, .base=nbindings,
                   .visible=f->visible, .function_limit=(size_t)(f-functions)+1};
    for (size_t i = 0; i < n; ++i) store(&body,f->params[i],args[i]);
    Value value = number(0);
    for (size_t i = 0; i < f->lines && !body.error; ++i) {
        body.cursor = body_lines[f->start+i];
        next(&body);
        int assignment;
        value = parse(&body,1,1,depth+1,&assignment);
    }
    nbindings = body.base;
    if (body.error) return fail(p,body.error);
    return value;
}

static const char *define_function(Parser *p) {
    if (p->token.op != DOTTED) return "expected a dotted function name after fancu";
    if (builtin(p->dotted)) return "reserved hardware built-in";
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
    if (p->token.op != NAME || strcmp(p->name,"gasnu"))
        return "expected gasnu after parameters";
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
        if (!pending->lines) return "function needs a result expression";
        pending = NULL;
        return NULL;
    }
    if (nlines == MAX_CODE) return "too many function body lines";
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
        next(p);
        Binding *b = find_name(p,name);
        if (active && !b && p->token.op != SET) return fail(p,"undefined variable");
        if (b) left = b->value;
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
            if (first.op == NEGATE) left = boolean(!v.n);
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
        int skip = (!left.n && (t.op == BOTH || t.op == NAND || t.op == IMPLIES))
                || (left.n && (t.op == EITHER || t.op == NOR));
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
    while (word_char((unsigned char)*s)) ++s;
    size_t n = (size_t)(s-line);
    if (!n || n >= 64) return 0;
    char word[64];
    memcpy(word,line,n);
    word[n] = 0;
    while (isspace((unsigned char)*s)) ++s;
    if (*s && (lookup(word,terms,MA+1) >= 0 || !strcmp(word,"xu"))) return 0;
    Parser p = {0};
    return find_name(&p,word) || !strcmp(word,"true") || !strcmp(word,"false") || !strcmp(word,"not");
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
