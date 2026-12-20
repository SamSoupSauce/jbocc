#include "compiler.h"
#include <string.h>

/* Bare-metal Xtensa LX106 backend for ESP8266 (e.g., Freenove ESP8266 Dev Board).
   Uses Call0 calling convention, UART0 (0x60000000), GPIO (0x60000300),
   WDT (0x60000900), and ROM ets_delay_us (0x40002ecc). */
static size_t e8266_bytes;
static unsigned e8266_strings;

static void e8266_ascii(const char *text) {
    size_t n = strlen(text) + 2;
    if (e8266_bytes > 65536) return;
    e8266_bytes += n;
    fputs("    .ascii \"", assembly);
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p < 32 || *p > 126 || *p == '"' || *p == '\\')
            fprintf(assembly, "\\%03o", (unsigned)*p);
        else fputc(*p, assembly);
    }
    asm_line("\\r\\n\"");
}

static void e8266_reg_write(unsigned addr, unsigned val) {
    fprintf(assembly, "    movi a2, 0x%x\n    movi a3, 0x%x\n    s32i a3, a2, 0\n", addr, val);
}

static void e8266_startup(void) {
    /* Set stack pointer and disable hardware WDT (0x60000900). */
    asm_line(".text\n"
             ".align 4\n"
             ".literal_position\n"
             ".globl _start\n"
             "_start:\n"
             "    movi a1, 0x3ffff000\n"
             "    movi a2, 0x60000900\n"
             "    movi a3, 0\n"
             "    s32i a3, a2, 0");
}

static void e8266_idle(void) {
    asm_line(".Lidle:\n    waiti 0\n    j .Lidle");
}

static void e8266_uart_helper(void) {
    asm_line(".align 4\n"
             ".literal_position\n"
             ".Luart:\n"
             "    movi a3, 0x60000000\n"
             ".Lu_next:\n"
             "    l8ui a2, a12, 0\n"
             "    beqz a2, .Lu_done\n"
             ".Lu_wait:\n"
             "    l32i a4, a3, 0x1c\n"
             "    extui a4, a4, 16, 8\n"
             "    bnez a4, .Lu_wait\n"
             "    s32i a2, a3, 0\n"
             "    addi a12, a12, 1\n"
             "    j .Lu_next\n"
             ".Lu_done:\n"
             "    ret");
}

static void e8266_inline_uart(const char *text) {
    fprintf(assembly, "    .pushsection .data\n.Lmsg%u:\n", e8266_strings);
    e8266_ascii(text);
    asm_line("    .byte 0\n    .balign 4\n    .popsection");
    fprintf(assembly, "    movi a12, .Lmsg%u\n    call0 .Luart\n", e8266_strings++);
}

static void e8266_emit_device(Instruction ins) {
    if (ins.op == REPEAT_BEGIN) { asm_line(".Lrepeat:"); return; }
    if (ins.op == REPEAT_END) { asm_line("    j .Lrepeat"); return; }
    if (ins.op == WAIT_MS) {
        if (ins.x)
            fprintf(assembly, "    movi a2, %d\n    movi a3, 0x40002ecc\n    callx0 a3\n", ins.x * 1000);
        return;
    }
    int pin = ins.x;
    unsigned bit = 1u << (pin & 15);
    if (ins.op == PIN_OUT) {
        e8266_reg_write(0x60000308u, bit); /* GPIO_OUT_W1TC */
        e8266_reg_write(0x60000310u, bit); /* GPIO_ENABLE_W1TS */
    } else if (ins.op == PIN_HIGH) {
        e8266_reg_write(0x60000304u, bit); /* GPIO_OUT_W1TS */
    } else if (ins.op == PIN_LOW) {
        e8266_reg_write(0x60000308u, bit); /* GPIO_OUT_W1TC */
    }
}

int emit_esp8266(void) {
    e8266_bytes = 0;
    e8266_strings = 0;
    if (has_device_ops) {
        e8266_startup();
        execute_stream(0, e8266_inline_uart, e8266_emit_device);
        if (code[count - 1].op != REPEAT_END) e8266_idle();
        if (e8266_strings) e8266_uart_helper();
    } else {
        asm_line(".data\n.Lmessage:");
        execute(0, e8266_ascii);
        asm_line("    .byte 0\n    .balign 4");
        e8266_startup();
        asm_line("    movi a12, .Lmessage\n    call0 .Luart");
        e8266_idle();
        e8266_uart_helper();
    }
    if (e8266_bytes > 65536) {
        fputs("Error: ESP8266 UART payload exceeds 64 KiB\n", stderr);
        return 1;
    }
    return 0;
}
