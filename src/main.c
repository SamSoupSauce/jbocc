#include "argparse.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compiler.h"
const char *verbs[BASE] = {
    [PRAMI]="prami", [PENDO]="pendo", [NELCI]="nelci", [CITKA]="citka"
};
static const char *ops[] = {"ASSERT", "ASK", "FIND"};
const char *terms[] = {"mi","do","ti","ta","tu","ma"};
Instruction code[MAX_CODE];
size_t count;

int lookup(const char *word, const char **list, int n) {
    for (int i = 0; i < n; i++)
        if (!strcmp(word, list[i])) return i;
    return -1;
}

static int asm_mode;
static const char *wasm_path;
static size_t opening[64], depth;
static size_t line_number;
static const char *scope_marker(int op) {
    if (count == MAX_CODE) return "program exceeds 4096 instructions";
    if (op == ENTER) {
        if (depth == 64) return "scope depth exceeds 64";
        opening[depth++] = line_number;
    } else {
        if (!depth) return "unmatched tu'u";
        --depth;
    }
    code[count++] = (Instruction){op, 0, 0, 0};
    return NULL;
}
int english;
static const char *compile_line(char *line) {
    line[strcspn(line, "#")] = 0;
    for (char *p = line; *p; p++) *p = (char)tolower((unsigned char)*p);
    const char *sep = " \t\r\n";
    line += strspn(line, sep);
    size_t len = strlen(line);
    while (len && isspace((unsigned char)line[len-1])) line[--len] = 0;
    if (!strcmp(line, "tu'e")) return scope_marker(ENTER);
    if (!strcmp(line, "tu'u")) return scope_marker(LEAVE);
    if (!strncmp(line, "test", 4) && (!line[4] || isspace((unsigned char)line[4])))
        return (asm_mode || wasm_path) ? compile_test(line + 4) : "test requires --asm or --wasm";
    return natural(line, sep);
}

static void print_line(const char *line) { puts(line); }

void execute(int emit, void (*line)(const char *)) {
    /* Each binding records the first visible scope that asserted it. */
    unsigned char facts[RELATIONS * MA * MA] = {0};
    unsigned char level = 1;
    for (size_t i = 0; i < count; i++) {
        Instruction ins = code[i];
        int v = ins.verb, x = ins.x, y = ins.y;
        if (ins.op == ENTER || ins.op == LEAVE) {
            if (emit) puts(ins.op == ENTER ? "ENTER" : "LEAVE");
            if (ins.op == ENTER) ++level;
            else {
                for (size_t j = 0; j < sizeof facts; ++j)
                    if (facts[j] == level) facts[j] = 0;
                --level;
            }
            continue;
        }
        if (ins.op == PRINT) {
            if (emit) printf("PRINT ");
            line(messages[i]);
            continue;
        }
        if (ins.op == TEST) {
            line(eval_test(x, facts) ? "true" : "false");
            continue;
        }
        if (emit) {
            printf("%s ", ops[ins.op]);
            if (v >= POSITIVE) { printf("na "); v -= POSITIVE; }
            if (v >= BASE) { v -= BASE; printf("%s ", verbs[v / BASE]); v %= BASE; }
            printf("%s(%s, %s)\n", verbs[v], terms[x], terms[y]);
        } else if (ins.op == ASSERT) {
            unsigned char *owner = &facts[(v * MA + x) * MA + y];
            if (!*owner) *owner = level;
        } else if (ins.op == ASK) {
            line(facts[(v * MA + x) * MA + y] ? "yes" : "unknown");
        } else {
            char result[128] = "unknown";
            int found = 0;
            for (int k = 0; k < MA; k++) {
                if (facts[(v * MA + (x == MA ? k : x)) * MA + (y == MA ? k : y)]) {
                    if (!found) strcpy(result, "ma = ");
                    else strcat(result, ", ");
                    strcat(result, terms[k]);
                    found = 1;
                }
            }
            line(result);
        }
    }
}

int main(int argc, char **argv) {
    int emit = 0;
    const char *target = NULL;
    const char *usage[] = {"jbocc [-e|--english] [--emit|-S [--target NAME]|--wasm FILE] [file]", NULL};
    struct argparse_option options[] = {
        OPT_HELP(),
        OPT_BOOLEAN('e', "english", &english, "translate printed quotes into English", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN(0, "emit", &emit, "show instructions", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN('S', "asm", &asm_mode, "emit assembly (default linux-x64)", NULL, 0, OPT_NONEG),
        OPT_STRING(0, "target", &target, "linux-riscv (RV64GC), or linux, macos, windows with -x64 or -arm64", NULL, 0, 0),
        OPT_STRING(0, "wasm", &wasm_path, "write a portable WebAssembly module", NULL, 0, 0),
        OPT_END()
    };
    struct argparse parser;
    argparse_init(&parser, options, usage, 0);
    argparse_describe(&parser, "Read from standard input when no file is supplied.", NULL);
    const char **args = calloc((size_t)argc + 1, sizeof *args);
    if (!args) { perror("arguments"); return 1; }
    for (int i = 0; i < argc; i++) args[i] = argv[i];
    int files = argparse_parse(&parser, argc, args);
    const char *path = files == 1 ? args[0] : NULL;
    free(args);
    if ((!!emit + !!asm_mode + !!wasm_path > 1) || (target && !asm_mode) || files > 1) {
        fprintf(stderr, "%s\n", files > 1 ? "expected at most one file" :
                "select one output mode and use --target only with -S");
        return 2;
    }
    FILE *in = path ? fopen(path, "r") : stdin;
    if (!in) { perror(path); return 1; }
    char line[1026];

    while (fgets(line, sizeof line, in)) {
        line_number++;
        const char *error = strcspn(line, "\n") > 1024 ?
            "line exceeds 1024 bytes" : compile_line(line);
        if (error) {
            fprintf(stderr, "line %zu: %s\n", line_number, error);
            if (in != stdin) fclose(in);
            return 1;
        }
    }
    if (ferror(in)) { perror("read"); return 1; }
    if (in != stdin) fclose(in);
    if (depth) {
        fprintf(stderr, "line %zu: missing tu'u for tu'e\n", opening[depth-1]);
        return 1;
    }
    if (wasm_path) return emit_wasm(wasm_path);
    if (asm_mode) return emit_target(target);
    else execute(emit, print_line);
    return 0;
}
