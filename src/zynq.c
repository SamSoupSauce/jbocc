#include "compiler.h"
#include <string.h>

/* Bare-metal ARMv7-A (Cortex-A9) backend for the 7010 AD9363 SDR board
   (Xilinx XC7Z010CLG400 + AD9363ABCZ, 512MB DDR3, 32MB QSPI).
   Uses PS7 UART0 (0xe0000000), XGPIOPS (0xe000a000), and PS7 SPI0 (0xe0006000)
   for AD9363 transceiver control. */
static size_t z_bytes;
static unsigned z_strings;

static void z_ascii(const char *text) {
    size_t n = strlen(text) + 2;
    if (z_bytes > 65536) return;
    z_bytes += n;
    fputs("    .ascii \"", assembly);
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p < 32 || *p > 126 || *p == '"' || *p == '\\')
            fprintf(assembly, "\\%03o", (unsigned)*p);
        else fputc(*p, assembly);
    }
    asm_line("\\r\\n\"");
}

static void z_startup(void) {
    asm_line(".syntax unified\n"
             ".cpu cortex-a9\n"
             ".arm\n"
             ".text\n"
             ".align 2\n"
             ".globl _start\n"
             "_start:\n"
             "    ldr sp, =0x00100000\n"
             "    ldr r0, =0xe0000000\n"
             "    mov r1, #0x14\n"
             "    str r1, [r0]");
}

static void z_idle(void) {
    asm_line(".Lidle:\n    wfi\n    b .Lidle");
}

static void z_uart_helper(void) {
    asm_line(".Luart:\n"
             "    ldr r1, =0xe0000000\n"
             ".Lu_next:\n"
             "    ldrb r2, [r0], #1\n"
             "    cmp r2, #0\n"
             "    bxeq lr\n"
             ".Lu_wait:\n"
             "    ldr r3, [r1, #0x2c]\n"
             "    tst r3, #0x10\n"
             "    bne .Lu_wait\n"
             "    str r2, [r1, #0x30]\n"
             "    b .Lu_next");
}

static void z_delay_helper(void) {
    asm_line(".Ldelay_ms:\n"
             "    cmp r0, #0\n"
             "    bxeq lr\n"
             ".Ld_outer:\n"
             "    ldr r1, =100000\n"
             ".Ld_in:\n"
             "    subs r1, r1, #1\n"
             "    bne .Ld_in\n"
             "    subs r0, r0, #1\n"
             "    bne .Ld_outer\n"
             "    bx lr");
}

static void z_rf_helpers(void) {
    /* AD9363 SPI0 write helper: r0 = 10-bit reg, r1 = 8-bit value. */
    asm_line(".Lrf_spi_write:\n"
             "    ldr r2, =0xe0006000\n"
             "    orr r3, r0, #0x8000\n" /* write bit */
             "    lsl r3, r3, #8\n"
             "    orr r3, r3, r1\n"
             "    str r3, [r2, #0x1c]\n" /* TXD */
             "    bx lr\n"
             ".Lrf_init:\n"
             "    push {r4, lr}\n"
             "    mov r4, r0\n"
             "    ldr r2, =0xe0006000\n"
             "    mov r3, #0x0003\n"
             "    str r3, [r2]\n"        /* SPI0 config: master */
             "    mov r3, #1\n"
             "    str r3, [r2, #0x14]\n" /* SPI0 enable */
             "    mov r0, #0x00\n"
             "    mov r1, #0x81\n"       /* AD9363 soft reset */
             "    bl .Lrf_spi_write\n"
             "    pop {r4, pc}");
}

static void z_inline_uart(const char *text) {
    fprintf(assembly, "    .pushsection .rodata\n.Lmsg%u:\n", z_strings);
    z_ascii(text);
    asm_line("    .byte 0\n    .align 2\n    .popsection");
    fprintf(assembly, "    ldr r0, =.Lmsg%u\n    bl .Luart\n", z_strings++);
}

static void z_emit_device(Instruction ins) {
    if (ins.op == REPEAT_BEGIN) { asm_line(".Lrepeat:"); return; }
    if (ins.op == REPEAT_END) { asm_line("    b .Lrepeat"); return; }
    if (ins.op == WAIT_MS) {
        if (ins.x) fprintf(assembly, "    ldr r0, =%d\n    bl .Ldelay_ms\n", ins.x);
        return;
    }
    if (ins.op == RF_INIT) {
        fprintf(assembly, "    ldr r0, =%d\n    bl .Lrf_init\n", ins.x);
        return;
    }
    if (ins.op == RF_REG) {
        fprintf(assembly, "    ldr r0, =0x%x\n    ldr r1, =0x%x\n    bl .Lrf_spi_write\n",
                (unsigned)ins.x, (unsigned)ins.y);
        return;
    }
    int pin = ins.x;
    unsigned bank = pin < 32 ? 0u : 1u;
    unsigned bit = 1u << (pin & 31);
    if (ins.op == PIN_OUT) {
        unsigned dirm = 0xe000a204u + bank * 0x40u;
        unsigned oen = 0xe000a208u + bank * 0x40u;
        fprintf(assembly,
                "    ldr r0, =0x%x\n    ldr r1, [r0]\n    ldr r2, =0x%x\n    orr r1, r1, r2\n    str r1, [r0]\n"
                "    ldr r0, =0x%x\n    ldr r1, [r0]\n    orr r1, r1, r2\n    str r1, [r0]\n",
                dirm, bit, oen);
    } else {
        unsigned data = 0xe000a040u + bank * 4u;
        fprintf(assembly,
                "    ldr r0, =0x%x\n    ldr r1, [r0]\n    ldr r2, =0x%x\n    %s r1, r1, r2\n    str r1, [r0]\n",
                data, bit, ins.op == PIN_HIGH ? "orr" : "bic");
    }
}

int emit_zynq(void) {
    z_bytes = 0;
    z_strings = 0;
    int need_delay = 0;
    for (size_t i = 0; i < count; ++i)
        if (code[i].op == WAIT_MS && code[i].x) need_delay = 1;
    if (has_device_ops) {
        z_startup();
        execute_stream(0, z_inline_uart, z_emit_device);
        if (code[count - 1].op != REPEAT_END) z_idle();
        if (z_strings) z_uart_helper();
        if (need_delay) z_delay_helper();
        if (has_rf_ops) z_rf_helpers();
    } else {
        asm_line(".rodata\n.Lmessage:");
        execute(0, z_ascii);
        asm_line("    .byte 0\n    .align 2");
        z_startup();
        asm_line("    ldr r0, =.Lmessage\n    bl .Luart");
        z_idle();
        z_uart_helper();
    }
    if (z_bytes > 65536) {
        fputs("Error: Zynq-7010 UART payload exceeds 64 KiB\n", stderr);
        return 1;
    }
    return 0;
}
