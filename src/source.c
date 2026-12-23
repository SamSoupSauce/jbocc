#include "compiler.h"
#include "lang.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* A full stop delimits a sentence. Keep decimal points and dotted names.
   A dot followed by an identifier after a completed word is a separator,
   except for conventional decimal exponents such as 1.e3. */
static int stop(const char *s, size_t i) {
    if (s[i] != '.') return 0;
    unsigned char after = s[i+1];
    if (isdigit(after)) return 0;
    if (isalpha(after) || after == '_') {
        if (!i || (!isalnum((unsigned char)s[i-1]) && s[i-1] != ')')) return 0;
        if (after == 'e' && isdigit((unsigned char)s[i-1]) &&
            (isdigit((unsigned char)s[i+2]) || s[i+2] == '+' || s[i+2] == '-')) return 0;
        /* Keep struct field access like p.x or p1.a intact. */
        if (isalnum((unsigned char)s[i-1]) || s[i-1] == '_') return 0;
    }
    return 1;
}

static int word(const char *s, const char *key) {
    size_t len = strlen(key);
    return !strncmp(s,key,len) && (!s[len] || isspace((unsigned char)s[len]) || s[len] == '.');
}

static int submit(char *sentence, size_t n, size_t start) {
    if (!n) return 0;
    sentence[n] = 0;
    const char *error = compile_sentence(sentence,start);
    if (!error) return 0;
    fprintf(stderr,"line %zu: %s\n",start,error);
    return 1;
}

static int scan(const char *s, int delimited) {
    char sentence[1025];
    size_t n = 0, line = 1, start = 1;
    int space = 0, in_dquote = 0;
    for (size_t i = 0; s[i]; ++i) {
        if (s[i] == '"') {
            in_dquote = !in_dquote;
            if (!n) start = line;
            if (n + space + 1 >= sizeof sentence) goto too_long;
            if (space) sentence[n++] = ' ';
            space = 0;
            sentence[n++] = s[i];
            continue;
        }
        if (in_dquote) {
            if (s[i] == '\\' && s[i+1]) {
                if (n + 2 >= sizeof sentence) goto too_long;
                sentence[n++] = s[i++];
                sentence[n++] = s[i];
                continue;
            }
            if (s[i] == '\n') ++line;
            if (n + 1 >= sizeof sentence) goto too_long;
            sentence[n++] = s[i];
            continue;
        }
        if (stop(s,i) || (s[i] == '\n' && !delimited)) {
            if (submit(sentence,n,start)) return 1;
            n = 0;
            space = 0;
            if (s[i] == '\n') ++line;
            continue;
        }
        if (isspace((unsigned char)s[i])) {
            if (s[i] == '\n') ++line;
            space = n != 0;
            continue;
        }
        if (!n) start = line;
        if ((!n || space) && word(s+i,"fanmo")) {
            size_t j = i+5, extra = 0;
            while (isspace((unsigned char)s[j])) {
                if (s[j] == '\n') ++extra;
                ++j;
            }
            if ((in_function() || !n) && word(s+j,"fancu")) {
                if (submit(sentence,n,start)) return 1;
                char end[] = "fanmo fancu";
                if (submit(end,sizeof end-1,line)) return 1;
                i = j+4;
                line += extra;
                n = space = 0;
                continue;
            }
            if (word(s+j,"ganai")) {
                if (submit(sentence,n,start)) return 1;
                char end[] = "fanmo ganai";
                if (submit(end,sizeof end-1,line)) return 1;
                i = j+4;
                line += extra;
                n = space = 0;
                continue;
            }
            if (word(s+j,"cabna")) {
                if (submit(sentence,n,start)) return 1;
                char end[] = "fanmo cabna";
                if (submit(end,sizeof end-1,line)) return 1;
                i = j+4;
                line += extra;
                n = space = 0;
                continue;
            }
            if (word(s+j,"ro")) {
                if (submit(sentence,n,start)) return 1;
                char end[] = "fanmo ro";
                if (submit(end,sizeof end-1,line)) return 1;
                i = j+1;
                line += extra;
                n = space = 0;
                continue;
            }
            if (word(s+j,"gasnu")) {
                if (submit(sentence,n,start)) return 1;
                char end[] = "fanmo gasnu";
                if (submit(end,sizeof end-1,line)) return 1;
                i = j+4;
                line += extra;
                n = space = 0;
                continue;
            }
            if (word(s+j,"pamei")) {
                if (submit(sentence,n,start)) return 1;
                char end[] = "fanmo pamei";
                if (submit(end,sizeof end-1,line)) return 1;
                i = j+4;
                line += extra;
                n = space = 0;
                continue;
            }
            if (word(s+j,"stura")) {
                if (submit(sentence,n,start)) return 1;
                char end[] = "fanmo stura";
                if (submit(end,sizeof end-1,line)) return 1;
                i = j+4;
                line += extra;
                n = space = 0;
                continue;
            }
            if (word(s+j,"ca")) {
                if (submit(sentence,n,start)) return 1;
                char end[] = "fanmo ca";
                if (submit(end,sizeof end-1,line)) return 1;
                i = j+1;
                line += extra;
                n = space = 0;
                continue;
            }
        }
        if (!n && word(s+i,"gasnu")) {
            size_t j = i + 5;
            while (s[j] == ' ' || s[j] == '\t' || s[j] == '\r' || s[j] == '\n') ++j;
            if (s[j] != '.') {
                char kw[] = "gasnu";
                if (submit(kw,sizeof kw-1,start)) return 1;
                i += 4;
                n = space = 0;
                continue;
            }
        }
        if (n && (space || sentence[n-1] == ')') &&
            ((n >= 6 && (!memcmp(sentence,"fancu ",6) || !memcmp(sentence,"cabna ",6) || !memcmp(sentence,"pamei ",6))) ||
             (n >= 3 && (!memcmp(sentence,"ro ",3) || !memcmp(sentence,"ca ",3)))) && word(s+i,"gasnu")) {
            if (n + 6 >= sizeof sentence) goto too_long;
            memcpy(sentence+n," gasnu",6);
            if (submit(sentence,n+6,start)) return 1;
            i += 4;
            n = space = 0;
            continue;
        }
        if (n && (space || sentence[n-1] == ')') && n >= 6 &&
            !memcmp(sentence,"ganai ",6) && word(s+i,"gi")) {
            if (n + 3 >= sizeof sentence) goto too_long;
            memcpy(sentence+n," gi",3);
            if (submit(sentence,n+3,start)) return 1;
            i += 1;
            n = space = 0;
            continue;
        }
        if (n + space + 1 >= sizeof sentence) goto too_long;
        if (space) sentence[n++] = ' ';
        space = 0;
        sentence[n++] = s[i];
    }
    return submit(sentence,n,start);
too_long:
    fprintf(stderr,"line %zu: sentence exceeds 1024 bytes\n",start);
    return 1;
}

/* File, stdin and --eval share one scanner. Preserve line-oriented sources
   when no explicit full stops occur outside comments. */
int compile_source(FILE *in, const char *source) {
    size_t used = 0, cap = 4096;
    char *text = malloc(cap);
    int comment = 0, delimited = 0, in_dquote = 0;
    /* Preserve original case for the C symbol token (index 2) in extern-fn/bartu_fancu. */
    int tok_idx = 0, in_tok = 0, in_ffi_decl = 0;
    char tok0[16] = {0};
    size_t tok0_len = 0;
    if (!text) { perror("source"); return 1; }
    for (;;) {
        int c = in ? fgetc(in) : (*source ? (unsigned char)*source++ : EOF);
        if (c == EOF) break;
        if (!c) { free(text); fputs("Error: NUL in source\n",stderr); return 1; }
        if (!in_dquote && c == '#') comment = 1;
        if (c == '\n') {
            comment = 0;
            tok_idx = 0; in_tok = 0; in_ffi_decl = 0; tok0_len = 0; tok0[0] = 0;
        }
        if (comment) continue;
        int prev_dquote = in_dquote;
        if (c == '"' && (!in_dquote || !used || text[used - 1] != '\\')) {
            in_dquote = !in_dquote;
        } else if (c == '"' && in_dquote && used >= 2 && text[used - 1] == '\\' && text[used - 2] == '\\') {
            /* Escaped backslash before closing quote: \\" */
            size_t bs = 0;
            for (size_t k = used; k > 0 && text[k - 1] == '\\'; --k) ++bs;
            if (bs % 2 == 0) in_dquote = 0;
        }
        int keep_case = prev_dquote || c == '"';
        if (!keep_case) {
            if (isspace((unsigned char)c)) {
                if (in_tok) {
                    if (tok_idx == 0) {
                        tok0[tok0_len] = 0;
                        if (!strcmp(tok0, "extern-fn") || !strcmp(tok0, "bartu_fancu"))
                            in_ffi_decl = 1;
                    }
                    in_tok = 0;
                    ++tok_idx;
                }
            } else if (c == '.' && tok_idx >= 3) {
                tok_idx = 0; in_tok = 0; in_ffi_decl = 0; tok0_len = 0; tok0[0] = 0;
            } else {
                in_tok = 1;
                if (tok_idx == 0 && tok0_len + 1 < sizeof tok0)
                    tok0[tok0_len++] = (char)tolower((unsigned char)c);
                if (in_ffi_decl && tok_idx == 2)
                    keep_case = 1;
            }
        }
        if (used+1 == cap) {
            char *next = cap > (size_t)-1 / 2 ? NULL : realloc(text,cap*2);
            if (!next) { free(text); fputs("Error: source too large\n",stderr); return 1; }
            text = next;
            cap *= 2;
        }
        text[used++] = keep_case ? (char)c : (char)tolower((unsigned char)c);
    }
    if (in && ferror(in)) { free(text); perror("read"); return 1; }
    text[used] = 0;
    if (!lang_is_default()) {
        char *rewritten = lang_rewrite_source(text);
        if (!rewritten) { free(text); fputs("Error: out of memory rewriting source\n",stderr); return 1; }
        free(text);
        text = rewritten;
        used = strlen(text);
    }
    in_dquote = 0;
    for (size_t i = 0; i < used; ++i) {
        if (text[i] == '"') { in_dquote = !in_dquote; continue; }
        if (!in_dquote && stop(text,i)) { delimited = 1; break; }
    }
    int result = scan(text,delimited);
    free(text);
    return result;
}
