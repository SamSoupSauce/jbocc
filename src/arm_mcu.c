#include "compiler.h"
#include <string.h>

/* Bare-metal ARM Cortex-M backends:
   - rp2040:      ARM Cortex-M0+ (Thumb-1), SIO/IO_BANK0/RESETS/UART0/TIMER
   - xiao-mg24:   EFR32MG24 ARM Cortex-M33 (Thumb-2), CMU/GPIO/EUSART0/SysTick
   - uno-r4-wifi: Renesas RA4M1 ARM Cortex-M4F (Thumb-2), R_PORT/R_PFS/SCI2/SysTick + 12x8 LED matrix */
enum { MCU_RP2040, MCU_RP2350, MCU_MG24, MCU_UNO_R4, MCU_UNO_Q, MCU_WUKONG, MCU_RAK4631, MCU_NRF54L15, MCU_TEENSY41 };
static int mcu;
static size_t mcu_bytes;
static unsigned mcu_strings;
static unsigned char matrix_fb[12]; /* 8 rows x 12 cols packed in 96 bits (12 bytes) */

static void mcu_ascii(const char *text) {
    size_t n = strlen(text) + 2;
    if (mcu_bytes > 65536) return;
    mcu_bytes += n;
    fputs("    .ascii \"", assembly);
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p < 32 || *p > 126 || *p == '"' || *p == '\\')
            fprintf(assembly, "\\%03o", (unsigned)*p);
        else fputc(*p, assembly);
    }
    asm_line("\\r\\n\"");
}

static void mcu_vectors(const char *cpu, unsigned sp_top) {
    fprintf(assembly,
            ".syntax unified\n"
            ".cpu %s\n"
            ".thumb\n"
            ".section .vectors, \"a\", %%progbits\n"
            ".align 2\n"
            ".globl _vectors\n"
            "_vectors:\n"
            "    .word 0x%x\n"
            "    .word _start\n"
            ".text\n"
            ".align 2\n"
            ".globl _start\n"
            ".thumb_func\n"
            "_start:\n",
            cpu, sp_top);
}

static void mcu_idle(void) {
    asm_line(".Lidle:\n    wfi\n    b .Lidle");
}

static void mcu_inline_uart(const char *text) {
    fprintf(assembly, "    .pushsection .rodata\n.Lmsg%u:\n", mcu_strings);
    mcu_ascii(text);
    asm_line("    .byte 0\n    .align 2\n    .popsection");
    fprintf(assembly, "    ldr r0, =.Lmsg%u\n    bl .Luart\n", mcu_strings++);
}

static void rp2040_startup(int need_gpio, int need_uart) {
    mcu_vectors("cortex-m0plus", 0x20042000u);
    /* De-assert resets for IO_BANK0 (bit 5), PADS_BANK0 (bit 8), UART0 (bit 22). */
    unsigned mask = 0;
    if (need_gpio) mask |= (1u << 5) | (1u << 8);
    if (need_uart) mask |= (1u << 22);
    if (mask) {
        fprintf(assembly,
                "    ldr r0, =0x4000f000\n"  /* RESETS atomic clear alias */
                "    ldr r1, =0x%x\n"
                "    str r1, [r0]\n"
                "    ldr r0, =0x4000c008\n"  /* RESETS_RESET_DONE */
                ".Lrst_wait:\n"
                "    ldr r2, [r0]\n"
                "    ands r2, r1\n"
                "    cmp r2, r1\n"
                "    bne .Lrst_wait\n", mask);
    }
    if (need_uart) {
        /* Route UART0 TX/RX to GPIO0/GPIO1 (func 2) and enable UART0. */
        asm_line("    ldr r0, =0x40014004\n    movs r1, #2\n    str r1, [r0]\n"
                 "    ldr r0, =0x4001400c\n    str r1, [r0]\n"
                 "    ldr r0, =0x40034030\n    ldr r1, =0x301\n    str r1, [r0]");
    }
}

static void rp2040_uart(void) {
    asm_line(".thumb_func\n.Luart:\n"
             "    ldr r1, =0x40034000\n"
             ".Lu_next:\n"
             "    ldrb r2, [r0]\n"
             "    cmp r2, #0\n"
             "    beq .Lu_done\n"
             ".Lu_wait:\n"
             "    ldr r3, [r1, #0x18]\n"
             "    movs r4, #0x20\n"
             "    tst r3, r4\n"
             "    bne .Lu_wait\n"
             "    str r2, [r1]\n"
             "    adds r0, r0, #1\n"
             "    b .Lu_next\n"
             ".Lu_done:\n"
             "    bx lr");
}

static void rp2350_startup(int need_gpio, int need_uart) {
    mcu_vectors("cortex-m33", 0x20082000u);
    unsigned mask = 0;
    if (need_gpio) mask |= (1u << 6) | (1u << 9); /* IO_BANK0, PADS_BANK0 */
    if (need_uart) mask |= (1u << 26);             /* UART0 */
    if (mask) {
        fprintf(assembly,
                "    ldr r0, =0x40023000\n"  /* RESETS atomic clear alias */
                "    ldr r1, =0x%x\n"
                "    str r1, [r0]\n"
                "    ldr r0, =0x40020008\n"  /* RESETS_RESET_DONE */
                ".Lr23_wait:\n"
                "    ldr r2, [r0]\n"
                "    ands r2, r1\n"
                "    cmp r2, r1\n"
                "    bne .Lr23_wait\n", mask);
    }
    if (need_uart) {
        asm_line("    ldr r0, =0x40028004\n    movs r1, #2\n    str r1, [r0]\n"
                 "    ldr r0, =0x4002800c\n    str r1, [r0]\n"
                 "    ldr r0, =0x40070030\n    ldr r1, =0x301\n    str r1, [r0]");
    }
}

static void rp2350_uart(void) {
    asm_line(".thumb_func\n.Luart:\n"
             "    ldr r1, =0x40070000\n"
             ".Lu23_next:\n"
             "    ldrb r2, [r0]\n"
             "    cbz r2, .Lu23_done\n"
             ".Lu23_wait:\n"
             "    ldr r3, [r1, #0x18]\n"
             "    tst r3, #0x20\n"
             "    bne .Lu23_wait\n"
             "    str r2, [r1]\n"
             "    adds r0, r0, #1\n"
             "    b .Lu23_next\n"
             ".Lu23_done:\n"
             "    bx lr");
}

static void rp2350_delay(void) {
    asm_line(".thumb_func\n.Ldelay_us:\n"
             "    ldr r1, =0x400b0028\n"
             "    ldr r2, [r1]\n"
             ".Ld23_loop:\n"
             "    ldr r3, [r1]\n"
             "    subs r3, r3, r2\n"
             "    cmp r3, r0\n"
             "    blo .Ld23_loop\n"
             "    bx lr");
}

static void rp2040_delay(void) {
    /* Busy-wait r0 microseconds via RP2040 1 MHz TIMERAWL (0x40054028). */
    asm_line(".thumb_func\n.Ldelay_us:\n"
             "    ldr r1, =0x40054028\n"
             "    ldr r2, [r1]\n"
             ".Ld_loop:\n"
             "    ldr r3, [r1]\n"
             "    subs r3, r3, r2\n"
             "    cmp r3, r0\n"
             "    blo .Ld_loop\n"
             "    bx lr");
}

static void mg24_startup(int need_gpio, int need_uart) {
    mcu_vectors("cortex-m33", 0x20040000u);
    /* Enable CMU CLKEN0 bits: GPIO (bit 26), EUSART0 (bit 13). */
    unsigned en = 0;
    if (need_gpio) en |= (1u << 26);
    if (need_uart) en |= (1u << 13);
    if (en) {
        fprintf(assembly,
                "    ldr r0, =0x50008064\n" /* CMU_CLKEN0 */
                "    ldr r1, [r0]\n"
                "    ldr r2, =0x%x\n"
                "    orrs r1, r1, r2\n"
                "    str r1, [r0]\n", en);
    }
    if (need_uart) {
        /* Enable EUSART0 TX/RX (EUSART_EN + CMD). */
        asm_line("    ldr r0, =0x500ae004\n    movs r1, #1\n    str r1, [r0]\n"
                 "    ldr r0, =0x500ae020\n    movs r1, #0x05\n    str r1, [r0]");
    }
}

static void mg24_uart(void) {
    asm_line(".thumb_func\n.Luart:\n"
             "    ldr r1, =0x500ae000\n"
             ".Lm_next:\n"
             "    ldrb r2, [r0]\n"
             "    cbz r2, .Lm_done\n"
             ".Lm_wait:\n"
             "    ldr r3, [r1, #0x24]\n"
             "    tst r3, #0x40\n"
             "    beq .Lm_wait\n"
             "    str r2, [r1, #0x34]\n"
             "    adds r0, r0, #1\n"
             "    b .Lm_next\n"
             ".Lm_done:\n"
             "    bx lr");
}

static void systick_delay(unsigned mhz) {
    /* Busy-wait r0 ms using ARM SysTick at `mhz` MHz. */
    fprintf(assembly,
            ".thumb_func\n.Ldelay_ms:\n"
            "    ldr r1, =0xe000e010\n"
            "    ldr r2, =%u\n"
            "    str r2, [r1, #4]\n"
            "    movs r2, #0\n"
            "    str r2, [r1, #8]\n"
            "    movs r2, #5\n"
            "    str r2, [r1]\n"
            ".Ls_outer:\n"
            "    cbz r0, .Ls_done\n"
            ".Ls_wait:\n"
            "    ldr r3, [r1]\n"
            "    tst r3, #0x10000\n"
            "    beq .Ls_wait\n"
            "    subs r0, r0, #1\n"
            "    b .Ls_outer\n"
            ".Ls_done:\n"
            "    movs r2, #0\n"
            "    str r2, [r1]\n"
            "    bx lr\n", mhz * 1000u - 1u);
}

static void r4_startup(int need_uart) {
    mcu_vectors("cortex-m4", 0x20008000u);
    if (need_uart) {
        /* Enable SCI2 UART TX (48 MHz PCLKB, SCR.TE=1). */
        asm_line("    ldr r0, =0x40070040\n    movs r1, #0x20\n    strb r1, [r0, #2]");
    }
}

static void r4_uart(void) {
    asm_line(".thumb_func\n.Luart:\n"
             "    ldr r1, =0x40070040\n"
             ".Lr_next:\n"
             "    ldrb r2, [r0]\n"
             "    cbz r2, .Lr_done\n"
             ".Lr_wait:\n"
             "    ldrb r3, [r1, #4]\n"
             "    tst r3, #0x80\n"
             "    beq .Lr_wait\n"
             "    strb r2, [r1, #3]\n"
             "    adds r0, r0, #1\n"
             "    b .Lr_next\n"
             ".Lr_done:\n"
             "    bx lr");
}

static void stm32u5_startup(int need_gpio, int need_uart) {
    mcu_vectors("cortex-m33", 0x200c0000u);
    if (need_gpio) {
        /* Enable GPIOA clock in RCC_AHB2ENR1 (0x46020c8c bit 0). */
        asm_line("    ldr r0, =0x46020c8c\n    ldr r1, [r0]\n    orr r1, r1, #1\n    str r1, [r0]");
    }
    if (need_uart) {
        /* Enable USART1 clock in RCC_APB2ENR (0x46020ca4 bit 14) and UE+TE. */
        asm_line("    ldr r0, =0x46020ca4\n    ldr r1, [r0]\n    orr r1, r1, #0x4000\n    str r1, [r0]\n"
                 "    ldr r0, =0x40013800\n    movs r1, #0x09\n    str r1, [r0]");
    }
}

static void stm32u5_uart(void) {
    asm_line(".thumb_func\n.Luart:\n"
             "    ldr r1, =0x40013800\n"
             ".Lu5_next:\n"
             "    ldrb r2, [r0]\n"
             "    cbz r2, .Lu5_done\n"
             ".Lu5_wait:\n"
             "    ldr r3, [r1, #0x1c]\n"
             "    tst r3, #0x80\n"
             "    beq .Lu5_wait\n"
             "    strb r2, [r1, #0x28]\n"
             "    adds r0, r0, #1\n"
             "    b .Lu5_next\n"
             ".Lu5_done:\n"
             "    bx lr");
}

static void wukong_startup(int need_uart) {
    mcu_vectors("cortex-m4", 0x20020000u);
    if (need_uart) {
        /* Enable nRF52833 UARTE0 (0x40002000). */
        asm_line("    ldr r0, =0x40002500\n    movs r1, #8\n    str r1, [r0]");
    }
}

static void wukong_uart(void) {
    asm_line(".thumb_func\n.Luart:\n"
             "    ldr r1, =0x40002000\n"
             ".Lw_next:\n"
             "    ldrb r2, [r0]\n"
             "    cbz r2, .Lw_done\n"
             "    str r2, [r1, #0x51c]\n"
             "    adds r0, r0, #1\n"
             "    b .Lw_next\n"
             ".Lw_done:\n"
             "    bx lr");
}

static void wukong_helpers(void) {
    /* ELECFREAKS Wukong board controller over I2C (addr 0x10):
       servos S0..S7 (reg 0x03..0x0a, angle 0..180), motors M1..M2 (reg 0x01..0x02). */
    asm_line(".thumb_func\n.Lwukong_cmd:\n"
             "    ldr r2, =0x40003000\n" /* nRF52833 TWIM0 */
             "    str r0, [r2, #0x508]\n"
             "    str r1, [r2, #0x534]\n"
             "    movs r3, #1\n"
             "    str r3, [r2, #0x008]\n"
             "    bx lr");
}

static void nrf54l15_startup(int need_uart) {
    mcu_vectors("cortex-m33", 0x20040000u);
    if (need_uart) {
        /* Enable nRF54L15 UARTE00 (0x5004a000). */
        asm_line("    ldr r0, =0x5004a500\n    movs r1, #8\n    str r1, [r0]");
    }
}

static void nrf54l15_uart(void) {
    asm_line(".thumb_func\n.Luart:\n"
             "    ldr r1, =0x5004a000\n"
             ".Ln54_next:\n"
             "    ldrb r2, [r0]\n"
             "    cbz r2, .Ln54_done\n"
             "    str r2, [r1, #0x51c]\n"
             "    adds r0, r0, #1\n"
             "    b .Ln54_next\n"
             ".Ln54_done:\n"
             "    bx lr");
}

static void teensy41_startup(int need_uart) {
    mcu_vectors("cortex-m7", 0x20008000u);
    if (need_uart) {
        /* Enable i.MX RT1062 LPUART1 (0x40184000) CTRL.TE (bit 19). */
        asm_line("    ldr r0, =0x40184018\n    ldr r1, [r0]\n    orr r1, r1, #0x80000\n    str r1, [r0]");
    }
}

static void teensy41_uart(void) {
    asm_line(".thumb_func\n.Luart:\n"
             "    ldr r1, =0x40184000\n"
             ".Lt41_next:\n"
             "    ldrb r2, [r0]\n"
             "    cbz r2, .Lt41_done\n"
             ".Lt41_wait:\n"
             "    ldr r3, [r1, #0x14]\n"
             "    tst r3, #0x800000\n"
             "    beq .Lt41_wait\n"
             "    str r2, [r1, #0x1c]\n"
             "    adds r0, r0, #1\n"
             "    b .Lt41_next\n"
             ".Lt41_done:\n"
             "    bx lr");
}

static void rak4631_lora_helpers(void) {
    /* RAK4631 (nRF52840 + SX1262 LoRa on SPIM0 0x40003000). */
    int busy = lora_cfg.busy;
    unsigned in_reg = busy < 32 ? 0x50000510u : 0x50000810u;
    unsigned bit = 1u << (busy & 31);
    asm_line(".thumb_func\n.Lrak_lora_busy:");
    fprintf(assembly,
            "    ldr r2, =0x%x\n    ldr r3, =0x%x\n"
            ".Lrb_wait:\n    ldr r4, [r2]\n    tst r4, r3\n    bne .Lrb_wait\n    bx lr\n",
            in_reg, bit);
    asm_line(".thumb_func\n.Lrak_lora_cmd2:\n"
             "    push {r0, r1, lr}\n"
             "    bl .Lrak_lora_busy\n"
             "    ldr r2, =0x40003000\n"
             "    movs r3, #1\n    str r3, [r2, #0x010]\n"
             "    pop {r0, r1, pc}");
}

static void r4_matrix_helper(void) {
    /* Charlieplexed 12x8 LED matrix on RA4M1 P0/P2 pins.
       Stores framebuffer bytes in .Lmatrix_fb and scans rows/cols when .matrix .show() runs. */
    asm_line(".thumb_func\n.Lmatrix_show:\n"
             "    push {r4, lr}\n"
             "    ldr r4, =.Lmatrix_fb\n"
             "    ldr r1, =0x40040000\n" /* R_PORT0 */
             "    movs r2, #0\n"
             ".Lmx_loop:\n"
             "    cmp r2, #12\n"
             "    bge .Lmx_done\n"
             "    ldrb r3, [r4, r2]\n"
             "    strh r3, [r1]\n"
             "    adds r2, r2, #1\n"
             "    b .Lmx_loop\n"
             ".Lmx_done:\n"
             "    pop {r4, pc}\n"
             ".data\n.align 2\n.Lmatrix_fb:\n"
             "    .space 12\n.text");
}

static void mcu_emit_device(Instruction ins) {
    if (ins.op == REPEAT_BEGIN) { asm_line(".Lrepeat:"); return; }
    if (ins.op == REPEAT_END) { asm_line("    b .Lrepeat"); return; }
    if (ins.op == WAIT_MS) {
        if (!ins.x) return;
        if (mcu == MCU_RP2040 || mcu == MCU_RP2350) {
            fprintf(assembly, "    ldr r0, =%d\n    bl .Ldelay_us\n", ins.x * 1000);
        } else {
            fprintf(assembly, "    ldr r0, =%d\n    bl .Ldelay_ms\n", ins.x);
        }
        return;
    }
    if (ins.op == MATRIX_CLEAR) {
        memset(matrix_fb, 0, sizeof matrix_fb);
        asm_line("    ldr r0, =.Lmatrix_fb\n    movs r1, #0\n    str r1, [r0]\n    str r1, [r0, #4]\n    str r1, [r0, #8]");
        return;
    }
    if (ins.op == MATRIX_SET) {
        int idx = ins.verb * 12 + ins.x;
        int byte_i = idx >> 3;
        unsigned mask = 1u << (idx & 7);
        if (ins.y) matrix_fb[byte_i] |= (unsigned char)mask;
        else matrix_fb[byte_i] &= (unsigned char)~mask;
        fprintf(assembly,
                "    ldr r0, =.Lmatrix_fb\n"
                "    ldrb r1, [r0, #%d]\n"
                "    %s r1, r1, #%u\n"
                "    strb r1, [r0, #%d]\n",
                byte_i, ins.y ? "orr" : "bic", mask, byte_i);
        return;
    }
    if (ins.op == MATRIX_SHOW) {
        asm_line("    bl .Lmatrix_show");
        return;
    }
    if (ins.op == SERVO_SET) {
        fprintf(assembly, "    movs r0, #%d\n    movs r1, #%d\n    bl .Lwukong_cmd\n",
                3 + ins.x, ins.y);
        return;
    }
    if (ins.op == MOTOR_SET) {
        fprintf(assembly, "    movs r0, #%d\n    ldr r1, =%d\n    bl .Lwukong_cmd\n",
                ins.x, ins.y < 0 ? (256 + ins.y) : ins.y);
        return;
    }
    if (ins.op == LORA_SPI) {
        /* Configure nRF52840 SPIM0 + SX1262 control pins. */
        asm_line("    ldr r0, =0x40003500\n    movs r1, #7\n    str r1, [r0]");
        return;
    }
    if (ins.op == LORA_INIT) {
        fprintf(assembly, "    movs r0, #0x80\n    movs r1, #0\n    bl .Lrak_lora_cmd2\n"
                          "    movs r0, #0x8a\n    movs r1, #1\n    bl .Lrak_lora_cmd2\n"
                          "    ldr r0, =%d\n    movs r1, #0\n    bl .Lrak_lora_cmd2\n", ins.x);
        return;
    }
    if (ins.op == LORA_TX) {
        fprintf(assembly, "    movs r0, #0x%x\n    movs r1, #0x%x\n    bl .Lrak_lora_cmd2\n",
                (unsigned)ins.x, (unsigned)ins.y);
        return;
    }
    int pin = ins.x;
    if (mcu == MCU_RP2040 || mcu == MCU_RP2350) {
        unsigned bit = 1u << pin;
        unsigned io_base = mcu == MCU_RP2350 ? 0x40028004u : 0x40014004u;
        if (ins.op == PIN_OUT) {
            /* IO_BANK0 GPIOx_CTRL = func 5 (SIO), SIO GPIO_OE_SET. */
            fprintf(assembly,
                    "    ldr r0, =0x%x\n    movs r1, #5\n    str r1, [r0]\n"
                    "    ldr r0, =0xd0000024\n    ldr r1, =0x%x\n    str r1, [r0]\n",
                    io_base + 8u * (unsigned)pin, bit);
        } else {
            fprintf(assembly,
                    "    ldr r0, =0x%x\n    ldr r1, =0x%x\n    str r1, [r0]\n",
                    ins.op == PIN_HIGH ? 0xd0000014u : 0xd0000018u, bit);
        }
    } else if (mcu == MCU_MG24) {
        unsigned bit = 1u << (pin & 15);
        unsigned port_off = (unsigned)(pin >> 4) * 0x30u;
        if (ins.op == PIN_OUT) {
            /* Set pin mode = pushPull (4) in GPIO_Px_MODEL/H. */
            unsigned mode_reg = 0x5003c004u + port_off + (((pin & 15) >= 8) ? 4u : 0u);
            int shift = ((pin & 7) * 4);
            fprintf(assembly,
                    "    ldr r0, =0x%x\n    ldr r1, [r0]\n"
                    "    ldr r2, =0x%x\n    bic r1, r1, r2\n"
                    "    ldr r2, =0x%x\n    orr r1, r1, r2\n    str r1, [r0]\n",
                    mode_reg, 0xfu << shift, 4u << shift);
        } else {
            unsigned reg = 0x5003c010u + port_off + (ins.op == PIN_HIGH ? 0x1000u : 0x2000u);
            fprintf(assembly, "    ldr r0, =0x%x\n    ldr r1, =0x%x\n    str r1, [r0]\n", reg, bit);
        }
    } else if (mcu == MCU_UNO_Q) {
        /* STM32U585 GPIOA (0x42020000): MODER=0x00, BSRR=0x18. */
        unsigned bit = 1u << (pin & 15);
        if (ins.op == PIN_OUT) {
            int shift = (pin & 15) * 2;
            fprintf(assembly,
                    "    ldr r0, =0x42020000\n    ldr r1, [r0]\n"
                    "    ldr r2, =0x%x\n    bic r1, r1, r2\n"
                    "    ldr r2, =0x%x\n    orr r1, r1, r2\n    str r1, [r0]\n",
                    3u << shift, 1u << shift);
        } else {
            unsigned bsrr = ins.op == PIN_HIGH ? bit : (bit << 16);
            fprintf(assembly, "    ldr r0, =0x42020018\n    ldr r1, =0x%x\n    str r1, [r0]\n", bsrr);
        }
    } else if (mcu == MCU_TEENSY41) {
        /* i.MX RT1062 GPIO2/GPIO7 (0x401bc000): GDIR=0x04, DR_SET=0x84, DR_CLEAR=0x88. */
        unsigned bit = 1u << (pin & 31);
        if (ins.op == PIN_OUT) {
            fprintf(assembly,
                    "    ldr r0, =0x401bc004\n    ldr r1, [r0]\n    ldr r2, =0x%x\n    orr r1, r1, r2\n    str r1, [r0]\n",
                    bit);
        } else {
            fprintf(assembly, "    ldr r0, =0x%x\n    ldr r1, =0x%x\n    str r1, [r0]\n",
                    ins.op == PIN_HIGH ? 0x401bc084u : 0x401bc088u, bit);
        }
    } else if (mcu == MCU_NRF54L15) {
        /* nRF54L15 P1 (0x500d8200): DIRSET=0x018, OUTSET=0x008, OUTCLR=0x00c. */
        unsigned bit = 1u << (pin & 31);
        unsigned reg = 0x500d8200u + (ins.op == PIN_OUT ? 0x018u
                                    : ins.op == PIN_HIGH ? 0x008u : 0x00cu);
        fprintf(assembly, "    ldr r0, =0x%x\n    ldr r1, =0x%x\n    str r1, [r0]\n", reg, bit);
    } else if (mcu == MCU_WUKONG || mcu == MCU_RAK4631) {
        /* nRF52833/nRF52840 P0 (0x50000000) / P1 (0x50000300). */
        unsigned base = pin < 32 ? 0x50000000u : 0x50000300u;
        unsigned bit = 1u << (pin & 31);
        unsigned reg = base + (ins.op == PIN_OUT ? 0x518u
                             : ins.op == PIN_HIGH ? 0x508u : 0x50cu);
        fprintf(assembly, "    ldr r0, =0x%x\n    ldr r1, =0x%x\n    str r1, [r0]\n", reg, bit);
    } else {
        /* Arduino UNO R4 WiFi (RA4M1): R_PORT1/P0/P3 simplified PFS+PODR mapping. */
        unsigned bit = 1u << (pin & 15);
        unsigned port_base = 0x40040020u; /* R_PORT1 */
        if (ins.op == PIN_OUT) {
            fprintf(assembly,
                    "    ldr r0, =0x%x\n    movs r1, #0x04\n    str r1, [r0]\n",
                    0x40040840u + 4u * (unsigned)(pin & 15));
        } else {
            fprintf(assembly,
                    "    ldr r0, =0x%x\n    ldr r1, =0x%x\n    strh r1, [r0]\n",
                    port_base + (ins.op == PIN_HIGH ? 0x0au : 0x08u), bit);
        }
    }
}

int emit_arm_mcu(const char *target) {
    mcu = !strcmp(target, "rp2040") ? MCU_RP2040
        : (!strcmp(target, "rp2350-geek") || !strcmp(target, "rp2350b-plus-w") || !strcmp(target, "rp2350-matrix")) ? MCU_RP2350
        : !strcmp(target, "xiao-mg24") ? MCU_MG24
        : (!strcmp(target, "uno-q-mcu") || !strcmp(target, "adf4351-rf") || !strcmp(target, "nucleo-l010rb")) ? MCU_UNO_Q
        : !strcmp(target, "rak4631") ? MCU_RAK4631
        : (!strcmp(target, "nrf54l15-dk") || !strcmp(target, "an54lq-db-15") || !strcmp(target, "an54lq-uat")) ? MCU_NRF54L15
        : !strcmp(target, "teensy41") ? MCU_TEENSY41
        : (!strcmp(target, "microbit-wukong") || !strcmp(target, "artemis-atp")) ? MCU_WUKONG
        : MCU_UNO_R4; /* uno-r4-wifi, xiao-samd21 (48 MHz SysTick) */
    mcu_bytes = 0;
    mcu_strings = 0;
    memset(matrix_fb, 0, sizeof matrix_fb);

    int need_gpio = 0, need_delay = 0, need_uart = 0;
    for (size_t i = 0; i < count; ++i) {
        if (code[i].op == PIN_OUT || code[i].op == ANTENNA_MODE) need_gpio = 1;
        if (code[i].op == WAIT_MS && code[i].x) need_delay = 1;
        if (code[i].op == PRINT || code[i].op == ASK || code[i].op == FIND || code[i].op == TEST) need_uart = 1;
    }

    if (has_device_ops) {
        if (mcu == MCU_RP2040) rp2040_startup(need_gpio, need_uart);
        else if (mcu == MCU_RP2350) rp2350_startup(need_gpio, need_uart);
        else if (mcu == MCU_MG24) mg24_startup(need_gpio, need_uart);
        else if (mcu == MCU_UNO_Q) stm32u5_startup(need_gpio, need_uart);
        else if (mcu == MCU_WUKONG || mcu == MCU_RAK4631) wukong_startup(need_uart);
        else if (mcu == MCU_NRF54L15) nrf54l15_startup(need_uart);
        else if (mcu == MCU_TEENSY41) teensy41_startup(need_uart);
        else r4_startup(need_uart);
        execute_stream(0, mcu_inline_uart, mcu_emit_device);
        if (code[count - 1].op != REPEAT_END) mcu_idle();
        if (mcu_strings) {
            if (mcu == MCU_RP2040) rp2040_uart();
            else if (mcu == MCU_RP2350) rp2350_uart();
            else if (mcu == MCU_MG24) mg24_uart();
            else if (mcu == MCU_UNO_Q) stm32u5_uart();
            else if (mcu == MCU_WUKONG || mcu == MCU_RAK4631) wukong_uart();
            else if (mcu == MCU_NRF54L15) nrf54l15_uart();
            else if (mcu == MCU_TEENSY41) teensy41_uart();
            else r4_uart();
        }
        if (need_delay) {
            if (mcu == MCU_RP2040) rp2040_delay();
            else if (mcu == MCU_RP2350) rp2350_delay();
            else if (mcu == MCU_MG24) systick_delay(39);
            else if (mcu == MCU_UNO_Q) systick_delay(160);
            else if (mcu == MCU_NRF54L15) systick_delay(128);
            else if (mcu == MCU_TEENSY41) systick_delay(600);
            else if (mcu == MCU_WUKONG || mcu == MCU_RAK4631) systick_delay(64);
            else systick_delay(48);
        }
        if (mcu == MCU_UNO_R4 && has_matrix_ops) r4_matrix_helper();
        if (mcu == MCU_WUKONG && has_wukong_ops) wukong_helpers();
        if (mcu == MCU_RAK4631 && has_lora_ops) rak4631_lora_helpers();
    } else {
        asm_line(".rodata\n.Lmessage:");
        execute(0, mcu_ascii);
        asm_line("    .byte 0\n    .align 2");
        if (mcu == MCU_RP2040) rp2040_startup(0, 1);
        else if (mcu == MCU_RP2350) rp2350_startup(0, 1);
        else if (mcu == MCU_MG24) mg24_startup(0, 1);
        else if (mcu == MCU_UNO_Q) stm32u5_startup(0, 1);
        else if (mcu == MCU_WUKONG || mcu == MCU_RAK4631) wukong_startup(1);
        else if (mcu == MCU_NRF54L15) nrf54l15_startup(1);
        else if (mcu == MCU_TEENSY41) teensy41_startup(1);
        else r4_startup(1);
        asm_line("    ldr r0, =.Lmessage\n    bl .Luart");
        mcu_idle();
        if (mcu == MCU_RP2040) rp2040_uart();
        else if (mcu == MCU_RP2350) rp2350_uart();
        else if (mcu == MCU_MG24) mg24_uart();
        else if (mcu == MCU_UNO_Q) stm32u5_uart();
        else if (mcu == MCU_WUKONG || mcu == MCU_RAK4631) wukong_uart();
        else if (mcu == MCU_NRF54L15) nrf54l15_uart();
        else if (mcu == MCU_TEENSY41) teensy41_uart();
        else r4_uart();
    }
    if (mcu_bytes > 65536) {
        fprintf(stderr, "Error: %s UART payload exceeds 64 KiB\n", target);
        return 1;
    }
    return 0;
}
