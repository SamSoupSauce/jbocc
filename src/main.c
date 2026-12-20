#include "argparse.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compiler.h"
const char *verbs[BASE] = {
    [PRAMI]="prami", [PENDO]="pendo", [NELCI]="nelci", [CITKA]="citka"
};
static const char *ops[] = {"ASSERT", "ASK", "FIND"};
const char *terms[] = {"mi","do","ti","ta","tu","ma"};
Instruction *code;
char (*messages)[128];
static size_t capacity;

int reserve_instruction(void) {
    if (count < capacity) return 1;
    if (capacity >= 1048576) return 0;
    size_t next = capacity ? 2*capacity : 128;
    Instruction *instructions = realloc(code,next*sizeof *code);
    if (!instructions) return 0;
    code = instructions;
    char (*strings)[128] = realloc(messages,next*sizeof *messages);
    if (!strings) return 0;
    messages = strings;
    capacity = next;
    return 1;
}

static void cleanup(void) { free(code); free(messages); }
size_t count;

int lookup(const char *word, const char **list, int n) {
    for (int i = 0; i < n; i++)
        if (!strcmp(word, list[i])) return i;
    return -1;
}

int has_device_ops;
int has_cam_ops;
int has_display_ops;
int has_matrix_ops;
int has_rf_ops;
int has_lora_ops;
int has_wukong_ops;
CamConfig cam_cfg;
DisplayConfig disp_cfg;
LoraConfig lora_cfg;
DisplayOp disp_ops[256];
size_t disp_op_count;
const char *selected_target;
static size_t loop_line, loop_first;
static int loop_done;
static int listing;
static size_t opening[64], depth;
static size_t line_number, function_start;
static const char *scope_marker(int op) {
    if (!reserve_instruction()) return "instruction storage exhausted";
    if (op == ENTER) {
        if (depth == 64) return "scope depth exceeds 64";
        opening[depth++] = line_number;
    } else {
        if (!depth) return "unmatched tu'u";
        math_leave(depth);
        --depth;
    }
    code[count++] = (Instruction){op, 0, 0, 0};
    return NULL;
}
int english;
const char *compile_sentence(char *line, size_t start) {
    line_number = start;
    const char *sep = " ";
    if (loop_done) return "code after infinite loop";
    if (in_function() || !strcmp(line,"fanmo fancu")) return function_line(line);
    if (!strcmp(line,"rapli") || !strcmp(line,"fanmo rapli")) {
        if (depth) return "rapli must be at top level";
        if (!reserve_instruction()) return "instruction storage exhausted";
        if (!strcmp(line,"rapli")) {
            if (loop_line) return "nested rapli is unsupported";
            loop_line = start;
            code[count++] = (Instruction){REPEAT_BEGIN,0,0,0};
            loop_first = count;
        } else {
            if (!loop_line) return "unmatched fanmo rapli";
            if (count == loop_first) return "empty rapli";
            loop_line = 0;
            loop_done = 1;
            code[count++] = (Instruction){REPEAT_END,0,0,0};
        }
        has_device_ops = 1;
        return NULL;
    }
    if (!strcmp(line, "tu'e")) return scope_marker(ENTER);
    if (!strcmp(line, "tu'u")) return scope_marker(LEAVE);
    if (!strncmp(line, "test", 4) && (!line[4] || isspace((unsigned char)line[4])))
        return listing ? "test expressions cannot be listed with --emit" : compile_test(line + 4);
    if (math_line(line)) {
        const char *error = compile_math(line, depth);
        if (in_function()) function_start = line_number;
        return error;
    }
    return natural(line, sep);
}

static void print_line(const char *line) { puts(line); }

void execute(int emit, void (*line)(const char *)) {
    execute_stream(emit,line,NULL);
}

void execute_stream(int emit, void (*line)(const char *), void (*device)(Instruction)) {
    /* Each binding records the first visible scope that asserted it. */
    unsigned char facts[RELATIONS * MA * MA] = {0};
    unsigned char level = 1;
    for (size_t i = 0; i < count; i++) {
        Instruction ins = code[i];
        int v = ins.verb, x = ins.x, y = ins.y;
        if (ins.op >= PIN_OUT) {
            if (emit) {
                if (ins.op == CAM_SCCB) {
                    printf("CAM_SCCB %d %d\n", cam_cfg.siod, cam_cfg.sioc);
                } else if (ins.op == CAM_SYNC) {
                    printf("CAM_SYNC %d %d %d %d\n", cam_cfg.xclk, cam_cfg.pclk, cam_cfg.vsync, cam_cfg.href);
                } else if (ins.op == CAM_DATA) {
                    printf("CAM_DATA %d %d %d %d %d %d %d %d\n",
                           cam_cfg.data[0], cam_cfg.data[1], cam_cfg.data[2], cam_cfg.data[3],
                           cam_cfg.data[4], cam_cfg.data[5], cam_cfg.data[6], cam_cfg.data[7]);
                } else if (ins.op == CAM_SENSOR) {
                    printf("CAM_SENSOR %d\n", ins.x);
                } else if (ins.op == CAM_INIT) {
                    printf("CAM_INIT %d\n", ins.x);
                } else if (ins.op == CAM_REG) {
                    printf("CAM_REG 0x%02x 0x%02x 0x%02x\n", ins.verb, ins.x, ins.y);
                } else if (ins.op == CAM_CAPTURE) {
                    puts("CAM_CAPTURE");
                } else if (ins.op == DISP_SPI) {
                    printf("DISP_SPI %d %d %d %d %d\n", disp_cfg.sclk, disp_cfg.mosi, disp_cfg.cs, disp_cfg.dc, disp_cfg.rst);
                } else if (ins.op == DISP_I2C) {
                    printf("DISP_I2C %d %d\n", disp_cfg.sda, disp_cfg.scl);
                } else if (ins.op == DISP_INIT) {
                    printf("DISP_INIT %d\n", ins.x);
                } else if (ins.op == DISP_CLEAR) {
                    printf("DISP_CLEAR 0x%x\n", (unsigned)disp_ops[ins.x].color);
                } else if (ins.op == DISP_PIXEL) {
                    DisplayOp d = disp_ops[ins.x];
                    printf("DISP_PIXEL %d %d 0x%x\n", d.x, d.y, (unsigned)d.color);
                } else if (ins.op == DISP_RECT) {
                    DisplayOp d = disp_ops[ins.x];
                    printf("DISP_RECT %d %d %d %d 0x%x\n", d.x, d.y, d.w, d.h, (unsigned)d.color);
                } else if (ins.op == ANTENNA_MODE) {
                    printf("ANTENNA_MODE %d %s\n", ins.x, ins.y ? "external" : "internal");
                } else if (ins.op == MATRIX_SET) {
                    printf("MATRIX_SET %d %d %d\n", ins.verb, ins.x, ins.y);
                } else if (ins.op == MATRIX_CLEAR) {
                    puts("MATRIX_CLEAR");
                } else if (ins.op == MATRIX_SHOW) {
                    puts("MATRIX_SHOW");
                } else if (ins.op == RF_INIT) {
                    printf("RF_INIT %d\n", ins.x);
                } else if (ins.op == RF_REG) {
                    printf("RF_REG 0x%03x 0x%02x\n", (unsigned)ins.x, (unsigned)ins.y);
                } else if (ins.op == LORA_SPI) {
                    printf("LORA_SPI %d %d %d %d %d %d %d\n",
                           lora_cfg.sclk, lora_cfg.mosi, lora_cfg.miso,
                           lora_cfg.cs, lora_cfg.rst, lora_cfg.busy, lora_cfg.dio1);
                } else if (ins.op == LORA_INIT) {
                    printf("LORA_INIT %d\n", ins.x);
                } else if (ins.op == LORA_TX) {
                    printf("LORA_TX 0x%02x 0x%02x\n", (unsigned)ins.x, (unsigned)ins.y);
                } else if (ins.op == SERVO_SET) {
                    printf("SERVO_SET %d %d\n", ins.x, ins.y);
                } else if (ins.op == MOTOR_SET) {
                    printf("MOTOR_SET %d %d\n", ins.x, ins.y);
                } else {
                    const char *names[] = {"GPIO_OUTPUT","GPIO_HIGH","GPIO_LOW","DELAY_MS","LOOP","END_LOOP"};
                    printf("%s",names[ins.op-PIN_OUT]);
                    if (ins.op <= WAIT_MS) printf(" %d", ins.x);
                    putchar('\n');
                }
            } else if (device) device(ins);
            continue;
        }
        if (ins.op == ENTER || ins.op == LEAVE) {
            if (emit) puts(ins.op == ENTER ? "ENTER" : "LEAVE");
            if (ins.op == ENTER) ++level;
            else {
                for (size_t j = 0; j < sizeof facts; ++j)
                    if (facts[j] == level) facts[j] = 0;
                --level;
            }
            continue;
        }
        if (ins.op == PRINT) {
            if (emit) printf("PRINT ");
            line(messages[i]);
            continue;
        }
        if (ins.op == TEST) {
            line(eval_test(x, facts) ? "true" : "false");
            continue;
        }
        if (emit) {
            printf("%s ", ops[ins.op]);
            if (v >= POSITIVE) { printf("na "); v -= POSITIVE; }
            if (v >= BASE) { v -= BASE; printf("%s ", verbs[v / BASE]); v %= BASE; }
            printf("%s(%s, %s)\n", verbs[v], terms[x], terms[y]);
        } else if (ins.op == ASSERT) {
            unsigned char *owner = &facts[(v * MA + x) * MA + y];
            if (!*owner) *owner = level;
        } else if (ins.op == ASK) {
            line(facts[(v * MA + x) * MA + y] ? "yes" : "unknown");
        } else {
            char result[128] = "unknown";
            int found = 0;
            for (int k = 0; k < MA; k++) {
                if (facts[(v * MA + (x == MA ? k : x)) * MA + (y == MA ? k : y)]) {
                    if (!found) strcpy(result, "ma = ");
                    else strcat(result, ", ");
                    strcat(result, terms[k]);
                    found = 1;
                }
            }
            line(result);
        }
    }
}

int main(int argc, char **argv) {
    int run = 0, object = 0, asm_mode = 0, list_targets = 0;
    const char *source = NULL, *wasm_path = NULL;
    const char *target = NULL, *output = NULL;
    const char *usage[] = {"jbocc [options] (FILE | - | --eval STR)", NULL};
    struct argparse_option options[] = {
        OPT_HELP(),
        OPT_BOOLEAN('e', "english", &english, "translate printed quotes into English", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN(0, "emit", &listing, "show instructions", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN('S', "asm", &asm_mode, "stop after emitting assembly (.S)", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN('c', "compile", &object, "assemble without linking (.o)", NULL, 0, OPT_NONEG),
        OPT_STRING('o', "output", &output, "name the output file (- for assembly stdout)", NULL, 0, 0),
        OPT_STRING(0, "eval", &source, "compile inline source instead of a file", NULL, 0, 0),
        OPT_BOOLEAN(0, "run", &run, "evaluate without compiling a binary", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN(0, "list-targets", &list_targets, "list assembly targets and exit", NULL, 0, OPT_NONEG),
        OPT_STRING('t', "target", &target, "select target (see --list-targets)", NULL, 0, 0),
        OPT_STRING(0, "wasm", &wasm_path, "write a portable WebAssembly module", NULL, 0, 0),
        OPT_END()
    };
    struct argparse parser;
    argparse_init(&parser, options, usage, 0);
    argparse_describe(&parser, "Use - for stdin. By default, link a host executable.", NULL);
    const char **args = calloc((size_t)argc + 1, sizeof *args);
    if (!args) { perror("arguments"); return 1; }
    for (int i = 0; i < argc; i++) args[i] = argv[i];
    int files = argparse_parse(&parser, argc, args);
    const char *path = files == 1 ? args[0] : NULL;
    free(args);
    if (list_targets) { print_targets(); return 0; }
    if (!files && !source) {
        fputs("Error: no input files\n", stderr);
        return 2;
    }
    if (files > 1 || (files && source)) {
        fputs("Error: specify one input file or --eval STR\n", stderr);
        return 2;
    }
    if (!!listing + !!run + !!asm_mode + !!object + !!wasm_path > 1 ||
        ((target || output) && (listing || run || wasm_path))) {
        fputs("Error: conflicting output modes or options\n", stderr);
        return 2;
    }
    enum Stage stage = asm_mode ? ASSEMBLY : object ? OBJECT : LINK;
    if (wasm_path && same_file(path, wasm_path)) {
        fputs("Error: output would overwrite input\n", stderr);
        return 2;
    }
    const char *ext = path ? strrchr(path, '.') : NULL;
    if (ext && (!strcmp(ext, ".o") || !strcmp(ext, ".obj"))) {
        if (run || listing || wasm_path || stage != LINK) {
            fputs("Error: object files are only accepted for linking\n", stderr);
            return 2;
        }
        return drive(stage, target, path, output, 1);
    }
    FILE *in = NULL;
    if (path) {
        in = !strcmp(path, "-") ? stdin : fopen(path, "r");
        if (!in) { perror(path); return 1; }
    }
    atexit(cleanup);
    selected_target = target;
    int failed = compile_source(in,source);
    if (in && in != stdin) fclose(in);
    if (failed) return 1;
    if (in_function()) {
        fprintf(stderr, "line %zu: missing fanmo fancu\n", function_start);
        return 1;
    }
    if (depth) {
        fprintf(stderr, "line %zu: missing tu'u for tu'e\n", opening[depth-1]);
        return 1;
    }
    if (loop_line) {
        fprintf(stderr,"line %zu: missing fanmo rapli\n", loop_line);
        return 1;
    }
    int is_s3 = target && (!strcmp(target,"esp32-s3") || !strcmp(target,"esp32-s3-n8r8") ||
                           !strcmp(target,"esp32-s3-n16r8") || !strcmp(target,"heltec-lora-v4") ||
                           !strcmp(target,"thinknode-m2") || !strcmp(target,"waveshare-s3-watch") ||
                           !strcmp(target,"waveshare-s3-epaper") || !strcmp(target,"klayers-s3-349") ||
                           !strcmp(target,"nano-esp32") || !strcmp(target,"esp32-s3-eth-poe") || !strcmp(target,"esp32-s3-cam-ov3660") || !strcmp(target,"m5sticks3"));
    int is_esp_rv = target && (!strcmp(target,"esp32-c3") || !strcmp(target,"xteink-x3") ||
                               !strcmp(target,"esp32-c5") || !strcmp(target,"esp32-c6") ||
                               !strcmp(target,"m5stack-nanoc6") || !strcmp(target,"esp32-c6-watch") ||
                               !strcmp(target,"esp32-p4") || !strcmp(target,"esp32-p4-nano") || !strcmp(target,"klayers-p4-eth"));
    int is_mcu = target && (is_s3 || is_esp_rv || !strcmp(target,"esp32") || !strcmp(target,"esp32-devkitc-32") ||
                            !strcmp(target,"esp32-d1-mini") || !strcmp(target,"esp32-st7789-19") || !strcmp(target,"esp32-2432s028r") ||
                            !strcmp(target,"esp8266") || !strcmp(target,"esp8266-nodemcu") || !strcmp(target,"esp8266-d1-mini") ||
                            !strcmp(target,"rp2040") || !strcmp(target,"rp2350-geek") || !strcmp(target,"rp2350b-plus-w") || !strcmp(target,"rp2350-matrix") || !strcmp(target,"xiao-mg24") || !strcmp(target,"xiao-samd21") ||
                            !strcmp(target,"uno-r3") || !strcmp(target,"uno-r4-wifi") ||
                            !strcmp(target,"uno-q-mcu") || !strcmp(target,"microbit-wukong") ||
                            !strcmp(target,"rak4631") || !strcmp(target,"nrf54l15-dk") || !strcmp(target,"an54lq-db-15") || !strcmp(target,"an54lq-uat") ||
                            !strcmp(target,"teensy2pp") || !strcmp(target,"teensy41") || !strcmp(target,"artemis-atp") || !strcmp(target,"adf4351-rf") || !strcmp(target,"nucleo-l010rb") || !strcmp(target,"zynq-7010"));
    if (has_wukong_ops && !listing && (!target || strcmp(target,"microbit-wukong"))) {
        fputs("Error: servo/motor operations require --target microbit-wukong\n",stderr);
        return 2;
    }
    if (has_cam_ops && !listing && !is_s3) {
        fputs("Error: camera operations require --target esp32-s3, esp32-s3-n8r8 or esp32-s3-n16r8\n",stderr);
        return 2;
    }
    if (has_lora_ops && !listing && (!target || (strcmp(target,"heltec-lora-v4") && strcmp(target,"thinknode-m2") && strcmp(target,"rak4631")))) {
        fputs("Error: LoRa SX1262 operations require --target heltec-lora-v4, thinknode-m2 or rak4631\n",stderr);
        return 2;
    }
    if (has_display_ops && !listing && !is_esp_rv &&
        (!target || (strcmp(target,"heltec-lora-v4") && strcmp(target,"thinknode-m2") &&
                     strcmp(target,"waveshare-s3-epaper") && strcmp(target,"klayers-s3-349")))) {
        fputs("Error: display operations require an ESP32 display target\n",stderr);
        return 2;
    }
    if (has_matrix_ops && !listing && (!target || strcmp(target,"uno-r4-wifi"))) {
        fputs("Error: LED matrix operations require --target uno-r4-wifi\n",stderr);
        return 2;
    }
    if (has_rf_ops && !listing && (!target || strcmp(target,"zynq-7010"))) {
        fputs("Error: AD9363 RF operations require --target zynq-7010\n",stderr);
        return 2;
    }
    if (has_device_ops && !listing && !is_mcu) {
        fputs("Error: GPIO, delay and rapli require a microcontroller target (esp32*, rp2040, xiao-mg24, uno-r3, uno-r4-wifi, zynq-7010)\n",stderr);
        return 2;
    }
    if (wasm_path) return emit_wasm(wasm_path);
    if (!listing && !run) return drive(stage, target, path, output, 0);
    execute(listing, print_line);
    return 0;
}
