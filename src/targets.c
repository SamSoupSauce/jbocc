#include <stdio.h>
#include <string.h>
#include "compiler.h"

/* Hosted ABIs call puts once for the entire precomputed output. */
static int lines;
static void string_line(const char *line) {
    if (lines++) puts("    .byte 10");
    /* The parser permits only plain words, punctuation from templates and spaces. */
    printf("    .ascii \"%s\"\n", line);
}

int emit_target(const char *target) {
    if (!target || !strcmp(target, "linux-x64") || !strcmp(target, "linux-riscv")) {
        emit_linux(target && !strcmp(target, "linux-riscv"));
        return 0;
    }
    const char *names[] = {"linux-arm64", "macos-x64", "macos-arm64",
                           "windows-x64", "windows-arm64"};
    int id = lookup(target, names, 5);
    if (id < 0) {
        fprintf(stderr, "unknown assembly target: %s\n", target);
        return 2;
    }
    int arm = id % 2 == 0, mac = id == 1 || id == 2, win = id >= 3;
    puts(mac ? ".section __TEXT,__const" : win ? ".section .rdata,\"dr\"" : ".section .rodata");
    puts("Loutput:");
    execute(0, string_line);
    puts("    .byte 0\n.text\n.p2align 2");
    puts(mac ? ".globl _main\n_main:" : ".globl main\nmain:");
    if (arm) {
        if (lines) {
            puts("    stp x29, x30, [sp, #-16]!\n    mov x29, sp");
            puts(mac ? "    adrp x0, Loutput@PAGE\n    add x0, x0, Loutput@PAGEOFF\n    bl _puts"
                     : "    adrp x0, Loutput\n    add x0, x0, :lo12:Loutput\n    bl puts");
            puts("    ldp x29, x30, [sp], #16");
        }
        puts("    mov w0, #0\n    ret");
    } else {
        if (lines) {
            /* Win64 requires 32 bytes of shadow space plus alignment. */
            int frame = win ? 40 : 8;
            printf("    subq $%d, %%rsp\n    leaq Loutput(%%rip), %s\n    call %s\n    addq $%d, %%rsp\n",
                   frame, win ? "%rcx" : "%rdi", mac ? "_puts" : "puts", frame);
        }
        puts("    xorl %eax, %eax\n    ret");
    }
    if (!mac && !win) puts(".section .note.GNU-stack,\"\",%progbits");
    return 0;
}
