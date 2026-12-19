#include "compiler.h"
#include <string.h>

/* ROM-loaded SRAM program, no C startup. UART0 inherits the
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

static void startup(void) {
    asm_line(".text\n.globl _start\n_start:\n"
             "    li t0, 0x60008000\n"
             "    li t1, 0x50d83aa1\n"
             "    sw t1, 0xa8(t0)\n"
             "    lw t1, 0x90(t0)\n"
             "    slli t1, t1, 1\n"
             "    srli t1, t1, 1\n"
             "    sw t1, 0x90(t0)\n"
             "    sw zero, 0xa8(t0)");
}

static void send_uart(void) {
    asm_line(
             ".Lnext:\n"
             "    lbu t2, 0(t1)\n"
             "    beqz t2, .Ldone\n"
             ".Lwait:\n"
             "    lw a0, 0x1c(t0)\n"
             "    srli a0, a0, 16\n"
             "    andi a0, a0, 0x3ff\n"
             "    bnez a0, .Lwait\n"
             "    sw t2, 0(t0)\n"
             "    addi t1, t1, 1\n"
             "    j .Lnext\n"
             ".Ldone:");
}

static void idle(void) {
    asm_line(".Lidle:\n    wfi\n    j .Lidle\n    .balign 4");
}

static unsigned strings;
static void inline_uart(const char *text) {
    fprintf(assembly,"    .pushsection .data\n.Lmsg%u:\n",strings);
    uart_line(text);
    asm_line("    .byte 0\n    .balign 4\n    .popsection");
    fprintf(assembly,"    lla t1, .Lmsg%u\n    jal ra, .Luart\n",strings++);
}

static void emit_device(Instruction ins) {
    if (ins.op == REPEAT_BEGIN) { asm_line(".Lrepeat:"); return; }
    if (ins.op == REPEAT_END) { asm_line("    j .Lrepeat"); return; }
    if (ins.op == WAIT_MS) {
        if (ins.x) fprintf(assembly,"    li a0, %d\n    jalr ra, 0(s1)\n",ins.x * 1000);
        return;
    }
    int pin = ins.x;
    fprintf(assembly,"    li t0, %d\n",1 << pin);
    if (ins.op == PIN_OUT) {
        /* Clear before enabling. Matrix source 128, GPIO_ENABLE drives OE.
           Select GPIO function 1 and drive strength 2 on the pad. */
        asm_line("    sw t0, 0x0c(s0)\n    li t1, 0x280");
        fprintf(assembly,"    sw t1, 0x%x(s0)\n",0x554 + 4*pin);
        asm_line("    li t2, 0x60009000\n    li t1, 0x1800");
        fprintf(assembly,"    sw t1, 0x%x(t2)\n",4 + 4*pin);
        asm_line("    sw t0, 0x24(s0)");
    } else {
        asm_line(ins.op == PIN_HIGH ? "    sw t0, 0x08(s0)" : "    sw t0, 0x0c(s0)");
    }
}

int emit_esp32c3(void) {
    asm_line(".option norelax");
    if (has_device_ops) {
        if (count > 1024) {
            fputs("Error: ESP32-C3 device program exceeds 1024 instructions\n",stderr);
            return 1;
        }
        startup();
        int delay = 0, gpio = 0;
        for (size_t i = 0; i < count; ++i) {
            if (code[i].op == WAIT_MS && code[i].x) delay = 1;
            if (code[i].op == PIN_OUT) gpio = 1;
        }
        /* 16-byte aligned stack for the C3 ROM ets_delay_us routine. */
        if (delay) asm_line("    li sp, 0x3fcb0000\n    li s1, 0x40000050");
        if (gpio) asm_line("    li s0, 0x60004000");
        execute_stream(0,inline_uart,emit_device);
        if (code[count-1].op != REPEAT_END) idle();
        if (strings) {
            asm_line(".Luart:\n    li t0, 0x60000000");
            send_uart();
            asm_line("    ret");
        }
        asm_line("    .balign 4");
    } else {
        asm_line(".data\n.Lmessage:");
        execute(0,uart_line);
        asm_line("    .byte 0\n    .balign 4");
        startup();
        asm_line("    li t0, 0x60000000\n    lla t1, .Lmessage");
        send_uart();
        idle();
    }
    if (bytes > 65536) {
        fputs("Error: ESP32-C3 UART payload exceeds 64 KiB\n",stderr);
        return 1;
    }
    return 0;
}
