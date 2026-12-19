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
    int c3 = !strcmp(target, "esp32-c3");
    int bare = !strcmp(target, "linux-x64") || !strcmp(target, "linux-riscv");
    const char *driver = getenv(cross ? "JBOCC_CLANG" : "JBOCC_CC");
    if (!driver || !*driver) driver = cross || strncmp(target,"linux-",6) ? "clang" : "cc";
    const char *args[24] = {driver};
    int n = 1;
    if (cross) {
        args[n++] = "-target";
        args[n++] = target_triple(target);
        if ((bare || c3) && stage == LINK) args[n++] = "-fuse-ld=lld";
    }
    if (c3) {
        args[n++] = "-march=rv32imc";
        args[n++] = "-mabi=ilp32";
        if (stage == LINK) {
            args[n++] = "-nostdlib";
            args[n++] = "-Wl,-Ttext=0x40380000,-Tdata=0x3fc90000,--no-relax";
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
static int firmware(const char *input, const char *output, int object_input) {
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
    int result = build(LINK,"esp32-c3",input,elf,object_input);
    if (!result) {
        const char *tool = getenv("JBOCC_ESPTOOL");
        if (!tool || !*tool) tool = "esptool";
        const char *args[] = {tool, "--chip", "esp32c3", "elf2image",
            "--flash-mode", "dio", "--flash-freq", "40m", "--flash-size", "4MB",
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
    int c3 = !strcmp(target,"esp32-c3");
    if (c3 && !output && stage == LINK) output = "a.bin";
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
    } else if (c3 && stage == LINK &&
               (strlen(output) < 4 || strcmp(output + strlen(output)-4, ".elf"))) {
        result = firmware(input,output,object_input);
    } else result = build(stage, target, input, output, object_input);
    free(name);
    return result;
}
