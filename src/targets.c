#include <stdio.h>
#include <string.h>
#include "compiler.h"

/* Hosted ABIs call puts once for the entire precomputed output. */
static int lines;
static void string_line(const char *line) {
    if (lines++) asm_line("    .byte 10");
    /* The parser permits only plain words, punctuation from templates and spaces. */
    fprintf(assembly, "    .ascii \"%s\"\n", line);
}

static const char *names[] = {"linux-arm64", "macos-x64", "macos-arm64",
                              "windows-x64", "windows-arm64", "linux-x64", "linux-riscv", "esp32-c3"};

void print_targets(void) {
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) puts(names[i]);
}

const char *host_target(void) {
#if defined(_WIN32) && (defined(_M_ARM64) || defined(__aarch64__))
    return "windows-arm64";
#elif defined(_WIN32) && (defined(_M_X64) || defined(__x86_64__))
    return "windows-x64";
#elif defined(__APPLE__) && defined(__aarch64__)
    return "macos-arm64";
#elif defined(__APPLE__) && defined(__x86_64__)
    return "macos-x64";
#elif defined(__linux__) && defined(__aarch64__)
    return "linux-arm64";
#elif defined(__linux__) && defined(__riscv) && __riscv_xlen == 64
    return "linux-riscv";
#elif defined(__linux__) && defined(__x86_64__)
    return "linux-x64";
#else
    return NULL;
#endif
}

const char *target_triple(const char *target) {
    static const char *triples[] = {
        "aarch64-linux-gnu", "x86_64-apple-darwin", "arm64-apple-darwin",
        "x86_64-pc-windows-msvc", "aarch64-pc-windows-msvc",
        "x86_64-linux-gnu", "riscv64-linux-gnu", "riscv32-unknown-elf"
    };
    int i = lookup(target, names, 8);
    return i < 0 ? NULL : triples[i];
}

int emit_target(const char *target) {
    if (target && !strcmp(target, "esp32-c3")) return emit_esp32c3();
    if (!target) target = host_target();
    if (!target) {
        fputs("Error: unsupported host, specify --target NAME\n", stderr);
        return 2;
    }
    if (!strcmp(target, "linux-x64") || !strcmp(target, "linux-riscv")) {
        emit_linux(!strcmp(target, "linux-riscv"));
        return 0;
    }
    int id = lookup(target, names, 5);
    if (id < 0) {
        fprintf(stderr, "unknown assembly target: %s\n", target);
        return 2;
    }
    int arm = id % 2 == 0, mac = id == 1 || id == 2, win = id >= 3;
    asm_line(mac ? ".section __TEXT,__const" : win ? ".section .rdata,\"dr\"" : ".section .rodata");
    asm_line("Loutput:");
    execute(0, string_line);
    asm_line("    .byte 0\n.text\n.p2align 2");
    asm_line(mac ? ".globl _main\n_main:" : ".globl main\nmain:");
    if (arm) {
        if (lines) {
            asm_line("    stp x29, x30, [sp, #-16]!\n    mov x29, sp");
            asm_line(mac ? "    adrp x0, Loutput@PAGE\n    add x0, x0, Loutput@PAGEOFF\n    bl _puts"
                     : "    adrp x0, Loutput\n    add x0, x0, :lo12:Loutput\n    bl puts");
            asm_line("    ldp x29, x30, [sp], #16");
        }
        asm_line("    mov w0, #0\n    ret");
    } else {
        if (lines) {
            /* Win64 requires 32 bytes of shadow space plus alignment. */
            int frame = win ? 40 : 8;
            fprintf(assembly, "    subq $%d, %%rsp\n    leaq Loutput(%%rip), %s\n    call %s\n    addq $%d, %%rsp\n",
                   frame, win ? "%rcx" : "%rdi", mac ? "_puts" : "puts", frame);
        }
        asm_line("    xorl %eax, %eax\n    ret");
    }
    if (!mac && !win) asm_line(".section .note.GNU-stack,\"\",%progbits");
    return 0;
}
