#include "lang.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_LANG_TOKENS = 256 };

typedef struct {
    char from[64]; /* input language token or multi-word phrase (lowercased) */
    char to[64];   /* canonical Lojban token or multi-word phrase */
} TokenPair;

static TokenPair table[MAX_LANG_TOKENS];
static size_t ntable;
static int active_custom;

static const TokenPair builtin_en[] = {
    {"function", "fancu"},
    {"func", "fancu"},
    {"does", "gasnu"},
    {"do", "gasnu"},
    {"end", "fanmo"},
    {"return", "xruti"},
    {"is", "du"},
    {"returns", "jalge"},
    {"size", "vasru"},
    {"string", "lerfu"},
    {"if", "ganai"},
    {"then", "gi"},
    {"while", "cabna"},
    {"for", "ro"},
    {"in", "vi"},
    {"loop", "rapli"},
    {"struct", "stura"},
    {"operator", "pamei"},
    {"new", "cnino"},
    {"contains", "vasru"},
    {"array", "liste"},
    {"list", "porsi"},
    {"map", "mapti"},
    {"append", "jmina"},
    {"len", "klani"},
    {"package", "girzu"},
    {"use", "pilno"},
    {"of", "pe"},
    {"on", "fi"},
    {"to", "fi"},
    {"self", "sevzi"},
    {"number", "namcu"},
    {"num", "namcu"},
    {"bool", "jetnu"},
    {"false", "jitfa"},
    {"str", "lerfu"},
    {"nothing", "noda"},
    {"void", "noda"},
    {"begin", "tu'e"},
    {"finish", "tu'u"},
    {"print", "cusku"},
    {"say", "cusku"},
    {"quote", "lu"},
    {"endquote", "li'u"},
    {"me", "mi"},
    {"you", "do"},
    {"this", "ti"},
    {"that", "ta"},
    {"yonder", "tu"},
    {"what", "ma"},
    {"ask", "xu"},
    {"loves", "prami"},
    {"friend", "pendo"},
    {"likes", "nelci"},
    {"eats", "citka"},
    {"gives", "dunda"},
    {"at", "zvati"},
    {"owns", "ponse"},
    {"knows", "djuno"},
    {"observes", "zgana"},
    {"speaks", "tavla"},
    {"not", "na"},
    {"and", "je"},
    {"or", "ja"},
    {"swapped", "se"},
    {"place3", "te"},
    {"place4", "ve"},
    {"place5", "xe"},
    {"with", "be"},
    {"endwith", "be'o"},
    {"indeed", "ja'a"},
    {"affirmed", "je'a"},
    {"other than", "na'e"},
    {"neutrally", "no'e"},
    {"oppositely", "to'e"},
    {"plus", "sumji"},
    {"minus", "vimcu"},
    {"times", "pilji"},
    {"divided by", "dilcu"},
    {"exponent", "tenfa"},
    {"expects", "sepi"},
    {"call", "minde"},
    {"element", "cmima"},
    {"address of", "judri"},
    {"event", "fasnu"},
    {"when", "ca"},
    {"emit", "mrilu"},
    {"receives", "cpacu"},
    {"deferred", "denpa"},
    {"thread", "kansa"},
    {"poll", "lanli"},
    {"read", "tcidu"},
    {"write", "ciska"},
    {"join", "penmi"},
    {"close", "ganlo"},
    {"segment", "pagbu"},
    {"any", "kampu"},
    {"type", "klesi"},
    {"union", "gunma"},
    {"optional", "fanta"},
    {"field", "ckaji"},
    {"default", "censa"},
    {";", ".i"},
    {"mutable", "binxo"},
    {"observable", "facki"},
    {"as", "mei"},
    {"load-lib", "cpacu_sorcu"},
    {"extern-fn", "bartu_fancu"},
    {"require", "sarcu_girzu"},
    {"zero", "0"},
    {"one", "1"},
    {"two", "2"},
    {"three", "3"},
    {"four", "4"},
    {"five", "5"},
    {"six", "6"},
    {"seven", "7"},
    {"eight", "8"},
    {"nine", "9"},
    {"ten", "10"},
    {"eleven", "11"},
    {"twelve", "12"},
    {"thirteen", "13"},
    {"fourteen", "14"},
    {"fifteen", "15"},
    {"sixteen", "16"},
    {"seventeen", "17"},
    {"eighteen", "18"},
    {"nineteen", "19"},
    {"twenty", "20"},
    {"thirty", "30"},
    {"forty", "40"},
    {"fifty", "50"},
    {"sixty", "60"},
    {"seventy", "70"},
    {"eighty", "80"},
    {"ninety", "90"},
    {"hundred", "100"},
    {"thousand", "1000"},
    {"million", "1000000"},
    {"point", "."},
};

int lang_is_default(void) { return !active_custom; }

static void skip_ws(const char **p) {
    while (**p && isspace((unsigned char)**p)) ++(*p);
}

static int parse_json_str(const char **p, char *out, size_t cap) {
    skip_ws(p);
    if (**p != '"') return 0;
    ++(*p);
    size_t n = 0;
    while (**p && **p != '"') {
        char c = **p;
        if (c == '\\') {
            ++(*p);
            if (!**p) return 0;
            c = **p;
        }
        if (n + 1 >= cap) return 0;
        out[n++] = (char)tolower((unsigned char)c);
        ++(*p);
    }
    if (**p != '"') return 0;
    ++(*p);
    out[n] = 0;
    return 1;
}

static const char *load_json_file(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return "cannot open input language JSON file";
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz < 0 || sz > 1024 * 1024) { fclose(f); return "input language JSON file too large or unreadable"; }
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return "out of memory reading input language JSON file"; }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[got] = 0;

    const char *tokens_key = strstr(buf, "\"tokens\"");
    if (!tokens_key) { free(buf); return "input language JSON missing required \"tokens\" object"; }
    const char *p = tokens_key + 8;
    skip_ws(&p);
    if (*p != ':') { free(buf); return "malformed \"tokens\" field in input language JSON"; }
    ++p;
    skip_ws(&p);
    if (*p != '{') { free(buf); return "expected '{' after \"tokens\" in input language JSON"; }
    ++p;

    ntable = 0;
    for (;;) {
        skip_ws(&p);
        if (*p == '}') break;
        char lojban[64], foreign[64];
        if (!parse_json_str(&p, lojban, sizeof lojban)) {
            free(buf);
            return "expected token key string in \"tokens\" object";
        }
        skip_ws(&p);
        if (*p != ':') { free(buf); return "expected ':' after token key in \"tokens\" object"; }
        ++p;
        if (!parse_json_str(&p, foreign, sizeof foreign)) {
            free(buf);
            return "expected token value string in \"tokens\" object";
        }
        if (foreign[0] && lojban[0] && ntable < MAX_LANG_TOKENS) {
            strcpy(table[ntable].from, foreign);
            strcpy(table[ntable].to, lojban);
            ++ntable;
        }
        skip_ws(&p);
        if (*p == ',') { ++p; continue; }
        if (*p == '}') break;
        free(buf);
        return "expected ',' or '}' in \"tokens\" object";
    }
    free(buf);
    active_custom = 1;
    return NULL;
}

const char *lang_select(const char *spec) {
    if (!spec || !*spec || !strcmp(spec, "jbo")) {
        active_custom = 0;
        ntable = 0;
        return NULL;
    }
    if (!strcmp(spec, "en")) {
        size_t cnt = sizeof builtin_en / sizeof builtin_en[0];
        if (cnt > MAX_LANG_TOKENS) cnt = MAX_LANG_TOKENS;
        memcpy(table, builtin_en, cnt * sizeof(TokenPair));
        ntable = cnt;
        active_custom = 1;
        return NULL;
    }
    size_t len = strlen(spec);
    if ((len >= 5 && !strcmp(spec + len - 5, ".json")) || strchr(spec, '/') || strchr(spec, '\\'))
        return load_json_file(spec);
    return "unknown input language (use jbo, en, or a path to a .json token file)";
}

static int is_tok_char(unsigned char c) {
    return isalnum(c) || c == '_' || c == '\'';
}

static int ci_starts_with(const char *s, const char *prefix, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        if (!s[i]) return 0;
        if (tolower((unsigned char)s[i]) != tolower((unsigned char)prefix[i])) return 0;
    }
    return 1;
}

static const TokenPair *lookup_phrase(const char *s, size_t *match_len) {
    const TokenPair *best = NULL;
    size_t best_len = 0;
    for (size_t i = 0; i < ntable; ++i) {
        size_t flen = strlen(table[i].from);
        if (!flen || flen <= best_len) continue;
        if (!ci_starts_with(s, table[i].from, flen)) continue;
        if (is_tok_char((unsigned char)s[flen])) continue;
        best = &table[i];
        best_len = flen;
    }
    if (best && match_len) *match_len = best_len;
    return best;
}

char *lang_rewrite_source(const char *input) {
    size_t len = strlen(input);
    size_t cap = len * 2 + 64;
    char *out = malloc(cap);
    if (!out) return NULL;
    size_t used = 0;
    int in_dquote = 0;
    int in_lu = 0;
    int in_ro_header = 0;
    int last_was_digit = 0;
    size_t last_digit_end = 0;

    for (size_t i = 0; i < len; ) {
        if (used + 64 >= cap) {
            cap *= 2;
            char *next = realloc(out, cap);
            if (!next) { free(out); return NULL; }
            out = next;
        }
        char c = input[i];
        if (in_dquote) {
            out[used++] = c;
            if (c == '"') in_dquote = 0;
            ++i;
            continue;
        }
        if (c == '"') {
            in_dquote = 1;
            out[used++] = c;
            ++i;
            continue;
        }
        if (c == '#') {
            last_was_digit = 0;
            while (i < len && input[i] != '\n') {
                if (used + 4 >= cap) {
                    cap *= 2;
                    char *next = realloc(out, cap);
                    if (!next) { free(out); return NULL; }
                    out = next;
                }
                out[used++] = input[i++];
            }
            continue;
        }
        if (c == ';' && !in_lu && !in_ro_header) {
            last_was_digit = 0;
            size_t mlen = 0;
            const TokenPair *pair = lookup_phrase(input + i, &mlen);
            if (pair) {
                size_t tlen = strlen(pair->to);
                memcpy(out + used, pair->to, tlen);
                used += tlen;
                i += mlen;
                continue;
            }
        }
        if (isalpha((unsigned char)c) || c == '_') {
            int preceded_by_dot = (i > 0 && input[i - 1] == '.');
            size_t mlen = 0;
            const TokenPair *pair = preceded_by_dot ? NULL : lookup_phrase(input + i, &mlen);
            if (in_lu) {
                if (pair && !strcmp(pair->to, "li'u")) {
                    strcpy(out + used, "li'u");
                    used += 4;
                    i += mlen;
                    in_lu = 0;
                } else {
                    size_t start = i;
                    while (isalnum((unsigned char)input[i]) || input[i] == '_' || input[i] == '\'') ++i;
                    size_t wlen = i - start;
                    memcpy(out + used, input + start, wlen);
                    used += wlen;
                }
            } else if (pair) {
                size_t tlen = strlen(pair->to);
                int is_digit = (tlen == 1 && isdigit((unsigned char)pair->to[0]));
                int is_dot = (tlen == 1 && pair->to[0] == '.');
                int is_tens = (tlen == 2 && pair->to[0] >= '2' && pair->to[0] <= '9' && pair->to[1] == '0');

                /* Compound hyphenated tens-ones (e.g. "forty-two" -> "42") */
                if (is_tens && input[i + mlen] == '-' && isalpha((unsigned char)input[i + mlen + 1])) {
                    size_t olen = 0;
                    const TokenPair *ones = lookup_phrase(input + i + mlen + 1, &olen);
                    if (ones && strlen(ones->to) == 1 && ones->to[0] >= '1' && ones->to[0] <= '9') {
                        out[used++] = pair->to[0];
                        out[used++] = ones->to[0];
                        i += mlen + 1 + olen;
                        last_was_digit = 1;
                        last_digit_end = used;
                        continue;
                    }
                }

                if ((is_digit || is_dot) && last_was_digit) {
                    /* Collapse spaces between digit words and decimal point (e.g. "one five zero" -> "150", "three point five" -> "3.5") */
                    int only_spaces = (used > last_digit_end);
                    for (size_t k = last_digit_end; k < used; ++k) {
                        if (out[k] != ' ' && out[k] != '\t') { only_spaces = 0; break; }
                    }
                    if (only_spaces) used = last_digit_end;
                }
                memcpy(out + used, pair->to, tlen);
                used += tlen;
                i += mlen;
                if (is_digit || (is_dot && last_was_digit)) {
                    last_was_digit = 1;
                    last_digit_end = used;
                } else {
                    last_was_digit = 0;
                }
                if (!strcmp(pair->to, "lu")) in_lu = 1;
                if (!strcmp(pair->to, "ro")) in_ro_header = 1;
                if (!strcmp(pair->to, "gasnu")) in_ro_header = 0;
            } else {
                last_was_digit = 0;
                size_t start = i;
                while (isalnum((unsigned char)input[i]) || input[i] == '_' || input[i] == '\'') ++i;
                size_t wlen = i - start;
                memcpy(out + used, input + start, wlen);
                used += wlen;
            }
            continue;
        }
        if (c == '\n') in_ro_header = 0;
        if (c != ' ' && c != '\t') last_was_digit = 0;
        out[used++] = c;
        ++i;
    }
    out[used] = 0;
    return out;
}
