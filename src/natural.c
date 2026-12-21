#include <string.h>
#include "compiler.h"
#include "cmavo.h"
#include "gismu.h"

typedef struct { int modifier, head; } Tanru;
typedef struct { int polarity, conversion, scalar; } Operators;

static const char *sentence(char **w, int n) {
    if (n >= 2 && !strcmp(w[0], "mi") && !strcmp(w[1], "cusku"))
        return compile_print(w, n);
    int i = 0;
    int ask = !strcmp(w[i], "xu");
    i += ask;
    int x = lookup(w[i++], terms, MA+1);
    if (x < 0) return "expected a subject such as mi";
    Operators op = {-1,-1,-1};
    op.polarity = lookup(w[i], polarity, NA_COUNT);
    if (op.polarity >= 0) i++;
    op.scalar = lookup(w[i], scalar, SCALE_COUNT);
    if (op.scalar >= 0) i++;
    op.conversion = lookup(w[i], conversion, SE_COUNT);
    if (op.conversion >= 0) i++;
    Tanru t = {-1, lookup(w[i], verbs, BASE)};
    if (t.head < 0)
        return lookup(w[i], roots, 1342) >= 0 ? "catalog root has no executable definition" :
               "expected a supported predicate (prami, pendo, nelci, citka, dunda, zvati, ponse, djuno, zgana, tavla)";
    i++;
    int next = lookup(w[i], verbs, BASE);
    if (next >= 0) {
        if (op.conversion >= 0 || op.scalar >= 0)
            return "conversion or scalar prefix on a tanru unit is unsupported";
        t.modifier = t.head;
        t.head = next;
        i++;
    }
    int linked = !strcmp(w[i], "be");
    i += linked;
    int y = lookup(w[i++], terms, MA+1);
    if (y < 0) return "expected one object after the selbri or be";
    if (linked && !strcmp(w[i], "be'o")) i++;
    if (i != n) return "unexpected text after object";
    if (op.conversion == SE_SE) { int temp = x; x = y; y = temp; }
    int verb = t.modifier < 0 ? t.head : BASE + BASE*t.modifier + t.head;
    if (op.polarity == NA_NEGATE) verb += POLARITY_STRIDE;
    if (op.scalar > JEhA) verb += op.scalar * SCALE_STRIDE;
    if (op.conversion > SE_SE) verb += op.conversion * CONV_STRIDE;
    if (x == MA && y == MA) return "only one ma is supported";
    int find = x == MA || y == MA;
    if (ask && find) return "use either xu or ma";
    if (!reserve_instruction()) return "instruction storage exhausted";
    code[count++] = (Instruction){ask ? ASK : find ? FIND : ASSERT, verb, x, y};
    return NULL;
}

const char *natural(char *line, const char *sep) {
    char *words[16];
    int n = 0, separator = 0;
    for (char *p = strtok(line, sep); p; p = strtok(NULL, sep)) {
        if (!strcmp(p, ".i")) {
            if (!n && separator) return "empty sentence";
            if (n) {
                words[n] = "";
                const char *error = sentence(words, n);
                if (error) return error;
            }
            separator = 1;
            n = 0;
        } else {
            if (n >= 15) return "too many words in sentence";
            words[n++] = p;
        }
    }
    words[n] = "";
    return n ? sentence(words, n) : separator ? "expected sentence after .i" : NULL;
}
