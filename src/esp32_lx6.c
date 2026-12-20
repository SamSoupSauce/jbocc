#include "compiler.h"
#include <string.h>

/* ROM-loaded Xtensa LX6 SRAM program for ESP32-WROOM-32 (2.4 GHz Wi-Fi/BT).
   Uses Call0 calling convention, UART0 (0x3ff40000), RTC_CNTL (0x3ff48000),
   TIMG0 (0x3ff5f000), GPIO (0x3ff44000), IO_MUX (0x3ff49000), and ROM
   ets_delay_us (0x40008534). */
static size_t lx6_bytes;
static unsigned lx6_strings;

static void lx6_uart_line(const char *text) {
    size_t n = strlen(text) + 2;
    if (lx6_bytes > 65536) return;
    lx6_bytes += n;
    fputs("    .ascii \"", assembly);
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p < 32 || *p > 126 || *p == '"' || *p == '\\')
            fprintf(assembly, "\\%03o", (unsigned)*p);
        else fputc(*p, assembly);
    }
    asm_line("\\r\\n\"");
}

static void lx6_reg_write(unsigned addr, unsigned val) {
    fprintf(assembly, "    movi a2, 0x%x\n    movi a3, 0x%x\n    s32i a3, a2, 0\n", addr, val);
}

static unsigned lx6_iomux_off(int pin) {
    /* ESP32 IO_MUX register offsets relative to 0x3ff49000. */
    static const unsigned char map[34] = {
        0x44, 0x88, 0x40, 0x84, 0x48, 0x6c, 0x60, 0x64,
        0x68, 0x54, 0x58, 0x5c, 0x34, 0x38, 0x30, 0x3c,
        0x4c, 0x50, 0x70, 0x74, 0x78, 0x7c, 0x80, 0x8c,
        0x90, 0x24, 0x28, 0x2c, 0x00, 0x00, 0x00, 0x00,
        0x1c, 0x20
    };
    return (pin >= 0 && pin < 34) ? map[pin] : 0;
}

static void lx6_startup(void) {
    /* Disable RTC WDT and TIMG0 MWDT0. */
    asm_line(".text\n"
             ".align 4\n"
             ".literal_position\n"
             ".globl _start\n"
             "_start:\n"
             "    movi a1, 0x3ffe0000\n"
             "    movi a2, 0x3ff48000\n"
             "    movi a3, 0x50d83aa1\n"
             "    s32i a3, a2, 0xa4\n"
             "    movi a4, 0\n"
             "    s32i a4, a2, 0x8c\n"
             "    s32i a4, a2, 0xa4\n"
             "    movi a2, 0x3ff5f000\n"
             "    s32i a3, a2, 0x64\n"
             "    s32i a4, a2, 0x48\n"
             "    s32i a4, a2, 0x64");
}

static void lx6_idle(void) {
    asm_line(".Lidle:\n    waiti 0\n    j .Lidle");
}

static void lx6_uart_helper(void) {
    asm_line(".align 4\n"
             ".literal_position\n"
             ".Luart:\n"
             "    movi a3, 0x3ff40000\n"
             ".Luart_next:\n"
             "    l8ui a2, a12, 0\n"
             "    beqz a2, .Luart_done\n"
             ".Luart_wait:\n"
             "    l32i a4, a3, 0x1c\n"
             "    extui a4, a4, 16, 8\n"
             "    bnez a4, .Luart_wait\n"
             "    s32i a2, a3, 0\n"
             "    addi a12, a12, 1\n"
             "    j .Luart_next\n"
             ".Luart_done:\n"
             "    ret");
}

static void lx6_inline_uart(const char *text) {
    fprintf(assembly, "    .pushsection .data\n.Lmsg%u:\n", lx6_strings);
    lx6_uart_line(text);
    asm_line("    .byte 0\n    .balign 4\n    .popsection");
    fprintf(assembly, "    movi a12, .Lmsg%u\n    call0 .Luart\n", lx6_strings++);
}

static void lx6_emit_device(Instruction ins) {
    if (ins.op == REPEAT_BEGIN) { asm_line(".Lrepeat:"); return; }
    if (ins.op == REPEAT_END) { asm_line("    j .Lrepeat"); return; }
    if (ins.op == WAIT_MS) {
        if (ins.x) fprintf(assembly, "    movi a2, %d\n    movi a3, 0x40008534\n    callx0 a3\n", ins.x * 1000);
        return;
    }
    int pin = ins.x;
    unsigned w1ts = pin < 32 ? 0x3ff44008u : 0x3ff44014u;
    unsigned w1tc = pin < 32 ? 0x3ff4400cu : 0x3ff44018u;
    unsigned en_w1ts = pin < 32 ? 0x3ff44024u : 0x3ff44030u;
    unsigned bit = 1u << (pin < 32 ? pin : pin - 32);
    if (ins.op == ANTENNA_MODE) {
        lx6_reg_write(w1tc, bit);
        lx6_reg_write(0x3ff44530u + 4u * (unsigned)pin, 0x100u);
        unsigned off = lx6_iomux_off(pin);
        if (off) lx6_reg_write(0x3ff49000u + off, 0x2800u);
        lx6_reg_write(en_w1ts, bit);
        lx6_reg_write(ins.y ? w1ts : w1tc, bit);
        return;
    }
    if (ins.op == PIN_OUT) {
        lx6_reg_write(w1tc, bit);
        lx6_reg_write(0x3ff44530u + 4u * (unsigned)pin, 0x100u);
        unsigned off = lx6_iomux_off(pin);
        if (off) lx6_reg_write(0x3ff49000u + off, 0x2800u);
        lx6_reg_write(en_w1ts, bit);
    } else {
        lx6_reg_write(ins.op == PIN_HIGH ? w1ts : w1tc, bit);
    }
}

int emit_esp32_lx6(void) {
    lx6_bytes = 0;
    lx6_strings = 0;
    if (has_device_ops) {
        if (count > 1024) {
            fputs("Error: ESP32 device program exceeds 1024 instructions\n", stderr);
            return 1;
        }
        lx6_startup();
        execute_stream(0, lx6_inline_uart, lx6_emit_device);
        if (code[count - 1].op != REPEAT_END) lx6_idle();
        if (lx6_strings) lx6_uart_helper();
    } else {
        asm_line(".data\n.Lmessage:");
        execute(0, lx6_uart_line);
        asm_line("    .byte 0\n    .balign 4");
        lx6_startup();
        asm_line("    movi a12, .Lmessage\n    call0 .Luart");
        lx6_idle();
        lx6_uart_helper();
    }
    if (lx6_bytes > 65536) {
        fputs("Error: ESP32 UART payload exceeds 64 KiB\n", stderr);
        return 1;
    }
    return 0;
}
