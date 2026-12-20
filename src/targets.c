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

static const char *names[] = {
    "linux-arm64", "macos-x64", "macos-arm64",
    "windows-x64", "windows-arm64", "linux-x64", "linux-riscv",
    "freebsd-x64", "freebsd-arm64", "openbsd-x64", "openbsd-arm64", "netbsd-x64", "netbsd-arm64",
    "linux-ppc64le", "linux-sparc64", "cuda-ptx",
    "android-arm64", "android-armv7", "android-x64", "android-x86",
    "sensecap-m4-square", "sensecap-multi", "linkstar-h68k-v2", "recomputer-j4012", "recomputer-j4012-super",
    "rpi-armv6", "rpi-armv7", "rpi-arm64",
    "esp8266", "esp8266-nodemcu", "esp8266-d1-mini", "esp32", "esp32-devkitc-32", "esp32-d1-mini", "esp32-st7789-19", "esp32-2432s028r", "esp32-c3", "xteink-x3", "esp32-c5",
    "esp32-c6", "m5stack-nanoc6", "esp32-c6-watch", "esp32-p4", "esp32-p4-nano", "klayers-p4-eth",
    "esp32-s3", "esp32-s3-n8r8", "esp32-s3-n16r8", "heltec-lora-v4", "thinknode-m2",
    "waveshare-s3-watch", "waveshare-s3-epaper", "klayers-s3-349", "nano-esp32", "esp32-s3-eth-poe", "esp32-s3-cam-ov3660", "m5sticks3",
    "rp2040", "rp2350-geek", "rp2350b-plus-w", "rp2350-matrix", "xiao-mg24", "xiao-samd21", "uno-r3", "uno-r4-wifi",
    "uno-q-mpu", "uno-q-mcu", "microbit-wukong", "rak4631", "nrf54l15-dk", "an54lq-db-15", "an54lq-uat", "teensy2pp", "teensy41", "artemis-atp", "adf4351-rf", "nucleo-l010rb", "zynq-7010"
};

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
#elif defined(__FreeBSD__) && defined(__aarch64__)
    return "freebsd-arm64";
#elif defined(__FreeBSD__) && defined(__x86_64__)
    return "freebsd-x64";
#elif defined(__OpenBSD__) && defined(__aarch64__)
    return "openbsd-arm64";
#elif defined(__OpenBSD__) && defined(__x86_64__)
    return "openbsd-x64";
#elif defined(__NetBSD__) && defined(__aarch64__)
    return "netbsd-arm64";
#elif defined(__NetBSD__) && defined(__x86_64__)
    return "netbsd-x64";
#elif defined(__ANDROID__) && defined(__aarch64__)
    return "android-arm64";
#elif defined(__ANDROID__) && defined(__arm__)
    return "android-armv7";
#elif defined(__ANDROID__) && defined(__x86_64__)
    return "android-x64";
#elif defined(__ANDROID__) && defined(__i386__)
    return "android-x86";
#elif defined(__linux__) && defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)
    return "linux-ppc64le";
#elif defined(__linux__) && defined(__sparc__) && defined(__arch64__)
    return "linux-sparc64";
#elif defined(__linux__) && defined(__aarch64__)
    return "linux-arm64";
#elif defined(__linux__) && defined(__riscv) && __riscv_xlen == 64
    return "linux-riscv";
#elif defined(__linux__) && defined(__x86_64__)
    return "linux-x64";
#elif defined(__linux__) && defined(__ARM_ARCH) && __ARM_ARCH >= 7
    return "rpi-armv7";
#elif defined(__linux__) && defined(__arm__)
    return "rpi-armv6";
#else
    return NULL;
#endif
}

const char *target_triple(const char *target) {
    static const char *triples[] = {
        "aarch64-linux-gnu", "x86_64-apple-darwin", "arm64-apple-darwin",
        "x86_64-pc-windows-msvc", "aarch64-pc-windows-msvc",
        "x86_64-linux-gnu", "riscv64-linux-gnu",
        "x86_64-unknown-freebsd", "aarch64-unknown-freebsd",
        "x86_64-unknown-openbsd", "aarch64-unknown-openbsd",
        "x86_64-unknown-netbsd", "aarch64-unknown-netbsd",
        "powerpc64le-linux-gnu", "sparc64-linux-gnu", "nvptx64-nvidia-cuda",
        "aarch64-linux-android", "armv7a-linux-androideabi", "x86_64-linux-android", "i686-linux-android",
        "x86_64-linux-gnu", "aarch64-linux-gnu", "aarch64-linux-gnu", "aarch64-linux-gnu", "aarch64-linux-gnu",
        "arm-linux-gnueabi", "arm-linux-gnueabihf", "aarch64-linux-gnu",
        "xtensa-lx106-elf", "xtensa-lx106-elf", "xtensa-lx106-elf", "xtensa-esp32-elf", "xtensa-esp32-elf", "xtensa-esp32-elf", "xtensa-esp32-elf", "xtensa-esp32-elf", "riscv32-unknown-elf", "riscv32-unknown-elf", "riscv32-unknown-elf",
        "riscv32-unknown-elf", "riscv32-unknown-elf", "riscv32-unknown-elf", "riscv32-unknown-elf", "riscv32-unknown-elf", "riscv32-unknown-elf",
        "xtensa-esp32s3-elf", "xtensa-esp32s3-elf", "xtensa-esp32s3-elf", "xtensa-esp32s3-elf", "xtensa-esp32s3-elf", "xtensa-esp32s3-elf",
        "xtensa-esp32s3-elf", "xtensa-esp32s3-elf", "xtensa-esp32s3-elf", "xtensa-esp32s3-elf", "xtensa-esp32s3-elf", "xtensa-esp32s3-elf",
        "arm-none-eabi", "arm-none-eabi", "arm-none-eabi", "arm-none-eabi", "arm-none-eabi", "arm-none-eabi", "avr", "arm-none-eabi",
        "aarch64-linux-gnu", "arm-none-eabi", "arm-none-eabi", "arm-none-eabi", "arm-none-eabi", "arm-none-eabi", "arm-none-eabi", "avr", "arm-none-eabi", "arm-none-eabi", "arm-none-eabi", "arm-none-eabi", "arm-none-eabi"
    };
    int i = lookup(target, names, (int)(sizeof names / sizeof *names));
    return i < 0 ? NULL : triples[i];
}

static void emit_x86_32(void) {
    asm_line(".section .rodata\nLoutput:");
    execute(0, string_line);
    asm_line("    .byte 0\n.text\n.p2align 2\n.globl main\nmain:");
    if (lines) {
        asm_line("    subl $12, %esp\n    pushl $Loutput\n    call puts\n    addl $16, %esp");
    }
    asm_line("    xorl %eax, %eax\n    ret\n.section .note.GNU-stack,\"\",@progbits");
}

static void emit_arm32_linux(int armv7) {
    asm_line(".section .rodata\nLoutput:");
    execute(0, string_line);
    asm_line("    .byte 0\n.syntax unified");
    asm_line(armv7 ? ".arch armv7-a" : ".arch armv6");
    asm_line(".text\n.align 2\n.globl main\nmain:");
    if (lines) {
        asm_line("    push {fp, lr}\n    ldr r0, =Loutput\n    bl puts\n    pop {fp, lr}");
    }
    asm_line("    mov r0, #0\n    bx lr\n.section .note.GNU-stack,\"\",%progbits");
}

static void emit_ppc64le(void) {
    asm_line(".section .rodata\nLoutput:");
    execute(0, string_line);
    asm_line("    .byte 0\n.text\n.align 2\n.globl main\nmain:");
    asm_line("    addis 2, 12, .TOC.-main@ha\n    addi 2, 2, .TOC.-main@l\n    .localentry main, .-main");
    if (lines) {
        asm_line("    mflr 0\n    std 0, 16(1)\n    stdu 1, -32(1)");
        asm_line("    addis 3, 2, Loutput@toc@ha\n    addi 3, 3, Loutput@toc@l\n    bl puts\n    nop");
        asm_line("    addi 1, 1, 32\n    ld 0, 16(1)\n    mtlr 0");
    }
    asm_line("    li 3, 0\n    blr\n.section .note.GNU-stack,\"\",@progbits");
}

static void emit_sparc64(void) {
    asm_line(".section \".rodata\"\nLoutput:");
    execute(0, string_line);
    asm_line("    .byte 0\n.section \".text\"\n.align 4\n.globl main\nmain:");
    if (lines) {
        asm_line("    save %sp, -176, %sp");
        asm_line("    sethi %hh(Loutput), %o0\n    or %o0, %hm(Loutput), %o0\n    sllx %o0, 32, %o0");
        asm_line("    sethi %lm(Loutput), %o1\n    or %o1, %lo(Loutput), %o1\n    or %o0, %o1, %o0");
        asm_line("    call puts\n    nop\n    ret\n    restore %g0, 0, %o0");
    } else {
        asm_line("    retl\n    mov 0, %o0");
    }
}

static int ptx_first;
static void ptx_line(const char *line) {
    if (!ptx_first) fputs(", 10", assembly);
    for (const unsigned char *p = (const unsigned char *)line; *p; ++p) {
        fprintf(assembly, "%s%u", ptx_first ? "" : ", ", (unsigned)*p);
        ptx_first = 0;
    }
}

static void emit_cuda_ptx(void) {
    ptx_first = 1;
    asm_line(".version 7.0\n.target sm_50\n.address_size 64");
    asm_line(".extern .func (.param .b32 func_retval0) vprintf(");
    asm_line("    .param .b64 format,\n    .param .b64 valist\n);");
    fputs(".global .align 1 .b8 Loutput[] = {", assembly);
    execute(0, ptx_line);
    if (!ptx_first) fputs(", 10, 0", assembly);
    else fputs("0", assembly);
    asm_line("};");
    asm_line(".visible .entry jbocc_main() {");
    if (!ptx_first) {
        asm_line("    .reg .b64 %rd<2>;");
        asm_line("    .param .b64 param0;");
        asm_line("    .param .b64 param1;");
        asm_line("    .param .b32 retval0;");
        asm_line("    cvta.global.u64 %rd0, Loutput;");
        asm_line("    mov.u64 %rd1, 0;");
        asm_line("    st.param.b64 [param0+0], %rd0;");
        asm_line("    st.param.b64 [param1+0], %rd1;");
        asm_line("    call.uni (retval0), vprintf, (param0, param1);");
    }
    asm_line("    ret;\n}");
}

int emit_target(const char *target) {
    if (!target) target = host_target();
    if (!target) {
        fputs("Error: unsupported host, specify --target NAME\n", stderr);
        return 2;
    }
    if (!strcmp(target, "esp8266") || !strcmp(target, "esp8266-nodemcu") || !strcmp(target, "esp8266-d1-mini")) return emit_esp8266();
    if (!strcmp(target, "esp32") || !strcmp(target, "esp32-devkitc-32") || !strcmp(target, "esp32-d1-mini") || !strcmp(target, "esp32-st7789-19") || !strcmp(target, "esp32-2432s028r")) return emit_esp32_lx6();
    if (!strcmp(target, "esp32-c3") || !strcmp(target, "xteink-x3")) return emit_esp32(0);
    if (!strcmp(target, "esp32-c6") || !strcmp(target, "m5stack-nanoc6") || !strcmp(target, "esp32-c6-watch"))
        return emit_esp32(1);
    if (!strcmp(target, "esp32-c5")) return emit_esp32(2);
    if (!strcmp(target, "esp32-p4") || !strcmp(target, "esp32-p4-nano") || !strcmp(target, "klayers-p4-eth")) return emit_esp32(3);
    if (!strcmp(target, "esp32-s3") || !strcmp(target, "esp32-s3-n8r8") ||
        !strcmp(target, "esp32-s3-n16r8") || !strcmp(target, "heltec-lora-v4") ||
        !strcmp(target, "thinknode-m2") || !strcmp(target, "waveshare-s3-watch") ||
        !strcmp(target, "waveshare-s3-epaper") || !strcmp(target, "klayers-s3-349") ||
        !strcmp(target, "nano-esp32") || !strcmp(target, "esp32-s3-eth-poe") || !strcmp(target, "esp32-s3-cam-ov3660") || !strcmp(target, "m5sticks3"))
        return emit_esp32s3();
    if (!strcmp(target, "rp2040") || !strcmp(target, "rp2350-geek") || !strcmp(target, "rp2350b-plus-w") || !strcmp(target, "rp2350-matrix") || !strcmp(target, "xiao-mg24") || !strcmp(target, "xiao-samd21") ||
        !strcmp(target, "uno-r4-wifi") || !strcmp(target, "uno-q-mcu") ||
        !strcmp(target, "microbit-wukong") || !strcmp(target, "rak4631") ||
        !strcmp(target, "nrf54l15-dk") || !strcmp(target, "an54lq-db-15") || !strcmp(target, "an54lq-uat") || !strcmp(target, "teensy41") ||
        !strcmp(target, "artemis-atp") || !strcmp(target, "adf4351-rf") || !strcmp(target, "nucleo-l010rb"))
        return emit_arm_mcu(target);
    if (!strcmp(target, "uno-r3") || !strcmp(target, "teensy2pp")) return emit_avr();
    if (!strcmp(target, "zynq-7010")) return emit_zynq();
    if (!strcmp(target, "rpi-armv6")) { emit_arm32_linux(0); return 0; }
    if (!strcmp(target, "rpi-armv7") || !strcmp(target, "android-armv7")) { emit_arm32_linux(1); return 0; }
    if (!strcmp(target, "android-x86")) { emit_x86_32(); return 0; }
    if (!strcmp(target, "linux-ppc64le")) { emit_ppc64le(); return 0; }
    if (!strcmp(target, "linux-sparc64")) { emit_sparc64(); return 0; }
    if (!strcmp(target, "cuda-ptx")) { emit_cuda_ptx(); return 0; }
    if (!strcmp(target, "linux-x64") || !strcmp(target, "linux-riscv") || !strcmp(target, "sensecap-m4-square")) {
        emit_linux(!strcmp(target, "linux-riscv"));
        return 0;
    }
    if (!strcmp(target, "rpi-arm64") || !strcmp(target, "uno-q-mpu") || !strcmp(target, "sensecap-multi") || !strcmp(target, "linkstar-h68k-v2") || !strcmp(target, "recomputer-j4012") || !strcmp(target, "recomputer-j4012-super")) target = "linux-arm64";
    int bsd_x64 = !strcmp(target, "freebsd-x64") || !strcmp(target, "openbsd-x64") || !strcmp(target, "netbsd-x64") || !strcmp(target, "android-x64");
    int bsd_arm = !strcmp(target, "freebsd-arm64") || !strcmp(target, "openbsd-arm64") || !strcmp(target, "netbsd-arm64") || !strcmp(target, "android-arm64");
    int bsd = bsd_x64 || bsd_arm;
    int id = bsd ? -1 : lookup(target, names, 5);
    if (!bsd && id < 0) {
        fprintf(stderr, "unknown assembly target: %s\n", target);
        return 2;
    }
    int arm = bsd ? bsd_arm : (id % 2 == 0), mac = !bsd && (id == 1 || id == 2), win = !bsd && id >= 3;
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
    if (!mac && !win && !bsd) asm_line(".section .note.GNU-stack,\"\",%progbits");
    return 0;
}
