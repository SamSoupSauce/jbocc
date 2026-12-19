#include <stdio.h>
#include <string.h>
#include "compiler.h"

char messages[MAX_CODE][128];

const char *compile_print(char **w, int n) {
    if (n < 5 || strcmp(w[2], "lu") || strcmp(w[n-1], "li'u"))
        return "expected mi cusku lu ... li'u";
    if (count == MAX_CODE) return "program exceeds 4096 instructions";
    char *out = messages[count];
    if (english) {
        const char *unsupported = "unsupported English translation: use mi or do, a supported predicate and mi, do or ti";
        if (n != 7) return unsupported;
        int x = lookup(w[3], terms, 2), y = lookup(w[5], terms, 3);
        int v = lookup(w[4], verbs, BASE);
        if (x < 0 || y < 0 || v < 0) return unsupported;
        const char *actions[BASE] = {
            [PRAMI]="love", [NELCI]="like", [CITKA]="eat",
            [PENDO]=x ? "are a friend of" : "am a friend of"
        };
        const char *object = y == 2 ? "this" : x == y ? (x ? "yourself" : "myself") : (y ? "you" : "me");
        snprintf(out, sizeof messages[0], "%s %s %s.", x ? "You" : "I", actions[v], object);
    } else {
        /* Keep printed words safe to embed verbatim in a generated C string. */
        size_t used = 0;
        for (int i = 3; i < n-1; ++i) {
            if (strspn(w[i], "abcdefghijklmnopqrstuvwxyz'") != strlen(w[i]) ||
                !strcmp(w[i], "lu") || !strcmp(w[i], "li'u"))
                return "expected plain Lojban words without nested quotes";
            if (used + (i > 3) + strlen(w[i]) >= sizeof messages[0])
                return "quoted text exceeds 127 characters";
            if (i > 3) out[used++] = ' ';
            strcpy(out + used, w[i]);
            used += strlen(w[i]);
        }
    }
    code[count++] = (Instruction){PRINT, 0, 0, 0};
    return NULL;
}
