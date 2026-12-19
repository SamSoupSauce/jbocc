#include "compiler.h"
#include <string.h>

/* ROM-loaded SRAM program, no C startup or stack. UART0 inherits the
   ROM console configuration. See ESP-IDF esp32c3 uart_reg.h and rtc_cntl_reg.h. */
static size_t bytes;
static void uart_line(const char *text) {
    size_t n = strlen(text) + 2;
    if (bytes > 65536) return;
    bytes += n;
    fputs("    .ascii \"", assembly);
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p < 32 || *p > 126 || *p == '"' || *p == '\\')
            fprintf(assembly,"\\%03o",(unsigned)*p);
        else fputc(*p, assembly);
    }
    asm_line("\\r\\n\"");
}

int emit_esp32c3(void) {
    asm_line(".option norelax\n.data\n.Lmessage:");
    execute(0, uart_line);
    if (bytes > 65536) {
        fputs("Error: ESP32-C3 UART payload exceeds 64 KiB\n", stderr);
        return 1;
    }
    asm_line("    .byte 0\n    .balign 4\n.text\n.globl _start\n_start:\n"
             "    li t0, 0x60008000\n"
             "    li t1, 0x50d83aa1\n"
             "    sw t1, 0xa8(t0)\n"
             "    lw t1, 0x90(t0)\n"
             "    slli t1, t1, 1\n"
             "    srli t1, t1, 1\n"
             "    sw t1, 0x90(t0)\n"
             "    sw zero, 0xa8(t0)\n"
             "    li t0, 0x60000000\n"
             "    lla t1, .Lmessage\n"
             ".Lnext:\n"
             "    lbu t2, 0(t1)\n"
             "    beqz t2, .Lidle\n"
             ".Lwait:\n"
             "    lw a0, 0x1c(t0)\n"
             "    srli a0, a0, 16\n"
             "    andi a0, a0, 0x3ff\n"
             "    bnez a0, .Lwait\n"
             "    sw t2, 0(t0)\n"
             "    addi t1, t1, 1\n"
             "    j .Lnext\n"
             ".Lidle:\n"
             "    wfi\n"
             "    j .Lidle\n"
             "    .balign 4");
    return 0;
}
