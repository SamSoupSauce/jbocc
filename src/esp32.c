#include "compiler.h"
#include <string.h>

/* ROM-loaded RISC-V SRAM programs for ESP32-C3, ESP32-C6 and ESP32-C5.
   UART0 inherits the ROM console configuration. Supports GPIO, delay, rapli
   loops, antenna RF switch control, and SPI/I2C displays (SSD1306, ST7789, ILI9341). */
typedef struct {
    const char *name;
    unsigned uart_base;
    unsigned txfifo_mask;
    unsigned gpio_base;
    unsigned iomux_base;
    unsigned delay_addr;
    unsigned stack_top;
    int lp_wdt;
} EspChip;

static const EspChip chips[4] = {
    {"ESP32-C3", 0x60000000u, 0x3ff, 0x60004000u, 0x60009000u, 0x40000050u, 0x3fcb0000u, 0},
    {"ESP32-C6", 0x60000000u, 0xff,  0x60091000u, 0x60090000u, 0x40000040u, 0x40860000u, 1},
    {"ESP32-C5", 0x60000000u, 0xff,  0x60091000u, 0x60090000u, 0x40000040u, 0x40850000u, 1},
    {"ESP32-P4", 0x500ca000u, 0xff,  0x500e0000u, 0x500e1000u, 0x4fc00040u, 0x4ff60000u, 2},
};

static const EspChip *chip;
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
    if (chip->lp_wdt == 2) {
        /* ESP32-P4: disable LP_WDT (0x50116000) and TIMG0 MWDT0 (0x500c2000). */
        asm_line(".text\n.globl _start\n_start:\n"
                 "    li t0, 0x50116000\n"
                 "    li t1, 0x50d83aa1\n"
                 "    sw t1, 0x18(t0)\n"
                 "    sw zero, 0x00(t0)\n"
                 "    sw zero, 0x18(t0)\n"
                 "    li t0, 0x500c2000\n"
                 "    sw t1, 0x64(t0)\n"
                 "    li t2, 0x400000\n"
                 "    sw t2, 0x48(t0)\n"
                 "    sw zero, 0x64(t0)");
    } else if (chip->lp_wdt == 1) {
        /* Disable LP_WDT (RWDT), enable SWD auto-feed and disable TIMG0 MWDT0. */
        asm_line(".text\n.globl _start\n_start:\n"
                 "    li t0, 0x600b1c00\n"
                 "    li t1, 0x50d83aa1\n"
                 "    sw t1, 0x18(t0)\n"
                 "    sw zero, 0x00(t0)\n"
                 "    sw zero, 0x18(t0)\n"
                 "    sw t1, 0x20(t0)\n"
                 "    lw t2, 0x1c(t0)\n"
                 "    li a0, 0x40000\n"
                 "    or t2, t2, a0\n"
                 "    sw t2, 0x1c(t0)\n"
                 "    sw zero, 0x20(t0)\n"
                 "    li t0, 0x60008000\n"
                 "    sw t1, 0x64(t0)\n"
                 "    li t2, 0x400000\n"
                 "    sw t2, 0x48(t0)\n"
                 "    sw zero, 0x64(t0)");
    } else {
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
}

static void send_uart(void) {
    fprintf(assembly,
            ".Lnext:\n"
            "    lbu t2, 0(t1)\n"
            "    beqz t2, .Ldone\n"
            ".Lwait:\n"
            "    lw a0, 0x1c(t0)\n"
            "    srli a0, a0, 16\n"
            "    andi a0, a0, 0x%x\n"
            "    bnez a0, .Lwait\n"
            "    sw t2, 0(t0)\n"
            "    addi t1, t1, 1\n"
            "    j .Lnext\n"
            ".Ldone:\n", chip->txfifo_mask);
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

static void emit_pin_out(int pin) {
    fprintf(assembly,"    li t0, %u\n",1u << pin);
    asm_line("    sw t0, 0x0c(s0)\n    li t1, 0x280");
    fprintf(assembly,"    sw t1, 0x%x(s0)\n",0x554 + 4*pin);
    fprintf(assembly,"    li t2, 0x%x\n    li t1, 0x1800\n",chip->iomux_base);
    fprintf(assembly,"    sw t1, 0x%x(t2)\n",4 + 4*pin);
    asm_line("    sw t0, 0x24(s0)");
}

static void emit_display_helpers(void) {
    if (disp_cfg.has_spi) {
        unsigned sclk = 1u << disp_cfg.sclk;
        unsigned mosi = 1u << disp_cfg.mosi;
        unsigned cs = 1u << disp_cfg.cs;
        unsigned dc = 1u << disp_cfg.dc;
        /* Send byte in a0 MSB-first over bit-banged SPI. */
        fprintf(assembly,
                ".Lspi_byte:\n"
                "    li t0, 8\n"
                "    li t1, %u\n"
                "    li t2, %u\n"
                ".Lspi_bit:\n"
                "    andi t3, a0, 0x80\n"
                "    beqz t3, .Lspi_lo\n"
                "    sw t2, 0x08(s0)\n"
                "    j .Lspi_clk\n"
                ".Lspi_lo:\n"
                "    sw t2, 0x0c(s0)\n"
                ".Lspi_clk:\n"
                "    sw t1, 0x08(s0)\n"
                "    sw t1, 0x0c(s0)\n"
                "    slli a0, a0, 1\n"
                "    addi t0, t0, -1\n"
                "    bnez t0, .Lspi_bit\n"
                "    ret\n"
                ".Ldisp_cmd:\n"
                "    addi sp, sp, -16\n"
                "    sw ra, 0(sp)\n"
                "    li t4, %u\n    sw t4, 0x0c(s0)\n"
                "    li t4, %u\n    sw t4, 0x0c(s0)\n"
                "    jal ra, .Lspi_byte\n"
                "    li t4, %u\n    sw t4, 0x08(s0)\n"
                "    lw ra, 0(sp)\n    addi sp, sp, 16\n    ret\n"
                ".Ldisp_data:\n"
                "    addi sp, sp, -16\n"
                "    sw ra, 0(sp)\n"
                "    li t4, %u\n    sw t4, 0x08(s0)\n"
                "    li t4, %u\n    sw t4, 0x0c(s0)\n"
                "    jal ra, .Lspi_byte\n"
                "    li t4, %u\n    sw t4, 0x08(s0)\n"
                "    lw ra, 0(sp)\n    addi sp, sp, 16\n    ret\n",
                sclk, mosi, dc, cs, cs, dc, cs, cs);
        /* Fill rectangle: a1=x, a2=y, a3=w, a4=h, a5=rgb565 color. */
        asm_line(".Ldisp_rect:\n"
                 "    addi sp, sp, -32\n"
                 "    sw ra, 0(sp)\n"
                 "    sw s2, 4(sp)\n"
                 "    sw s3, 8(sp)\n"
                 "    sw s4, 12(sp)\n"
                 "    sw s5, 16(sp)\n"
                 "    mv s2, a1\n    mv s3, a2\n"
                 "    add s4, a1, a3\n    addi s4, s4, -1\n"
                 "    add s5, a2, a4\n    addi s5, s5, -1\n"
                 "    mul t5, a3, a4\n"
                 "    sw t5, 20(sp)\n"
                 "    sw a5, 24(sp)\n"
                 "    li a0, 0x2a\n    jal ra, .Ldisp_cmd\n"
                 "    srli a0, s2, 8\n    jal ra, .Ldisp_data\n"
                 "    mv a0, s2\n    jal ra, .Ldisp_data\n"
                 "    srli a0, s4, 8\n    jal ra, .Ldisp_data\n"
                 "    mv a0, s4\n    jal ra, .Ldisp_data\n"
                 "    li a0, 0x2b\n    jal ra, .Ldisp_cmd\n"
                 "    srli a0, s3, 8\n    jal ra, .Ldisp_data\n"
                 "    mv a0, s3\n    jal ra, .Ldisp_data\n"
                 "    srli a0, s5, 8\n    jal ra, .Ldisp_data\n"
                 "    mv a0, s5\n    jal ra, .Ldisp_data\n"
                 "    li a0, 0x2c\n    jal ra, .Ldisp_cmd\n"
                 "    lw s2, 20(sp)\n    lw s3, 24(sp)\n"
                 ".Ldisp_pxloop:\n"
                 "    beqz s2, .Ldisp_rdone\n"
                 "    srli a0, s3, 8\n    jal ra, .Ldisp_data\n"
                 "    mv a0, s3\n    jal ra, .Ldisp_data\n"
                 "    addi s2, s2, -1\n"
                 "    j .Ldisp_pxloop\n"
                 ".Ldisp_rdone:\n"
                 "    lw s5, 16(sp)\n    lw s4, 12(sp)\n"
                 "    lw s3, 8(sp)\n    lw s2, 4(sp)\n"
                 "    lw ra, 0(sp)\n    addi sp, sp, 32\n    ret");
    }
    if (disp_cfg.has_i2c) {
        unsigned sda = 1u << disp_cfg.sda;
        unsigned scl = 1u << disp_cfg.scl;
        /* SSD1306 I2C bit-bang helper (addr 0x3c -> write 0x78). */
        fprintf(assembly,
                ".Li2c_start:\n"
                "    li t0, %u\n    li t1, %u\n"
                "    sw t0, 0x28(s0)\n    sw t1, 0x28(s0)\n"
                "    sw t0, 0x24(s0)\n    sw t1, 0x24(s0)\n    ret\n"
                ".Li2c_stop:\n"
                "    li t0, %u\n    li t1, %u\n"
                "    sw t0, 0x24(s0)\n    sw t1, 0x28(s0)\n    sw t0, 0x28(s0)\n    ret\n"
                ".Li2c_byte:\n"
                "    li t0, 8\n    li t1, %u\n    li t2, %u\n"
                ".Li2c_bit:\n"
                "    andi t3, a0, 0x80\n"
                "    beqz t3, .Li2c_lo\n"
                "    sw t1, 0x28(s0)\n    j .Li2c_clk\n"
                ".Li2c_lo:\n"
                "    sw t1, 0x24(s0)\n"
                ".Li2c_clk:\n"
                "    sw t2, 0x28(s0)\n    sw t2, 0x24(s0)\n"
                "    slli a0, a0, 1\n    addi t0, t0, -1\n    bnez t0, .Li2c_bit\n"
                "    sw t1, 0x28(s0)\n    sw t2, 0x28(s0)\n    sw t2, 0x24(s0)\n    ret\n"
                ".Lssd1306_cmd:\n"
                "    addi sp, sp, -16\n    sw ra, 0(sp)\n    sw a0, 4(sp)\n"
                "    jal ra, .Li2c_start\n"
                "    li a0, 0x78\n    jal ra, .Li2c_byte\n"
                "    li a0, 0x00\n    jal ra, .Li2c_byte\n"
                "    lw a0, 4(sp)\n    jal ra, .Li2c_byte\n"
                "    jal ra, .Li2c_stop\n"
                "    lw ra, 0(sp)\n    addi sp, sp, 16\n    ret\n",
                sda, scl, sda, scl, sda, scl);
    }
}

static void emit_device(Instruction ins) {
    if (ins.op == REPEAT_BEGIN) { asm_line(".Lrepeat:"); return; }
    if (ins.op == REPEAT_END) { asm_line("    j .Lrepeat"); return; }
    if (ins.op == WAIT_MS) {
        if (ins.x) fprintf(assembly,"    li a0, %d\n    jalr ra, 0(s1)\n",ins.x * 1000);
        return;
    }
    if (ins.op == ANTENNA_MODE) {
        emit_pin_out(ins.x);
        fprintf(assembly,"    li t0, %u\n",1u << ins.x);
        asm_line(ins.y ? "    sw t0, 0x08(s0)" : "    sw t0, 0x0c(s0)");
        return;
    }
    if (ins.op == DISP_SPI) {
        emit_pin_out(disp_cfg.sclk);
        emit_pin_out(disp_cfg.mosi);
        emit_pin_out(disp_cfg.cs);
        emit_pin_out(disp_cfg.dc);
        emit_pin_out(disp_cfg.rst);
        fprintf(assembly,"    li t0, %u\n    sw t0, 0x08(s0)\n",1u << disp_cfg.cs);
        return;
    }
    if (ins.op == DISP_I2C) {
        emit_pin_out(disp_cfg.sda);
        emit_pin_out(disp_cfg.scl);
        fprintf(assembly,"    li t0, %u\n    sw t0, 0x28(s0)\n",
                (1u << disp_cfg.sda) | (1u << disp_cfg.scl));
        return;
    }
    if (ins.op == DISP_INIT) {
        if (ins.x == 0) {
            /* SSD1306 128x64 I2C OLED init sequence. */
            static const unsigned char init_ssd[] = {
                0xae, 0xd5, 0x80, 0xa8, 0x3f, 0xd3, 0x00, 0x40,
                0x8d, 0x14, 0x20, 0x00, 0xa1, 0xc8, 0xda, 0x12,
                0x81, 0xcf, 0xd9, 0xf1, 0xdb, 0x40, 0xa4, 0xa6, 0xaf
            };
            for (size_t i = 0; i < sizeof init_ssd; ++i)
                fprintf(assembly,"    li a0, 0x%02x\n    jal ra, .Lssd1306_cmd\n",init_ssd[i]);
        } else {
            /* ST7789 (1) / ILI9341 (2) SPI TFT init sequence. */
            unsigned rst = 1u << disp_cfg.rst;
            fprintf(assembly,"    li t0, %u\n    sw t0, 0x0c(s0)\n    li a0, 10000\n    jalr ra, 0(s1)\n"
                             "    sw t0, 0x08(s0)\n    li a0, 120000\n    jalr ra, 0(s1)\n",rst);
            asm_line("    li a0, 0x01\n    jal ra, .Ldisp_cmd\n    li a0, 120000\n    jalr ra, 0(s1)");
            asm_line("    li a0, 0x11\n    jal ra, .Ldisp_cmd\n    li a0, 120000\n    jalr ra, 0(s1)");
            asm_line("    li a0, 0x3a\n    jal ra, .Ldisp_cmd\n    li a0, 0x55\n    jal ra, .Ldisp_data");
            asm_line("    li a0, 0x36\n    jal ra, .Ldisp_cmd\n    li a0, 0x00\n    jal ra, .Ldisp_data");
            if (ins.x == 1) asm_line("    li a0, 0x21\n    jal ra, .Ldisp_cmd");
            asm_line("    li a0, 0x29\n    jal ra, .Ldisp_cmd");
        }
        return;
    }
    if (ins.op == DISP_CLEAR || ins.op == DISP_PIXEL || ins.op == DISP_RECT) {
        DisplayOp d = disp_ops[ins.x];
        if (disp_cfg.type == 0) {
            unsigned fill = d.color ? 0xff : 0x00;
            if (ins.op == DISP_CLEAR) {
                asm_line("    li a0, 0x21\n    jal ra, .Lssd1306_cmd\n"
                         "    li a0, 0\n    jal ra, .Lssd1306_cmd\n"
                         "    li a0, 127\n    jal ra, .Lssd1306_cmd\n"
                         "    li a0, 0x22\n    jal ra, .Lssd1306_cmd\n"
                         "    li a0, 0\n    jal ra, .Lssd1306_cmd\n"
                         "    li a0, 7\n    jal ra, .Lssd1306_cmd");
                fprintf(assembly,"    jal ra, .Li2c_start\n    li a0, 0x78\n    jal ra, .Li2c_byte\n"
                                 "    li a0, 0x40\n    jal ra, .Li2c_byte\n    li s2, 1024\n"
                                 ".Lssd_clr%d:\n    li a0, 0x%02x\n    jal ra, .Li2c_byte\n"
                                 "    addi s2, s2, -1\n    bnez s2, .Lssd_clr%d\n    jal ra, .Li2c_stop\n",
                        ins.x, fill, ins.x);
            } else {
                int page = d.y >> 3;
                unsigned mask = d.color ? (1u << (d.y & 7)) : 0u;
                fprintf(assembly,"    li a0, 0x21\n    jal ra, .Lssd1306_cmd\n"
                                 "    li a0, %d\n    jal ra, .Lssd1306_cmd\n"
                                 "    li a0, %d\n    jal ra, .Lssd1306_cmd\n"
                                 "    li a0, 0x22\n    jal ra, .Lssd1306_cmd\n"
                                 "    li a0, %d\n    jal ra, .Lssd1306_cmd\n"
                                 "    li a0, %d\n    jal ra, .Lssd1306_cmd\n"
                                 "    jal ra, .Li2c_start\n    li a0, 0x78\n    jal ra, .Li2c_byte\n"
                                 "    li a0, 0x40\n    jal ra, .Li2c_byte\n"
                                 "    li a0, 0x%02x\n    jal ra, .Li2c_byte\n    jal ra, .Li2c_stop\n",
                        d.x, d.x + d.w - 1, page, page, mask);
            }
        } else {
            fprintf(assembly,"    li a1, %d\n    li a2, %d\n    li a3, %d\n    li a4, %d\n    li a5, 0x%x\n    jal ra, .Ldisp_rect\n",
                    d.x, d.y, d.w, d.h, (unsigned)d.color);
        }
        return;
    }
    int pin = ins.x;
    fprintf(assembly,"    li t0, %u\n",1u << pin);
    if (ins.op == PIN_OUT) emit_pin_out(pin);
    else asm_line(ins.op == PIN_HIGH ? "    sw t0, 0x08(s0)" : "    sw t0, 0x0c(s0)");
}

int emit_esp32(int variant) {
    chip = &chips[variant < 0 ? 0 : variant > 3 ? 3 : variant];
    bytes = 0;
    strings = 0;
    asm_line(".option norelax");
    if (has_device_ops) {
        if (count > 1024) {
            fprintf(stderr,"Error: %s device program exceeds 1024 instructions\n",chip->name);
            return 1;
        }
        startup();
        int delay = has_display_ops, gpio = has_display_ops;
        for (size_t i = 0; i < count; ++i) {
            if (code[i].op == WAIT_MS && code[i].x) delay = 1;
            if (code[i].op == PIN_OUT || code[i].op == ANTENNA_MODE) gpio = 1;
        }
        if (delay) fprintf(assembly,"    li sp, 0x%x\n    li s1, 0x%x\n",chip->stack_top,chip->delay_addr);
        if (gpio) fprintf(assembly,"    li s0, 0x%x\n",chip->gpio_base);
        execute_stream(0,inline_uart,emit_device);
        if (code[count-1].op != REPEAT_END) idle();
        if (strings) {
            fprintf(assembly,".Luart:\n    li t0, 0x%x\n",chip->uart_base);
            send_uart();
            asm_line("    ret");
        }
        if (has_display_ops) emit_display_helpers();
        asm_line("    .balign 4");
    } else {
        asm_line(".data\n.Lmessage:");
        execute(0,uart_line);
        asm_line("    .byte 0\n    .balign 4");
        startup();
        fprintf(assembly,"    li t0, 0x%x\n    lla t1, .Lmessage\n",chip->uart_base);
        send_uart();
        idle();
    }
    if (bytes > 65536) {
        fprintf(stderr,"Error: %s UART payload exceeds 64 KiB\n",chip->name);
        return 1;
    }
    return 0;
}
