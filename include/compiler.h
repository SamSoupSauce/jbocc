#ifndef LOJBAN_COMPILER_H
#define LOJBAN_COMPILER_H

#include <stddef.h>
#include "brivla.h"

enum { ASSERT, ASK, FIND, TEST, PRINT, ENTER, LEAVE };
enum { MA = 5, MAX_CODE = 4096 };
typedef struct { int op, verb, x, y; } Instruction;

extern const char *terms[MA + 1];
extern Instruction code[MAX_CODE];
extern size_t count;
extern int english;
extern char messages[MAX_CODE][128];
const char *compile_print(char **words, int n);

int lookup(const char *word, const char **list, int n);
const char *natural(char *line, const char *sep);
const char *compile_test(const char *line);
void execute(int emit, void (*line)(const char *));
int eval_test(int id, const unsigned char *facts);
void print_targets(void);
int emit_target(const char *target);
void emit_linux(int riscv);
int emit_wasm(const char *path);

#endif
