#ifndef LOJBAN_COMPILER_H
#define LOJBAN_COMPILER_H

#include <stddef.h>
#include <stdio.h>
#include "brivla.h"

enum { ASSERT, ASK, FIND, TEST, PRINT, ENTER, LEAVE, PIN_OUT, PIN_HIGH, PIN_LOW, WAIT_MS, REPEAT_BEGIN, REPEAT_END };
enum { MA = 5, MAX_CODE = 4096 };
typedef struct { int op, verb, x, y; } Instruction;

extern const char *terms[MA + 1];
extern Instruction *code;
extern size_t count;
extern int english;
extern char (*messages)[128];
int reserve_instruction(void);
const char *compile_sentence(char *text, size_t line);
int compile_source(FILE *in, const char *source);
const char *compile_print(char **words, int n);

int lookup(const char *word, const char **list, int n);
const char *natural(char *line, const char *sep);
int in_function(void);
const char *function_line(const char *line);
int math_line(const char *line);
const char *compile_math(const char *line, size_t depth);
void math_leave(size_t level);
const char *compile_test(const char *line);
extern int has_device_ops;
void execute_stream(int emit, void (*line)(const char *), void (*device)(Instruction));
void execute(int emit, void (*line)(const char *));
int eval_test(int id, const unsigned char *facts);
extern FILE *assembly;
void asm_line(const char *text);
const char *host_target(void);
const char *target_triple(const char *target);
enum Stage { ASSEMBLY, OBJECT, LINK };
int drive(enum Stage stage, const char *target, const char *input,
          const char *output, int object_input);
int same_file(const char *a, const char *b);
void print_targets(void);
int emit_esp32c3(void);
int emit_target(const char *target);
void emit_linux(int riscv);
int emit_wasm(const char *path);

#endif
