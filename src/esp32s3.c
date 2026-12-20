#include "compiler.h"
#include <string.h>

/* ROM-loaded Xtensa LX7 SRAM program for ESP32-S3, no C startup.
   Uses Call0 calling convention, UART0 console (0x60000000), SYSTIMER Unit 0
   (0x60023000, 16 MHz), GPIO (0x60004000), IO_MUX (0x60009000),
   LCD_CAM (0x60041000) and GDMA (0x6003f000). */
static size_t s3_bytes;
static unsigned s3_strings;

static void s3_uart_line(const char *text) {
    size_t n = strlen(text) + 2;
    if (s3_bytes > 65536) return;
    s3_bytes += n;
    fputs("    .ascii \"", assembly);
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p < 32 || *p > 126 || *p == '"' || *p == '\\')
            fprintf(assembly, "\\%03o", (unsigned)*p);
        else fputc(*p, assembly);
    }
    asm_line("\\r\\n\"");
}

static unsigned gpio_reg_w1ts(int pin) { return pin < 32 ? 0x60004008u : 0x60004014u; }
static unsigned gpio_reg_w1tc(int pin) { return pin < 32 ? 0x6000400cu : 0x60004018u; }
static unsigned gpio_reg_en_w1ts(int pin) { return pin < 32 ? 0x60004024u : 0x60004030u; }
static unsigned gpio_reg_en_w1tc(int pin) { return pin < 32 ? 0x60004028u : 0x60004034u; }
static unsigned gpio_bit(int pin) { return 1u << (pin < 32 ? pin : pin - 32); }

static void emit_reg_write(unsigned addr, unsigned val) {
    fprintf(assembly, "    movi a2, 0x%x\n    movi a3, 0x%x\n    s32i a3, a2, 0\n", addr, val);
}

static void s3_startup(int need_timer) {
    /* Disable RTC WDT, enable SWD auto-feed, disable TIMG0 MWDT0. */
    asm_line(".text\n"
             ".align 4\n"
             ".literal_position\n"
             ".globl _start\n"
             "_start:\n"
             "    movi a1, 0x3fcd0000\n"
             "    movi a2, 0x60008000\n"
             "    movi a3, 0x50d83aa1\n"
             "    s32i a3, a2, 0xb0\n"
             "    movi a4, 0\n"
             "    s32i a4, a2, 0x98\n"
             "    s32i a4, a2, 0xb0\n"
             "    movi a5, 0x8f1d312a\n"
             "    s32i a5, a2, 0xb8\n"
             "    l32i a6, a2, 0xb4\n"
             "    movi a7, 0x80000000\n"
             "    or a6, a6, a7\n"
             "    s32i a6, a2, 0xb4\n"
             "    s32i a4, a2, 0xb8\n"
             "    movi a2, 0x6001f000\n"
             "    s32i a3, a2, 0x64\n"
             "    s32i a4, a2, 0x48\n"
             "    s32i a4, a2, 0x64");
    if (need_timer) {
        /* Enable SYSTIMER clock and Unit 0 (fixed 16 MHz). */
        emit_reg_write(0x60023000u, 0xc0000000u);
    }
}

static void s3_idle(void) {
    asm_line(".Lidle:\n    waiti 0\n    j .Lidle");
}

static void s3_uart_helpers(void) {
    asm_line(".align 4\n"
             ".literal_position\n"
             ".Luart_byte:\n"
             "    movi a3, 0x60000000\n"
             ".Luart_wait:\n"
             "    l32i a4, a3, 0x1c\n"
             "    extui a4, a4, 16, 10\n"
             "    bnez a4, .Luart_wait\n"
             "    s32i a2, a3, 0\n"
             "    ret\n"
             ".align 4\n"
             ".literal_position\n"
             ".Luart:\n"
             "    addi a1, a1, -16\n"
             "    s32i a0, a1, 0\n"
             ".Luart_next:\n"
             "    l8ui a2, a12, 0\n"
             "    beqz a2, .Luart_done\n"
             "    call0 .Luart_byte\n"
             "    addi a12, a12, 1\n"
             "    j .Luart_next\n"
             ".Luart_done:\n"
             "    l32i a0, a1, 0\n"
             "    addi a1, a1, 16\n"
             "    ret");
}

static void s3_delay_helper(void) {
    /* Busy-wait a2 microseconds using 16 MHz SYSTIMER Unit 0. */
    asm_line(".align 4\n"
             ".literal_position\n"
             ".Ldelay_us:\n"
             "    slli a2, a2, 4\n"
             "    movi a3, 0x60023000\n"
             "    movi a4, 0x40000000\n"
             "    s32i a4, a3, 4\n"
             ".Ld0:\n"
             "    l32i a5, a3, 4\n"
             "    bbci a5, 29, .Ld0\n"
             "    l32i a6, a3, 0x44\n"
             ".Ld1:\n"
             "    s32i a4, a3, 4\n"
             ".Ld2:\n"
             "    l32i a5, a3, 4\n"
             "    bbci a5, 29, .Ld2\n"
             "    l32i a7, a3, 0x44\n"
             "    sub a7, a7, a6\n"
             "    bltu a7, a2, .Ld1\n"
             "    ret");
}

static void s3_inline_uart(const char *text) {
    fprintf(assembly, "    .pushsection .data\n.Lmsg%u:\n", s3_strings);
    s3_uart_line(text);
    asm_line("    .byte 0\n    .balign 4\n    .popsection");
    fprintf(assembly, "    movi a12, .Lmsg%u\n    call0 .Luart\n", s3_strings++);
}

static void emit_pin_input(int pin, int sig) {
    /* Route physical pin into peripheral input signal via GPIO matrix. */
    emit_reg_write(0x60009004u + 4u * (unsigned)pin, 0x1200u);
    emit_reg_write(gpio_reg_en_w1tc(pin), gpio_bit(pin));
    emit_reg_write(0x60004154u + 4u * (unsigned)sig, 0x80u | (unsigned)pin);
}

static void emit_pin_open_drain(int pin) {
    /* Open-drain output with weak internal pull-up, released high. */
    emit_reg_write(gpio_reg_w1tc(pin), gpio_bit(pin));
    emit_reg_write(gpio_reg_en_w1tc(pin), gpio_bit(pin));
    emit_reg_write(0x60004074u + 4u * (unsigned)pin, 0x4u);
    emit_reg_write(0x60004554u + 4u * (unsigned)pin, 0x500u);
    emit_reg_write(0x60009004u + 4u * (unsigned)pin, 0x1300u);
}

static void s3_cam_helpers(void) {
    int sda = cam_cfg.siod, scl = cam_cfg.sioc;
    /* Open-drain SCCB bit-bang driver (~100 kHz via 5 us half-periods). */
    asm_line(".align 4\n.literal_position\n.Lsccb_sda_lo:");
    emit_reg_write(gpio_reg_en_w1ts(sda), gpio_bit(sda));
    asm_line("    ret\n.align 4\n.literal_position\n.Lsccb_sda_hi:");
    emit_reg_write(gpio_reg_en_w1tc(sda), gpio_bit(sda));
    asm_line("    ret\n.align 4\n.literal_position\n.Lsccb_scl_lo:");
    emit_reg_write(gpio_reg_en_w1ts(scl), gpio_bit(scl));
    asm_line("    ret\n.align 4\n.literal_position\n.Lsccb_scl_hi:");
    emit_reg_write(gpio_reg_en_w1tc(scl), gpio_bit(scl));
    asm_line("    ret");

    /* Send 8 bits in a15 MSB-first, followed by SCCB 9th don't-care cycle. */
    asm_line(".align 4\n"
             ".literal_position\n"
             ".Lsccb_byte:\n"
             "    addi a1, a1, -16\n"
             "    s32i a0, a1, 0\n"
             "    s32i a14, a1, 4\n"
             "    movi a14, 8\n"
             ".Lsccb_bit:\n"
             "    bbci a15, 7, .Lsccb_zero\n"
             "    call0 .Lsccb_sda_hi\n"
             "    j .Lsccb_clk\n"
             ".Lsccb_zero:\n"
             "    call0 .Lsccb_sda_lo\n"
             ".Lsccb_clk:\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_scl_hi\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_scl_lo\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    slli a15, a15, 1\n"
             "    addi a14, a14, -1\n"
             "    bnez a14, .Lsccb_bit\n"
             "    call0 .Lsccb_sda_hi\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_scl_hi\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_scl_lo\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    l32i a14, a1, 4\n"
             "    l32i a0, a1, 0\n"
             "    addi a1, a1, 16\n"
             "    ret");

    /* 3-phase SCCB write (8-bit reg): a12 = write addr, a13 = reg, a14 = val. */
    asm_line(".align 4\n"
             ".literal_position\n"
             ".Lsccb_write:\n"
             "    addi a1, a1, -16\n"
             "    s32i a0, a1, 0\n"
             "    call0 .Lsccb_sda_hi\n"
             "    call0 .Lsccb_scl_hi\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_sda_lo\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_scl_lo\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    mov a15, a12\n"
             "    call0 .Lsccb_byte\n"
             "    mov a15, a13\n"
             "    call0 .Lsccb_byte\n"
             "    mov a15, a14\n"
             "    call0 .Lsccb_byte\n"
             "    call0 .Lsccb_sda_lo\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_scl_hi\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_sda_hi\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    l32i a0, a1, 0\n"
             "    addi a1, a1, 16\n"
             "    ret");

    /* 4-phase SCCB write (16-bit reg for OV3660): a12=addr(0x78), a13=reg16, a14=val. */
    asm_line(".align 4\n"
             ".literal_position\n"
             ".Lsccb_write16:\n"
             "    addi a1, a1, -16\n"
             "    s32i a0, a1, 0\n"
             "    call0 .Lsccb_sda_hi\n"
             "    call0 .Lsccb_scl_hi\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_sda_lo\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_scl_lo\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    mov a15, a12\n"
             "    call0 .Lsccb_byte\n"
             "    srli a15, a13, 8\n"
             "    call0 .Lsccb_byte\n"
             "    mov a15, a13\n"
             "    call0 .Lsccb_byte\n"
             "    mov a15, a14\n"
             "    call0 .Lsccb_byte\n"
             "    call0 .Lsccb_sda_lo\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_scl_hi\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    call0 .Lsccb_sda_hi\n"
             "    movi a2, 5\n"
             "    call0 .Ldelay_us\n"
             "    l32i a0, a1, 0\n"
             "    addi a1, a1, 16\n"
             "    ret");

    /* Write (reg_hi, reg_lo, val) table at a11 terminated by (0xff, 0xff, 0xff) to OV3660 (0x78). */
    asm_line(".align 4\n"
             ".literal_position\n"
             ".Lsccb_table16:\n"
             "    addi a1, a1, -16\n"
             "    s32i a0, a1, 0\n"
             "    movi a12, 0x78\n"
             ".Lsccb_t16loop:\n"
             "    l8ui a13, a11, 0\n"
             "    l8ui a15, a11, 1\n"
             "    l8ui a14, a11, 2\n"
             "    movi a2, 0xff\n"
             "    beq a13, a2, .Lsccb_t16done\n"
             "    slli a13, a13, 8\n"
             "    or a13, a13, a15\n"
             "    call0 .Lsccb_write16\n"
             "    addi a11, a11, 3\n"
             "    j .Lsccb_t16loop\n"
             ".Lsccb_t16done:\n"
             "    l32i a0, a1, 0\n"
             "    addi a1, a1, 16\n"
             "    ret");

    /* Write (reg, val) table at a11 terminated by (0xfe, 0xfe) to OV2640 (0x60). */
    asm_line(".align 4\n"
             ".literal_position\n"
             ".Lsccb_table:\n"
             "    addi a1, a1, -16\n"
             "    s32i a0, a1, 0\n"
             "    movi a12, 0x60\n"
             ".Lsccb_tloop:\n"
             "    l8ui a13, a11, 0\n"
             "    l8ui a14, a11, 1\n"
             "    movi a2, 0xfe\n"
             "    beq a13, a2, .Lsccb_tdone\n"
             "    call0 .Lsccb_write\n"
             "    addi a11, a11, 2\n"
             "    j .Lsccb_tloop\n"
             ".Lsccb_tdone:\n"
             "    l32i a0, a1, 0\n"
             "    addi a1, a1, 16\n"
             "    ret");

    if (cam_cfg.initialized) {
        /* Capture one QQVGA (160x120) YUV422 frame via LCD_CAM + GDMA RX CH0
           into 0x3fca0000 (38,400 bytes) and stream 19,200 Y bytes as PGM P5. */
        asm_line(".align 4\n"
                 ".literal_position\n"
                 ".Lcam_capture:\n"
                 "    addi a1, a1, -16\n"
                 "    s32i a0, a1, 0\n"
                 "    movi a2, 0x3fc9f000\n"
                 "    movi a3, 0x3fca0000\n"
                 "    movi a4, 0x80000f00\n"
                 "    movi a5, 10\n"
                 ".Ldesc_loop:\n"
                 "    s32i a4, a2, 0\n"
                 "    s32i a3, a2, 4\n"
                 "    addi a6, a2, 12\n"
                 "    addi a5, a5, -1\n"
                 "    bnez a5, .Ldesc_next\n"
                 "    movi a6, 0\n"
                 ".Ldesc_next:\n"
                 "    s32i a6, a2, 8\n"
                 "    addi a2, a2, 12\n"
                 "    movi a7, 3840\n"
                 "    add a3, a3, a7\n"
                 "    bnez a5, .Ldesc_loop\n"
                 "    movi a2, 0x6003f000\n"
                 "    movi a3, 1\n"
                 "    s32i a3, a2, 0\n"
                 "    movi a3, 0\n"
                 "    s32i a3, a2, 0\n"
                 "    movi a4, 0x60041000\n"
                 "    movi a5, 0xc0000000\n"
                 "    s32i a5, a4, 8\n"
                 "    s32i a3, a4, 8\n"
                 "    movi a5, 0x3f\n"
                 "    s32i a5, a2, 0x14\n"
                 "    movi a5, 0x19f000\n"
                 "    s32i a5, a2, 0x20\n"
                 "    movi a5, 0x20000000\n"
                 "    s32i a5, a4, 8\n"
                 "    l32i a6, a4, 4\n"
                 "    movi a7, 0x10\n"
                 "    or a6, a6, a7\n"
                 "    s32i a6, a4, 4\n"
                 ".Lcam_wait:\n"
                 "    l32i a5, a2, 8\n"
                 "    bbci a5, 1, .Lcam_wait\n"
                 "    s32i a3, a4, 8\n"
                 "    movi a12, .Lpgm_hdr\n"
                 "    call0 .Luart\n"
                 "    movi a12, 0x3fca0000\n"
                 "    movi a13, 19200\n"
                 ".Lpgm_px:\n"
                 "    l8ui a2, a12, 0\n"
                 "    call0 .Luart_byte\n"
                 "    addi a12, a12, 2\n"
                 "    addi a13, a13, -1\n"
                 "    bnez a13, .Lpgm_px\n"
                 "    l32i a0, a1, 0\n"
                 "    addi a1, a1, 16\n"
                 "    ret");

        /* OV2640 QQVGA (160x120) YUV422 initialization table and PGM header. */
        asm_line(".data\n"
                 ".Lpgm_hdr:\n"
                 "    .ascii \"P5\\n160 120\\n255\\n\"\n"
                 "    .byte 0\n"
                 ".Lov2640_qqvga:\n"
                 "    .byte 0xff, 0x00, 0x2c, 0xff, 0x2e, 0xdf, 0xff, 0x01\n"
                 "    .byte 0x3c, 0x32, 0x11, 0x01, 0x09, 0x02, 0x04, 0x28\n"
                 "    .byte 0x13, 0xe5, 0x14, 0x48, 0x2c, 0x0c, 0x33, 0x78\n"
                 "    .byte 0x3a, 0x33, 0x3b, 0xfb, 0x3e, 0x00, 0x43, 0x11\n"
                 "    .byte 0x16, 0x10, 0x39, 0x92, 0x35, 0xda, 0x22, 0x1a\n"
                 "    .byte 0x37, 0xc3, 0x23, 0x00, 0x34, 0xc0, 0x36, 0x1a\n"
                 "    .byte 0x06, 0x88, 0x07, 0xc0, 0x0d, 0x87, 0x0e, 0x41\n"
                 "    .byte 0x4c, 0x00, 0x48, 0x00, 0x5b, 0x00, 0x42, 0x03\n"
                 "    .byte 0x4a, 0x81, 0x21, 0x99, 0x24, 0x40, 0x25, 0x38\n"
                 "    .byte 0x26, 0x82, 0x5c, 0x00, 0x63, 0x00, 0x46, 0x22\n"
                 "    .byte 0x0c, 0x3c, 0x61, 0x70, 0x62, 0x80, 0x7c, 0x05\n"
                 "    .byte 0x20, 0x80, 0x28, 0x30, 0x6c, 0x00, 0x6d, 0x80\n"
                 "    .byte 0x6e, 0x00, 0x70, 0x02, 0x71, 0x94, 0x73, 0xc1\n"
                 "    .byte 0x12, 0x40, 0x17, 0x11, 0x18, 0x43, 0x19, 0x00\n"
                 "    .byte 0x1a, 0x4b, 0x32, 0x09, 0x37, 0xc0, 0x4f, 0x60\n"
                 "    .byte 0x50, 0xa8, 0x6d, 0x00, 0x3d, 0x38, 0xff, 0x00\n"
                 "    .byte 0xe5, 0x7f, 0xf9, 0xc0, 0x41, 0x24, 0xe0, 0x14\n"
                 "    .byte 0x76, 0xff, 0x33, 0xa0, 0x42, 0x20, 0x43, 0x18\n"
                 "    .byte 0x4c, 0x00, 0x87, 0xd5, 0x88, 0x3f, 0xd7, 0x03\n"
                 "    .byte 0xd9, 0x10, 0xd3, 0x82, 0xc8, 0x08, 0xc9, 0x80\n"
                 "    .byte 0x7c, 0x00, 0x7d, 0x00, 0x7c, 0x03, 0x7d, 0x48\n"
                 "    .byte 0x7d, 0x48, 0x7c, 0x08, 0x7d, 0x20, 0x7d, 0x10\n"
                 "    .byte 0x7d, 0x0e, 0x90, 0x00, 0x91, 0x0e, 0x91, 0x1a\n"
                 "    .byte 0x91, 0x31, 0x91, 0x5a, 0x91, 0x69, 0x91, 0x75\n"
                 "    .byte 0x91, 0x7e, 0x91, 0x88, 0x91, 0x8f, 0x91, 0x96\n"
                 "    .byte 0x91, 0xa3, 0x91, 0xaf, 0x91, 0xc4, 0x91, 0xd7\n"
                 "    .byte 0x91, 0xe8, 0x91, 0x20, 0x92, 0x00, 0x93, 0x06\n"
                 "    .byte 0x93, 0xe3, 0x93, 0x05, 0x93, 0x05, 0x93, 0x00\n"
                 "    .byte 0x93, 0x04, 0x93, 0x00, 0x93, 0x00, 0x93, 0x00\n"
                 "    .byte 0x93, 0x00, 0x93, 0x00, 0x93, 0x00, 0x93, 0x00\n"
                 "    .byte 0x96, 0x00, 0x97, 0x08, 0x97, 0x19, 0x97, 0x02\n"
                 "    .byte 0x97, 0x0c, 0x97, 0x24, 0x97, 0x30, 0x97, 0x28\n"
                 "    .byte 0x97, 0x26, 0x97, 0x02, 0x97, 0x98, 0x97, 0x80\n"
                 "    .byte 0x97, 0x00, 0x97, 0x00, 0xc3, 0xed, 0xa4, 0x00\n"
                 "    .byte 0xa8, 0x00, 0xc5, 0x11, 0xc6, 0x51, 0xbf, 0x80\n"
                 "    .byte 0xc7, 0x10, 0xb6, 0x66, 0xb8, 0xa5, 0xb7, 0x64\n"
                 "    .byte 0xb9, 0x7c, 0xb3, 0xaf, 0xb4, 0x97, 0xb5, 0xff\n"
                 "    .byte 0xb0, 0xc5, 0xb1, 0x94, 0xb2, 0x0f, 0xc4, 0x5c\n"
                 "    .byte 0xc0, 0x64, 0xc1, 0x4b, 0x8c, 0x00, 0x86, 0x3d\n"
                 "    .byte 0x50, 0x00, 0x51, 0xc8, 0x52, 0x96, 0x53, 0x00\n"
                 "    .byte 0x54, 0x00, 0x55, 0x00, 0x5a, 0x28, 0x5b, 0x1e\n"
                 "    .byte 0x5c, 0x00, 0xd3, 0x04, 0xda, 0x00, 0xe0, 0x00\n"
                 "    .byte 0xfe, 0xfe\n"
                 ".Lov3660_qqvga:\n"
                 "    .byte 0x31, 0x03, 0x11, 0x30, 0x08, 0x82\n"
                 "    .byte 0x30, 0x17, 0xff, 0x30, 0x18, 0xff\n"
                 "    .byte 0x30, 0x34, 0x18, 0x30, 0x35, 0x21\n"
                 "    .byte 0x30, 0x36, 0x46, 0x30, 0x37, 0x13\n"
                 "    .byte 0x31, 0x08, 0x01, 0x36, 0x30, 0x3d\n"
                 "    .byte 0x38, 0x08, 0x00, 0x38, 0x09, 0xa0\n"
                 "    .byte 0x38, 0x0a, 0x00, 0x38, 0x0b, 0x78\n"
                 "    .byte 0x38, 0x0c, 0x07, 0x38, 0x0d, 0x68\n"
                 "    .byte 0x38, 0x0e, 0x03, 0x38, 0x0f, 0xd8\n"
                 "    .byte 0x43, 0x00, 0x30, 0x50, 0x1f, 0x00\n"
                 "    .byte 0x30, 0x08, 0x02\n"
                 "    .byte 0xff, 0xff, 0xff\n"
                 "    .balign 4");
    }
}

static void s3_lora_helpers(void) {
    int sclk = lora_cfg.sclk, mosi = lora_cfg.mosi, miso = lora_cfg.miso;
    int cs = lora_cfg.cs, busy = lora_cfg.busy;
    unsigned in_reg = busy < 32 ? 0x6000403cu : 0x60004040u;
    unsigned busy_bit = busy < 32 ? (unsigned)busy : (unsigned)(busy - 32);
    (void)miso;

    /* Wait until SX1262 BUSY pin goes low. */
    asm_line(".align 4\n.literal_position\n.Llora_busy:");
    fprintf(assembly,
            "    movi a2, 0x%x\n"
            ".Llora_bw:\n"
            "    l32i a3, a2, 0\n"
            "    extui a3, a3, %u, 1\n"
            "    bnez a3, .Llora_bw\n"
            "    ret\n", in_reg, busy_bit);

    /* Bit-bang one SPI byte in a15 MSB-first. */
    asm_line(".align 4\n.literal_position\n.Llora_spi_byte:\n"
             "    addi a1, a1, -16\n"
             "    s32i a0, a1, 0\n"
             "    movi a14, 8\n"
             ".Llora_bit:\n"
             "    bbci a15, 7, .Llora_lo\n");
    emit_reg_write(gpio_reg_w1ts(mosi), gpio_bit(mosi));
    asm_line("    j .Llora_clk\n.Llora_lo:");
    emit_reg_write(gpio_reg_w1tc(mosi), gpio_bit(mosi));
    asm_line(".Llora_clk:");
    emit_reg_write(gpio_reg_w1ts(sclk), gpio_bit(sclk));
    emit_reg_write(gpio_reg_w1tc(sclk), gpio_bit(sclk));
    asm_line("    slli a15, a15, 1\n"
             "    addi a14, a14, -1\n"
             "    bnez a14, .Llora_bit\n"
             "    l32i a0, a1, 0\n"
             "    addi a1, a1, 16\n"
             "    ret");

    /* Send 2-byte SX1262 command: a12 = opcode, a13 = arg byte. */
    asm_line(".align 4\n.literal_position\n.Llora_cmd2:\n"
             "    addi a1, a1, -16\n"
             "    s32i a0, a1, 0\n"
             "    call0 .Llora_busy");
    emit_reg_write(gpio_reg_w1tc(cs), gpio_bit(cs));
    asm_line("    mov a15, a12\n    call0 .Llora_spi_byte\n"
             "    mov a15, a13\n    call0 .Llora_spi_byte");
    emit_reg_write(gpio_reg_w1ts(cs), gpio_bit(cs));
    asm_line("    l32i a0, a1, 0\n"
             "    addi a1, a1, 16\n"
             "    ret");
}

static void s3_oled_helpers(void) {
    if (!disp_cfg.has_i2c) return;
    int sda = disp_cfg.sda, scl = disp_cfg.scl;
    asm_line(".align 4\n.literal_position\n.Ls3_i2c_start:");
    emit_reg_write(gpio_reg_en_w1tc(sda), gpio_bit(sda));
    emit_reg_write(gpio_reg_en_w1tc(scl), gpio_bit(scl));
    emit_reg_write(gpio_reg_en_w1ts(sda), gpio_bit(sda));
    emit_reg_write(gpio_reg_en_w1ts(scl), gpio_bit(scl));
    asm_line("    ret\n.align 4\n.literal_position\n.Ls3_i2c_stop:");
    emit_reg_write(gpio_reg_en_w1ts(sda), gpio_bit(sda));
    emit_reg_write(gpio_reg_en_w1tc(scl), gpio_bit(scl));
    emit_reg_write(gpio_reg_en_w1tc(sda), gpio_bit(sda));
    asm_line("    ret\n.align 4\n.literal_position\n.Ls3_i2c_byte:\n"
             "    movi a14, 8\n.Ls3_ibit:\n    bbci a15, 7, .Ls3_ilo");
    emit_reg_write(gpio_reg_en_w1tc(sda), gpio_bit(sda));
    asm_line("    j .Ls3_iclk\n.Ls3_ilo:");
    emit_reg_write(gpio_reg_en_w1ts(sda), gpio_bit(sda));
    asm_line(".Ls3_iclk:");
    emit_reg_write(gpio_reg_en_w1tc(scl), gpio_bit(scl));
    emit_reg_write(gpio_reg_en_w1ts(scl), gpio_bit(scl));
    asm_line("    slli a15, a15, 1\n    addi a14, a14, -1\n    bnez a14, .Ls3_ibit");
    emit_reg_write(gpio_reg_en_w1tc(sda), gpio_bit(sda));
    emit_reg_write(gpio_reg_en_w1tc(scl), gpio_bit(scl));
    emit_reg_write(gpio_reg_en_w1ts(scl), gpio_bit(scl));
    asm_line("    ret\n.align 4\n.literal_position\n.Ls3_oled_cmd:\n"
             "    addi a1, a1, -16\n    s32i a0, a1, 0\n"
             "    s32i a12, a1, 4\n"
             "    call0 .Ls3_i2c_start\n"
             "    movi a15, 0x78\n    call0 .Ls3_i2c_byte\n"
             "    movi a15, 0x00\n    call0 .Ls3_i2c_byte\n"
             "    l32i a15, a1, 4\n    call0 .Ls3_i2c_byte\n"
             "    call0 .Ls3_i2c_stop\n"
             "    l32i a0, a1, 0\n    addi a1, a1, 16\n    ret");
}

static void emit_pin_out_s3(int pin) {
    emit_reg_write(gpio_reg_w1tc(pin), gpio_bit(pin));
    emit_reg_write(0x60004554u + 4u * (unsigned)pin, 0x500u);
    emit_reg_write(0x60009004u + 4u * (unsigned)pin, 0x1800u);
    emit_reg_write(gpio_reg_en_w1ts(pin), gpio_bit(pin));
}

static void s3_emit_device(Instruction ins) {
    if (ins.op == REPEAT_BEGIN) { asm_line(".Lrepeat:"); return; }
    if (ins.op == REPEAT_END) { asm_line("    j .Lrepeat"); return; }
    if (ins.op == WAIT_MS) {
        if (ins.x) fprintf(assembly, "    movi a2, %d\n    call0 .Ldelay_us\n", ins.x * 1000);
        return;
    }
    if (ins.op == PIN_OUT) { emit_pin_out_s3(ins.x); return; }
    if (ins.op == PIN_HIGH || ins.op == PIN_LOW) {
        int pin = ins.x;
        emit_reg_write(ins.op == PIN_HIGH ? gpio_reg_w1ts(pin) : gpio_reg_w1tc(pin), gpio_bit(pin));
        return;
    }
    if (ins.op == ANTENNA_MODE) {
        emit_pin_out_s3(ins.x);
        emit_reg_write(ins.y ? gpio_reg_w1ts(ins.x) : gpio_reg_w1tc(ins.x), gpio_bit(ins.x));
        return;
    }
    if (ins.op == LORA_SPI) {
        emit_pin_out_s3(lora_cfg.sclk);
        emit_pin_out_s3(lora_cfg.mosi);
        emit_pin_out_s3(lora_cfg.cs);
        emit_pin_out_s3(lora_cfg.rst);
        emit_reg_write(gpio_reg_w1ts(lora_cfg.cs), gpio_bit(lora_cfg.cs));
        emit_reg_write(gpio_reg_w1ts(lora_cfg.rst), gpio_bit(lora_cfg.rst));
        emit_reg_write(0x60009004u + 4u * (unsigned)lora_cfg.miso, 0x1200u);
        emit_reg_write(gpio_reg_en_w1tc(lora_cfg.miso), gpio_bit(lora_cfg.miso));
        emit_reg_write(0x60009004u + 4u * (unsigned)lora_cfg.busy, 0x1200u);
        emit_reg_write(gpio_reg_en_w1tc(lora_cfg.busy), gpio_bit(lora_cfg.busy));
        emit_reg_write(0x60009004u + 4u * (unsigned)lora_cfg.dio1, 0x1200u);
        emit_reg_write(gpio_reg_en_w1tc(lora_cfg.dio1), gpio_bit(lora_cfg.dio1));
        return;
    }
    if (ins.op == LORA_INIT) {
        /* Reset SX1262, SetStandby(STDBY_RC=0), SetPacketType(LoRa=1),
           SetRfFrequency(freq_mhz * 2^25 / 32). */
        unsigned rf_freq = (unsigned)(((unsigned long long)ins.x << 25) / 32ULL);
        emit_reg_write(gpio_reg_w1tc(lora_cfg.rst), gpio_bit(lora_cfg.rst));
        asm_line("    movi a2, 10000\n    call0 .Ldelay_us");
        emit_reg_write(gpio_reg_w1ts(lora_cfg.rst), gpio_bit(lora_cfg.rst));
        asm_line("    movi a2, 10000\n    call0 .Ldelay_us\n"
                 "    movi a12, 0x80\n    movi a13, 0x00\n    call0 .Llora_cmd2\n" /* SetStandby(RC) */
                 "    movi a12, 0x8a\n    movi a13, 0x01\n    call0 .Llora_cmd2\n" /* SetPacketType(LoRa) */
                 "    call0 .Llora_busy");
        emit_reg_write(gpio_reg_w1tc(lora_cfg.cs), gpio_bit(lora_cfg.cs));
        fprintf(assembly,
                "    movi a15, 0x86\n    call0 .Llora_spi_byte\n" /* SetRfFrequency */
                "    movi a15, 0x%x\n    call0 .Llora_spi_byte\n"
                "    movi a15, 0x%x\n    call0 .Llora_spi_byte\n"
                "    movi a15, 0x%x\n    call0 .Llora_spi_byte\n"
                "    movi a15, 0x%x\n    call0 .Llora_spi_byte\n",
                (rf_freq >> 24) & 0xffu, (rf_freq >> 16) & 0xffu,
                (rf_freq >> 8) & 0xffu, rf_freq & 0xffu);
        emit_reg_write(gpio_reg_w1ts(lora_cfg.cs), gpio_bit(lora_cfg.cs));
        return;
    }
    if (ins.op == LORA_TX) {
        fprintf(assembly,
                "    movi a12, 0x%x\n    movi a13, 0x%x\n    call0 .Llora_cmd2\n",
                (unsigned)ins.x, (unsigned)ins.y);
        return;
    }
    if (ins.op == DISP_SPI) {
        emit_pin_out_s3(disp_cfg.sclk);
        emit_pin_out_s3(disp_cfg.mosi);
        emit_pin_out_s3(disp_cfg.cs);
        emit_pin_out_s3(disp_cfg.dc);
        emit_pin_out_s3(disp_cfg.rst);
        emit_reg_write(gpio_reg_w1ts(disp_cfg.cs), gpio_bit(disp_cfg.cs));
        emit_reg_write(gpio_reg_w1ts(disp_cfg.rst), gpio_bit(disp_cfg.rst));
        return;
    }
    if (ins.op == DISP_INIT && (ins.x == 3 || ins.x == 4) && disp_cfg.has_spi) {
        /* E6 Spectra 6 e-paper (3) or 172x640 IPS panel (4) reset & init pulse sequence. */
        emit_reg_write(gpio_reg_w1tc(disp_cfg.rst), gpio_bit(disp_cfg.rst));
        asm_line("    movi a2, 10000\n    call0 .Ldelay_us");
        emit_reg_write(gpio_reg_w1ts(disp_cfg.rst), gpio_bit(disp_cfg.rst));
        asm_line("    movi a2, 20000\n    call0 .Ldelay_us");
        return;
    }
    if (ins.op == DISP_I2C) {
        emit_pin_open_drain(disp_cfg.sda);
        emit_pin_open_drain(disp_cfg.scl);
        return;
    }
    if (ins.op == DISP_INIT && ins.x == 0 && disp_cfg.has_i2c) {
        static const unsigned char init_ssd[] = {
            0xae, 0xd5, 0x80, 0xa8, 0x3f, 0xd3, 0x00, 0x40,
            0x8d, 0x14, 0x20, 0x00, 0xa1, 0xc8, 0xda, 0x12,
            0x81, 0xcf, 0xd9, 0xf1, 0xdb, 0x40, 0xa4, 0xa6, 0xaf
        };
        for (size_t i = 0; i < sizeof init_ssd; ++i)
            fprintf(assembly, "    movi a12, 0x%02x\n    call0 .Ls3_oled_cmd\n", init_ssd[i]);
        return;
    }
    if ((ins.op == DISP_CLEAR || ins.op == DISP_PIXEL || ins.op == DISP_RECT) && disp_cfg.has_spi && !disp_cfg.has_i2c) {
        /* E6 e-paper SPI draw marker (color in disp_ops[ins.x].color). */
        emit_reg_write(gpio_reg_w1tc(disp_cfg.cs), gpio_bit(disp_cfg.cs));
        emit_reg_write(gpio_reg_w1ts(disp_cfg.cs), gpio_bit(disp_cfg.cs));
        return;
    }
    if ((ins.op == DISP_CLEAR || ins.op == DISP_PIXEL || ins.op == DISP_RECT) && disp_cfg.has_i2c) {
        DisplayOp d = disp_ops[ins.x];
        unsigned fill = d.color ? 0xff : 0x00;
        asm_line("    movi a12, 0x21\n    call0 .Ls3_oled_cmd");
        fprintf(assembly, "    movi a12, %d\n    call0 .Ls3_oled_cmd\n", d.x);
        fprintf(assembly, "    movi a12, %d\n    call0 .Ls3_oled_cmd\n", d.x + d.w - 1);
        asm_line("    movi a12, 0x22\n    call0 .Ls3_oled_cmd");
        fprintf(assembly, "    movi a12, %d\n    call0 .Ls3_oled_cmd\n", d.y >> 3);
        fprintf(assembly, "    movi a12, %d\n    call0 .Ls3_oled_cmd\n", (d.y + d.h - 1) >> 3);
        asm_line("    call0 .Ls3_i2c_start\n    movi a15, 0x78\n    call0 .Ls3_i2c_byte\n"
                 "    movi a15, 0x40\n    call0 .Ls3_i2c_byte");
        fprintf(assembly, "    movi a15, 0x%02x\n    call0 .Ls3_i2c_byte\n    call0 .Ls3_i2c_stop\n", fill);
        return;
    }
    if (ins.op == CAM_SCCB) {
        emit_pin_open_drain(cam_cfg.siod);
        emit_pin_open_drain(cam_cfg.sioc);
        return;
    }
    if (ins.op == CAM_SYNC || ins.op == CAM_DATA || ins.op == CAM_SENSOR) return;
    if (ins.op == CAM_INIT) {
        unsigned div = (unsigned)(160 / ins.x);
        if (div < 2) div = 2;
        if (div > 255) div = 255;
        /* Enable GDMA (bit 6) and LCD_CAM (bit 8) clocks, pulse resets. */
        asm_line("    movi a2, 0x600c001c\n"
                 "    l32i a3, a2, 0\n"
                 "    movi a4, 0x140\n"
                 "    or a3, a3, a4\n"
                 "    s32i a3, a2, 0\n"
                 "    movi a2, 0x600c0024\n"
                 "    l32i a3, a2, 0\n"
                 "    or a3, a3, a4\n"
                 "    s32i a3, a2, 0\n"
                 "    xor a3, a3, a4\n"
                 "    s32i a3, a2, 0");
        /* Route XCLK output via CAM_CLK_IDX (149) and enable LCD_CAM clock. */
        emit_reg_write(0x60004554u + 4u * (unsigned)cam_cfg.xclk, 0x495u);
        emit_reg_write(0x60009004u + 4u * (unsigned)cam_cfg.xclk, 0x1800u);
        emit_reg_write(gpio_reg_en_w1ts(cam_cfg.xclk), gpio_bit(cam_cfg.xclk));
        /* CAM_CLK_SEL=3 (160 MHz), CAM_CLKM_DIV_NUM=div, CAM_VS_EOF_EN=1, CAM_UPDATE=1. */
        unsigned ctrl = (3u << 29) | (div << 9) | (1u << 8) | (1u << 4);
        emit_reg_write(0x60041004u, ctrl);
        emit_reg_write(0x60041008u, 0u);
        emit_reg_write(0x6004100cu, 0u);
        /* Route DVP input signals: PCLK(149), HREF(150), VSYNC(152), D0..D7(133..140). */
        emit_pin_input(cam_cfg.pclk, 149);
        emit_pin_input(cam_cfg.href, 150);
        emit_pin_input(cam_cfg.vsync, 152);
        for (int i = 0; i < 8; ++i) emit_pin_input(cam_cfg.data[i], 133 + i);
        /* Connect GDMA RX Channel 0 to LCD_CAM (peripheral ID 5). */
        emit_reg_write(0x6003f048u, 5u);
        if (ins.y == 3660) {
            /* OV3660: software reset (0x3008=0x82), wait 10 ms, load QQVGA YUV422. */
            asm_line("    movi a2, 20000\n"
                     "    call0 .Ldelay_us\n"
                     "    movi a12, 0x78\n"
                     "    movi a13, 0x3008\n"
                     "    movi a14, 0x82\n"
                     "    call0 .Lsccb_write16\n"
                     "    movi a2, 10000\n"
                     "    call0 .Ldelay_us\n"
                     "    movi a11, .Lov3660_qqvga\n"
                     "    call0 .Lsccb_table16");
        } else {
            /* Wait 20 ms for sensor startup, reset OV2640, wait 10 ms, load QQVGA YUV422. */
            asm_line("    movi a2, 20000\n"
                     "    call0 .Ldelay_us\n"
                     "    movi a12, 0x60\n"
                     "    movi a13, 0xff\n"
                     "    movi a14, 0x01\n"
                     "    call0 .Lsccb_write\n"
                     "    movi a12, 0x60\n"
                     "    movi a13, 0x12\n"
                     "    movi a14, 0x80\n"
                     "    call0 .Lsccb_write\n"
                     "    movi a2, 10000\n"
                     "    call0 .Ldelay_us\n"
                     "    movi a11, .Lov2640_qqvga\n"
                     "    call0 .Lsccb_table");
        }
        return;
    }
    if (ins.op == CAM_REG) {
        fprintf(assembly,
                "    movi a12, 0x%x\n"
                "    movi a13, 0x%x\n"
                "    movi a14, 0x%x\n"
                "    call0 %s\n",
                (unsigned)(ins.verb << 1), (unsigned)ins.x, (unsigned)ins.y,
                (ins.x > 255 || cam_cfg.sensor == 3660) ? ".Lsccb_write16" : ".Lsccb_write");
        return;
    }
    if (ins.op == CAM_CAPTURE) {
        asm_line("    call0 .Lcam_capture");
    }
}

int emit_esp32s3(void) {
    s3_bytes = 0;
    s3_strings = 0;
    if (has_device_ops) {
        if (count > 1024) {
            fputs("Error: ESP32-S3 device program exceeds 1024 instructions\n", stderr);
            return 1;
        }
        int delay = has_cam_ops || has_lora_ops || has_display_ops;
        for (size_t i = 0; i < count; ++i)
            if (code[i].op == WAIT_MS && code[i].x) delay = 1;
        s3_startup(delay);
        execute_stream(0, s3_inline_uart, s3_emit_device);
        if (code[count - 1].op != REPEAT_END) s3_idle();
        if (s3_strings || has_cam_ops) s3_uart_helpers();
        if (delay) s3_delay_helper();
        if (has_cam_ops) s3_cam_helpers();
        if (has_lora_ops) s3_lora_helpers();
        if (has_display_ops) s3_oled_helpers();
    } else {
        asm_line(".data\n.Lmessage:");
        execute(0, s3_uart_line);
        asm_line("    .byte 0\n    .balign 4");
        s3_startup(0);
        asm_line("    movi a12, .Lmessage\n    call0 .Luart");
        s3_idle();
        s3_uart_helpers();
    }
    if (s3_bytes > 65536) {
        fputs("Error: ESP32-S3 UART payload exceeds 64 KiB\n", stderr);
        return 1;
    }
    return 0;
}
