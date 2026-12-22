#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "compiler.h"

/* Recursive descent for the custom "test" directive. */
typedef struct { char word[32]; const char *cursor; } Lexer;
enum { FALSE_NODE, TRUE_NODE, NEG, AND, OR, FACT };
typedef struct { int kind, left, right, verb; } Node;
static Node nodes[65536];
static size_t used;
static const char *problem;

static void advance(Lexer *l) {
    const char *s = l->cursor;
    while (isspace((unsigned char)*s)) s++;
    size_t n = (*s == '(' || *s == ')') ? 1 : strcspn(s, "() \t\r\n\v\f");
    l->cursor = s + n;
    if (n >= sizeof l->word) n = sizeof l->word - 1;
    memcpy(l->word, s, n);
    l->word[n] = 0;
}

static int fail(const char *msg) {
    if (!problem) problem = msg;
    return -1;
}

static int expression(Lexer *l, int depth) {
    if (depth > 64) return fail("expression exceeds 64 levels");
    if (!strcmp(l->word, "(")) {
        advance(l);
        int id = expression(l, depth + 1);
        if (strcmp(l->word, ")")) return fail("expected closing parenthesis");
        advance(l);
        return id;
    }
    const char *keys[] = {"false","true","na","je","ja"};
    int kind = lookup(l->word, keys, 5);
    if (kind < 0) {
        if (!strcmp(l->word, "jitfa")) kind = FALSE_NODE;
        else if (!strcmp(l->word, "jetnu")) kind = TRUE_NODE;
    }
    Node node = {kind, 0, 0, 0};
    if (kind < 0) {
        node.kind = FACT;
        node.left = lookup(l->word, terms, MA);
        if (node.left < 0) return fail("expected true, false, na, je, ja or a ground fact");
        advance(l);
        node.verb = lookup(l->word, verbs, BASE);
        if (node.verb < 0) return fail("expected a known predicate in test");
        advance(l);
        node.right = lookup(l->word, terms, MA);
        if (node.right < 0) return fail("expected a concrete object in test");
        advance(l);
    } else {
        advance(l);
        if (kind >= NEG) node.left = expression(l, depth + 1);
        if (!problem && kind >= AND) node.right = expression(l, depth + 1);
    }
    if (problem) return -1;
    if (used == sizeof nodes / sizeof *nodes) return fail("expression storage exhausted");
    nodes[used] = node;
    return (int)used++;
}

const char *compile_test(const char *line) {
    Lexer l = {{0}, line};
    advance(&l);
    int root = expression(&l, 1);
    if (problem) return problem;
    if (*l.word) return "unexpected text after expression";
    if (!reserve_instruction()) return "instruction storage exhausted";
    code[count++] = (Instruction){TEST, 0, root, 0};
    return NULL;
}

int eval_test(int id, const unsigned char *facts) {
    Node n = nodes[id];
    switch (n.kind) {
    case FACT: return facts[(n.verb * MA + n.left) * MA + n.right] != 0;
    case NEG: return !eval_test(n.left, facts);
    case AND: return eval_test(n.left, facts) && eval_test(n.right, facts);
    case OR: return eval_test(n.left, facts) || eval_test(n.right, facts);
    default: return n.kind == TRUE_NODE;
    }
}

/* Straight-line programs have no runtime inputs. Pack their output into
   one read-only buffer. Escape nonprintable and assembler-special bytes. */
static int has_output;
static size_t output_bytes;
static void emit_line(const char *line) {
    if (!has_output) asm_line(".section .rodata\n.Loutput:");
    has_output = 1;
    output_bytes += strlen(line) + 1;
    fputs("    .ascii \"", assembly);
    for (const unsigned char *p = (const unsigned char *)line; *p; ++p) {
        if (*p < 32 || *p > 126 || *p == '"' || *p == '\\')
            fprintf(assembly, "\\%03o", (unsigned)*p);
        else fputc(*p, assembly);
    }
    asm_line("\\n\"");
}

void emit_linux(int riscv) {
    execute(0, emit_line);
    if (has_output && !riscv) asm_line(".set length, . - .Loutput\n");
    asm_line(".text\n.globl _start\n.type _start, @function\n_start:");
    if (riscv) {
        if (has_output) {
            fprintf(assembly, "    lla a1, .Loutput\n    li a2, %zu\n", output_bytes);
            asm_line(".Lwrite:\n"
                 "    li a0, 1\n"
                 "    li a7, 64\n"
                 "    ecall\n"
                 "    li t0, -4\n"
                 "    beq a0, t0, .Lwrite\n"
                 "    blez a0, .Lerror\n"
                 "    add a1, a1, a0\n"
                 "    sub a2, a2, a0\n"
                 "    bnez a2, .Lwrite");
        }
        asm_line("    li a0, 0\n"
             ".Lexit:\n"
             "    li a7, 93\n"
             "    ecall");
        if (has_output) asm_line(".Lerror:\n    li a0, 1\n    j .Lexit");
        asm_line(".size _start, . - _start\n.section .note.GNU-stack,\"\",@progbits");
        return;
    }
    if (has_output) {
        asm_line("    leaq .Loutput(%rip), %rsi\n"
             "    movl $length, %edx\n"
             "    movl $1, %edi\n"
             ".Lwrite:\n"
             "    movl $1, %eax\n"
             "    syscall\n"
             "    cmpq $-4, %rax\n"
             "    je .Lwrite\n"
             "    testq %rax, %rax\n"
             "    jle .Lexit\n"
             "    addq %rax, %rsi\n"
             "    subq %rax, %rdx\n"
             "    jne .Lwrite");
    }
    /* edi is still 1 on a failed write. */
    asm_line("    xorl %edi, %edi\n"
         ".Lexit:\n"
         "    movl $60, %eax\n"
         "    syscall\n"
         ".size _start, . - _start\n"
         ".section .note.GNU-stack,\"\",@progbits");
}
