#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "compiler.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <process.h>
#include <io.h>
#define dup_to _dup2
#define descriptor _fileno
#else
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#define dup_to dup2
#define descriptor fileno
#endif

FILE *assembly;
void asm_line(const char *text) {
    fputs(text, assembly);
    fputc('\n', assembly);
}

int same_file(const char *a, const char *b) {
    if (!a || !strcmp(a, "-")) return 0;
#ifdef _WIN32
    if (!_stricmp(a, b)) return 1;
    BY_HANDLE_FILE_INFORMATION info[2];
    const char *paths[] = {a,b};
    for (int i = 0; i < 2; ++i) {
        HANDLE h = CreateFileA(paths[i], 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) return 0;
        int ok = GetFileInformationByHandle(h, &info[i]);
        CloseHandle(h);
        if (!ok) return 0;
    }
    return info[0].dwVolumeSerialNumber == info[1].dwVolumeSerialNumber &&
           info[0].nFileIndexHigh == info[1].nFileIndexHigh &&
           info[0].nFileIndexLow == info[1].nFileIndexLow;
#else
    struct stat x, y;
    return !stat(a, &x) && !stat(b, &y) && x.st_dev == y.st_dev && x.st_ino == y.st_ino;
#endif
}

/* The assembler reads from an anonymous stream, never a shell command. */
static FILE *scratch(void) {
#ifdef _WIN32
    char dir[MAX_PATH+1], path[MAX_PATH+1];
    DWORD n = GetTempPathA(sizeof dir, dir);
    if (!n || n > MAX_PATH || !GetTempFileNameA(dir, "jbo", 0, path)) return NULL;
    FILE *f = fopen(path, "w+bD");
    if (!f) DeleteFileA(path);
    return f;
#else
    return tmpfile();
#endif
}

static int invoke(const char **args) {
#ifdef _WIN32
    const char *quoted[24] = {0};
    int status = -1;
    for (int i = 0; args[i]; ++i) {
        size_t n = strlen(args[i]);
        char *s = malloc(n + 3);
        if (!s) goto done;
        snprintf(s, n + 3, "\"%s\"", args[i]);
        quoted[i] = s;
    }
    status = (int)_spawnvp(_P_WAIT, args[0], quoted);
done:
    for (int i = 0; quoted[i]; ++i) free((void *)quoted[i]);
    if (status < 0) perror(args[0]);
    return status != 0;
#else
    pid_t child = fork();
    if (child < 0) { perror("fork"); return 1; }
    if (!child) {
        execvp(args[0], (char *const *)args);
        perror(args[0]);
        _exit(127);
    }
    int status;
    while (waitpid(child, &status, 0) < 0) {
        if (errno == EINTR) continue;
        perror("waitpid");
        return 1;
    }
    return !WIFEXITED(status) || WEXITSTATUS(status) != 0;
#endif
}

static int build(enum Stage stage, const char *target, const char *input,
                 const char *output, int object_input) {
    if (same_file(input, output)) {
        fputs("Error: output would overwrite input\n", stderr);
        return 2;
    }
    if (!object_input) {
        int standard = !strcmp(output, "-");
        if (standard && stage != ASSEMBLY) {
            fputs("Error: stdout requires -S\n", stderr);
            return 2;
        }
        assembly = stage != ASSEMBLY ? scratch() : standard ? stdout : fopen(output, "wb");
        if (!assembly) { perror(stage == ASSEMBLY ? output : "temporary assembly"); return 1; }
        int failed = emit_target(target) || ferror(assembly) || fflush(assembly);
        if (!failed && stage != ASSEMBLY) {
            failed = fseek(assembly, 0, SEEK_SET) || dup_to(descriptor(assembly), 0) < 0;
        }
        if (assembly != stdout && fclose(assembly)) failed = 1;
        if (failed) { fputs("Error: failed to write assembly\n", stderr); return 1; }
        if (stage == ASSEMBLY) return 0;
    }
    const char *host = host_target();
    int cross = !host || strcmp(host, target);
    int esp8266 = !strcmp(target, "esp8266") || !strcmp(target, "esp8266-nodemcu") || !strcmp(target, "esp8266-d1-mini");
    int esp32_orig = !strcmp(target, "esp32") || !strcmp(target, "esp32-devkitc-32") || !strcmp(target, "esp32-d1-mini") || !strcmp(target, "esp32-st7789-19") || !strcmp(target, "esp32-2432s028r");
    int c3 = !strcmp(target, "esp32-c3") || !strcmp(target, "xteink-x3");
    int c5 = !strcmp(target, "esp32-c5");
    int c6 = !strcmp(target, "esp32-c6") || !strcmp(target, "m5stack-nanoc6") || !strcmp(target, "esp32-c6-watch");
    int p4 = !strcmp(target, "esp32-p4") || !strcmp(target, "esp32-p4-nano") || !strcmp(target, "klayers-p4-eth");
    int s3 = !strcmp(target, "esp32-s3") || !strcmp(target, "esp32-s3-n8r8") ||
             !strcmp(target, "esp32-s3-n16r8") || !strcmp(target, "heltec-lora-v4") ||
             !strcmp(target, "thinknode-m2") || !strcmp(target, "waveshare-s3-watch") ||
             !strcmp(target, "waveshare-s3-epaper") || !strcmp(target, "klayers-s3-349") ||
             !strcmp(target, "nano-esp32") || !strcmp(target, "esp32-s3-eth-poe") || !strcmp(target, "esp32-s3-cam-ov3660") || !strcmp(target, "m5sticks3");
    int esp_rv = c3 || c5 || c6 || p4;
    int avr = !strcmp(target, "uno-r3") || !strcmp(target, "teensy2pp");
    int arm_mcu = !strcmp(target, "rp2040") || !strcmp(target, "rp2350-geek") || !strcmp(target, "rp2350b-plus-w") || !strcmp(target, "rp2350-matrix") || !strcmp(target, "xiao-mg24") || !strcmp(target, "xiao-samd21") ||
                  !strcmp(target, "uno-r4-wifi") || !strcmp(target, "uno-q-mcu") ||
                  !strcmp(target, "microbit-wukong") || !strcmp(target, "rak4631") ||
                  !strcmp(target, "nrf54l15-dk") || !strcmp(target, "an54lq-db-15") || !strcmp(target, "an54lq-uat") || !strcmp(target, "teensy41") ||
                  !strcmp(target, "artemis-atp") || !strcmp(target, "adf4351-rf") || !strcmp(target, "nucleo-l010rb");
    int zynq = !strcmp(target, "zynq-7010");
    int bare = !strcmp(target, "linux-x64") || !strcmp(target, "linux-riscv") || !strcmp(target, "sensecap-m4-square");
    const char *driver = NULL;
    if (s3) {
        driver = getenv("JBOCC_XTENSA_CC");
        if (!driver || !*driver) driver = "xtensa-esp32s3-elf-gcc";
    } else if (esp32_orig) {
        driver = getenv("JBOCC_XTENSA_ESP32_CC");
        if (!driver || !*driver) driver = "xtensa-esp32-elf-gcc";
    } else if (esp8266) {
        driver = getenv("JBOCC_XTENSA_LX106_CC");
        if (!driver || !*driver) driver = "xtensa-lx106-elf-gcc";
    } else if (avr) {
        driver = getenv("JBOCC_AVR_CC");
        if (!driver || !*driver) driver = "avr-gcc";
    } else if (arm_mcu || zynq) {
        driver = getenv("JBOCC_ARM_CC");
        if (!driver || !*driver) driver = "arm-none-eabi-gcc";
    } else {
        driver = getenv(cross ? "JBOCC_CLANG" : "JBOCC_CC");
        if (!driver || !*driver) driver = cross || strncmp(target,"linux-",6) ? "clang" : "cc";
    }
    const char *args[24] = {driver};
    int n = 1;
    if (s3) {
        args[n++] = "-mlongcalls";
        args[n++] = "-mtext-section-literals";
        if (stage == LINK) {
            args[n++] = "-nostdlib";
            args[n++] = "-Wl,-Ttext=0x40378000,-Tdata=0x3fc98000";
        }
    } else if (esp8266) {
        args[n++] = "-mlongcalls";
        args[n++] = "-mtext-section-literals";
        if (stage == LINK) {
            args[n++] = "-nostdlib";
            args[n++] = "-Wl,-Ttext=0x40100000,-Tdata=0x3ffe8000";
        }
    } else if (esp32_orig) {
        args[n++] = "-mlongcalls";
        args[n++] = "-mtext-section-literals";
        if (stage == LINK) {
            args[n++] = "-nostdlib";
            args[n++] = "-Wl,-Ttext=0x40080000,-Tdata=0x3ffb0000";
        }
    } else if (avr) {
        args[n++] = !strcmp(target, "teensy2pp") ? "-mmcu=at90usb1286" : "-mmcu=atmega328p";
        if (stage == LINK) args[n++] = "-nostdlib";
    } else if (arm_mcu) {
        args[n++] = (!strcmp(target, "rp2040") || !strcmp(target, "nucleo-l010rb") || !strcmp(target, "xiao-samd21")) ? "-mcpu=cortex-m0plus"
                  : !strcmp(target, "teensy41") ? "-mcpu=cortex-m7"
                  : (!strcmp(target, "rp2350-geek") || !strcmp(target, "rp2350b-plus-w") || !strcmp(target, "rp2350-matrix") || !strcmp(target, "xiao-mg24") ||
                     !strcmp(target, "uno-q-mcu") || !strcmp(target, "nrf54l15-dk") || !strcmp(target, "an54lq-db-15") || !strcmp(target, "an54lq-uat")) ? "-mcpu=cortex-m33"
                  : "-mcpu=cortex-m4";
        args[n++] = "-mthumb";
        if (stage == LINK) {
            args[n++] = "-nostdlib";
            args[n++] = (!strcmp(target, "rp2040") || !strcmp(target, "rp2350-geek") || !strcmp(target, "rp2350b-plus-w") || !strcmp(target, "rp2350-matrix")) ? "-Wl,-Ttext=0x20000000"
                      : !strcmp(target, "teensy41") ? "-Wl,-Ttext=0x60000000"
                      : (!strcmp(target, "xiao-mg24") || !strcmp(target, "uno-q-mcu") || !strcmp(target, "adf4351-rf") || !strcmp(target, "nucleo-l010rb")) ? "-Wl,-Ttext=0x08000000"
                      : "-Wl,-Ttext=0x00000000";
        }
    } else if (zynq) {
        args[n++] = "-mcpu=cortex-a9";
        if (stage == LINK) {
            args[n++] = "-nostdlib";
            args[n++] = "-Wl,-Ttext=0x00100000";
        }
    } else if (cross) {
        args[n++] = "-target";
        args[n++] = target_triple(target);
        if ((bare || esp_rv) && stage == LINK) args[n++] = "-fuse-ld=lld";
    }
    if (esp_rv) {
        args[n++] = c3 ? "-march=rv32imc" : p4 ? "-march=rv32imafc" : "-march=rv32imac";
        args[n++] = p4 ? "-mabi=ilp32f" : "-mabi=ilp32";
        if (stage == LINK) {
            args[n++] = "-nostdlib";
            args[n++] = c3 ? "-Wl,-Ttext=0x40380000,-Tdata=0x3fc90000,--no-relax"
                      : p4 ? "-Wl,-Ttext=0x4ff00000,-Tdata=0x4ff10000,--no-relax"
                      : "-Wl,-Ttext=0x40800000,-Tdata=0x40810000,--no-relax";
        }
    } else if (!strcmp(target, "linux-riscv")) {
        args[n++] = "-march=rv64gc";
        args[n++] = "-mabi=lp64d";
    }
    if (stage == OBJECT) args[n++] = "-c";
    else if (bare) {
        args[n++] = "-nostdlib";
        args[n++] = "-static";
    }
    if (object_input) args[n++] = input;
    else {
        args[n++] = "-x";
        args[n++] = "assembler";
        args[n++] = "-";
    }
    args[n++] = "-o";
    args[n++] = output;
    return invoke(args);
}

/* The ROM consumes an Espressif image, not a raw ELF or flat text dump. */
static int firmware(const char *target, const char *input, const char *output, int object_input) {
    if (same_file(input,output)) {
        fputs("Error: output would overwrite input\n",stderr);
        return 2;
    }
#ifdef _WIN32
    char dir[MAX_PATH+1], elf[MAX_PATH+1];
    DWORD n = GetTempPathA(sizeof dir,dir);
    if (!n || n > MAX_PATH || !GetTempFileNameA(dir,"jbo",0,elf)) {
        fputs("Error: cannot create temporary ELF\n",stderr);
        return 1;
    }
#else
    char elf[] = "/tmp/jbocc-elf-XXXXXX";
    int fd = mkstemp(elf);
    if (fd < 0) { perror("temporary ELF"); return 1; }
    close(fd);
#endif
    const char *chip = (!strncmp(target, "esp32-s3", 8) || !strcmp(target, "heltec-lora-v4") ||
                        !strcmp(target, "thinknode-m2") || !strcmp(target, "waveshare-s3-watch") ||
                        !strcmp(target, "waveshare-s3-epaper") || !strcmp(target, "klayers-s3-349") ||
                        !strcmp(target, "nano-esp32") || !strcmp(target, "m5sticks3")) ? "esp32s3"
                     : (!strcmp(target, "esp32-c6") || !strcmp(target, "m5stack-nanoc6") ||
                        !strcmp(target, "esp32-c6-watch")) ? "esp32c6"
                     : !strcmp(target, "esp32-c5") ? "esp32c5"
                     : (!strcmp(target, "esp32-p4") || !strcmp(target, "esp32-p4-nano") || !strcmp(target, "klayers-p4-eth")) ? "esp32p4"
                     : (!strcmp(target, "esp8266") || !strcmp(target, "esp8266-nodemcu") || !strcmp(target, "esp8266-d1-mini")) ? "esp8266"
                     : (!strcmp(target, "esp32") || !strcmp(target, "esp32-devkitc-32") || !strcmp(target, "esp32-d1-mini") || !strcmp(target, "esp32-st7789-19") || !strcmp(target, "esp32-2432s028r")) ? "esp32" : "esp32c3";
    const char *flash_size = !strcmp(target, "waveshare-s3-watch") ? "32MB"
                           : (!strcmp(target, "esp32-s3-n16r8") || !strcmp(target, "heltec-lora-v4") ||
                              !strcmp(target, "thinknode-m2") || !strcmp(target, "esp32-p4") || !strcmp(target, "esp32-p4-nano") || !strcmp(target, "klayers-p4-eth") ||
                              !strcmp(target, "waveshare-s3-epaper") || !strcmp(target, "klayers-s3-349") ||
                              !strcmp(target, "xteink-x3") || !strcmp(target, "nano-esp32") ||
                              !strcmp(target, "esp32-s3-eth-poe") || !strcmp(target, "esp32-s3-cam-ov3660") || !strcmp(target, "esp32-c6-watch") ||
                              !strcmp(target, "esp32-st7789-19")) ? "16MB"
                           : (!strcmp(target, "esp32-s3-n8r8") || !strcmp(target, "esp32-c5") || !strcmp(target, "m5sticks3")) ? "8MB"
                           : "4MB";
    int result = build(LINK,target,input,elf,object_input);
    if (!result) {
        const char *tool = getenv("JBOCC_ESPTOOL");
        if (!tool || !*tool) tool = "esptool";
        const char *args[] = {tool, "--chip", chip, "elf2image",
            "--flash-mode", "dio", "--flash-freq", "40m", "--flash-size", flash_size,
            "-o", output, elf, NULL};
        result = invoke(args);
    }
    remove(elf);
    return result;
}

int drive(enum Stage stage, const char *target, const char *input,
          const char *output, int object_input) {
    if (!target) target = host_target();
    if (!target || !target_triple(target)) {
        fprintf(stderr, "Error: unknown target %s (see --list-targets)\n", target ? target : "host");
        return 2;
    }
    int esp = !strncmp(target,"esp32",5) || !strcmp(target,"esp8266") || !strcmp(target,"esp8266-nodemcu") || !strcmp(target,"esp8266-d1-mini") ||
              !strcmp(target,"heltec-lora-v4") || !strcmp(target,"thinknode-m2") ||
              !strcmp(target,"waveshare-s3-watch") || !strcmp(target,"waveshare-s3-epaper") ||
              !strcmp(target,"klayers-s3-349") || !strcmp(target,"nano-esp32") ||
              !strcmp(target,"m5stack-nanoc6") || !strcmp(target,"xteink-x3") || !strcmp(target,"m5sticks3") || !strcmp(target,"klayers-p4-eth");
    if (esp && !output && stage == LINK) output = "a.bin";
    if (!output && stage == LINK) output = !strncmp(target, "windows-", 8) ? "a.exe" : "a.out";
    char *name = NULL;
    if (!output) {
        const char *base = input && strcmp(input, "-") ? input : "a";
        for (const char *p = base; *p; ++p)
            if (*p == '/' || *p == '\\') base = p + 1;
        const char *dot = strrchr(base, '.');
        size_t len = dot && dot != base ? (size_t)(dot - base) : strlen(base);
        name = malloc(len + 3);
        if (!name) return 1;
        memcpy(name, base, len);
        strcpy(name + len, stage == ASSEMBLY ? ".S" : ".o");
        output = name;
    }
    int result;
    if (!*output || (!strcmp(output, "-") && stage != ASSEMBLY) ||
        output[0] == '@' || (object_input && (input[0] == '-' || input[0] == '@'))) {
        fputs("Error: invalid driver path (use ./ for special file names)\n", stderr);
        result = 2;
    } else if (esp && stage == LINK &&
               (strlen(output) < 4 || strcmp(output + strlen(output)-4, ".elf"))) {
        result = firmware(target,input,output,object_input);
    } else result = build(stage, target, input, output, object_input);
    free(name);
    return result;
}
