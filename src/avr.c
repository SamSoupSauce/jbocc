#include "compiler.h"
#include <string.h>

/* Bare-metal AVR ATmega328P assembly backend for Arduino UNO R3 (16 MHz).
   Uses DDR/PORT D (D0..D7), B (D8..D13) and C (A0..A5 = 14..19), USART0 at
   9600 8N1 (UBRR0 = 103), and a cycle-accurate 1 ms busy-wait loop. */
static size_t avr_bytes;
static unsigned avr_strings;

static void avr_ascii(const char *text) {
    size_t n = strlen(text) + 2;
    if (avr_bytes > 32768) return;
    avr_bytes += n;
    fputs("    .ascii \"", assembly);
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p < 32 || *p > 126 || *p == '"' || *p == '\\')
            fprintf(assembly, "\\%03o", (unsigned)*p);
        else fputc(*p, assembly);
    }
    asm_line("\\r\\n\"");
}

static void avr_startup(int need_uart) {
    asm_line(".text\n"
             ".globl _start\n"
             "_start:\n"
             "    ldi r16, hi8(0x08ff)\n"
             "    out 0x3e, r16\n"
             "    ldi r16, lo8(0x08ff)\n"
             "    out 0x3d, r16");
    if (need_uart) {
        /* UBRR0 = 103 (9600 baud @ 16 MHz), UCSR0B = TXEN0, UCSR0C = 8N1. */
        asm_line("    ldi r16, 103\n"
                 "    sts 0xc4, r16\n"
                 "    ldi r16, 0\n"
                 "    sts 0xc5, r16\n"
                 "    ldi r16, 0x08\n"
                 "    sts 0xc1, r16\n"
                 "    ldi r16, 0x06\n"
                 "    sts 0xc2, r16");
    }
}

static void avr_idle(void) {
    asm_line(".Lidle:\n    sleep\n    rjmp .Lidle");
}

static void avr_uart_helper(void) {
    asm_line(".Luart:\n"
             "    lpm r18, Z+\n"
             "    tst r18\n"
             "    breq .Lu_done\n"
             ".Lu_wait:\n"
             "    lds r19, 0xc0\n"
             "    sbrs r19, 5\n"
             "    rjmp .Lu_wait\n"
             "    sts 0xc6, r18\n"
             "    rjmp .Luart\n"
             ".Lu_done:\n"
             "    ret");
}

static void avr_delay_helper(void) {
    /* Busy-wait r25:r24 milliseconds at 16 MHz (~16,000 cycles per ms). */
    asm_line(".Ldelay_ms:\n"
             "    sbiw r24, 0\n"
             "    breq .Ld_done\n"
             ".Ld_outer:\n"
             "    ldi r20, 40\n"
             ".Ld_mid:\n"
             "    ldi r21, 132\n"
             ".Ld_in:\n"
             "    dec r21\n"
             "    brne .Ld_in\n"
             "    dec r20\n"
             "    brne .Ld_mid\n"
             "    sbiw r24, 1\n"
             "    brne .Ld_outer\n"
             ".Ld_done:\n"
             "    ret");
}

static void avr_inline_uart(const char *text) {
    fprintf(assembly, "    .pushsection .rodata\n.Lmsg%u:\n", avr_strings);
    avr_ascii(text);
    asm_line("    .byte 0\n    .popsection");
    fprintf(assembly, "    ldi r30, lo8(.Lmsg%u)\n    ldi r31, hi8(.Lmsg%u)\n    rcall .Luart\n",
            avr_strings, avr_strings);
    avr_strings++;
}

static void avr_emit_device(Instruction ins) {
    if (ins.op == REPEAT_BEGIN) { asm_line(".Lrepeat:"); return; }
    if (ins.op == REPEAT_END) { asm_line("    rjmp .Lrepeat"); return; }
    if (ins.op == WAIT_MS) {
        if (ins.x) fprintf(assembly, "    ldi r24, lo8(%d)\n    ldi r25, hi8(%d)\n    rcall .Ldelay_ms\n",
                           ins.x, ins.x);
        return;
    }
    int pin = ins.x;
    /* Map Arduino pin to AVR I/O address:
       D0..D7   -> DDRD (0x0a), PORTD (0x0b), bit pin
       D8..D13  -> DDRB (0x04), PORTB (0x05), bit pin-8
       A0..A5   -> DDRC (0x07), PORTC (0x08), bit pin-14 */
    unsigned ddr = pin < 8 ? 0x0au : pin < 14 ? 0x04u : 0x07u;
    unsigned port = pin < 8 ? 0x0bu : pin < 14 ? 0x05u : 0x08u;
    int bit = pin < 8 ? pin : pin < 14 ? pin - 8 : pin - 14;
    if (ins.op == PIN_OUT) fprintf(assembly, "    sbi 0x%02x, %d\n", ddr, bit);
    else if (ins.op == PIN_HIGH) fprintf(assembly, "    sbi 0x%02x, %d\n", port, bit);
    else if (ins.op == PIN_LOW) fprintf(assembly, "    cbi 0x%02x, %d\n", port, bit);
}

int emit_avr(void) {
    avr_bytes = 0;
    avr_strings = 0;
    int need_delay = 0, need_uart = 0;
    for (size_t i = 0; i < count; ++i) {
        if (code[i].op == WAIT_MS && code[i].x) need_delay = 1;
        if (code[i].op == PRINT || code[i].op == ASK || code[i].op == FIND || code[i].op == TEST) need_uart = 1;
    }
    if (has_device_ops) {
        avr_startup(need_uart);
        execute_stream(0, avr_inline_uart, avr_emit_device);
        if (code[count - 1].op != REPEAT_END) avr_idle();
        if (avr_strings) avr_uart_helper();
        if (need_delay) avr_delay_helper();
    } else {
        asm_line(".section .rodata\n.Lmessage:");
        execute(0, avr_ascii);
        asm_line("    .byte 0");
        avr_startup(1);
        asm_line("    ldi r30, lo8(.Lmessage)\n    ldi r31, hi8(.Lmessage)\n    rcall .Luart");
        avr_idle();
        avr_uart_helper();
    }
    if (avr_bytes > 32768) {
        fputs("Error: Arduino UNO R3 payload exceeds 32 KiB flash\n", stderr);
        return 1;
    }
    return 0;
}
