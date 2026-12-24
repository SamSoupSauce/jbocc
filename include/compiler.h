#ifndef LOJBAN_COMPILER_H
#define LOJBAN_COMPILER_H

#include <stddef.h>
#include <stdio.h>
#include "brivla.h"

enum {
    ASSERT, ASK, FIND, TEST, PRINT, ENTER, LEAVE,
    PIN_OUT, PIN_HIGH, PIN_LOW, WAIT_MS, REPEAT_BEGIN, REPEAT_END,
    CAM_SCCB, CAM_SYNC, CAM_DATA, CAM_SENSOR, CAM_INIT, CAM_REG, CAM_CAPTURE,
    DISP_SPI, DISP_I2C, DISP_INIT, DISP_CLEAR, DISP_PIXEL, DISP_RECT,
    ANTENNA_MODE,
    MATRIX_SET, MATRIX_CLEAR, MATRIX_SHOW,
    RF_INIT, RF_REG,
    LORA_SPI, LORA_INIT, LORA_TX,
    SERVO_SET, MOTOR_SET
};
enum { MA = 5, MAX_CODE = 4096 };
typedef struct { int op, verb, x, y; } Instruction;
typedef struct {
    int configured, initialized, freq_mhz;
    int sclk, mosi, miso, cs, rst, busy, dio1;
} LoraConfig;
typedef struct {
    int has_sccb, has_sync, has_data, initialized, sensor;
    int siod, sioc;
    int xclk, pclk, vsync, href;
    int data[8];
} CamConfig;
typedef struct {
    int has_spi, has_i2c, initialized, type;
    int sclk, mosi, cs, dc, rst;
    int sda, scl;
    int w, h;
} DisplayConfig;
typedef struct {
    int x, y, w, h, color;
} DisplayOp;

extern const char *terms[MA + 1];
extern Instruction *code;
extern size_t count;
extern int english;
extern int EVAL;
extern int no_loop_limit;
extern char (*messages)[128];
int reserve_instruction(void);
const char *compile_sentence(char *text, size_t line);
int compile_source(FILE *in, const char *source);
const char *compile_print(char **words, int n);

int lookup(const char *word, const char **list, int n);
const char *natural(char *line, const char *sep);
int in_function(void);
const char *function_line(const char *line);
int math_line(const char *line);
const char *compile_math(const char *line, size_t depth);
const char *eval_cond(const char *expr, size_t depth, int *result);
const char *eval_expr(const char *expr, size_t depth, double *out, int *out_bool);
void math_leave(size_t level);
const char *compile_test(const char *line);
extern int has_device_ops;
extern int has_cam_ops;
extern int has_display_ops;
extern int has_matrix_ops;
extern int has_rf_ops;
extern int has_lora_ops;
extern int has_wukong_ops;
extern CamConfig cam_cfg;
extern DisplayConfig disp_cfg;
extern LoraConfig lora_cfg;
extern DisplayOp disp_ops[256];
extern size_t disp_op_count;
extern const char *selected_target;
void execute_stream(int emit, void (*line)(const char *), void (*device)(Instruction));
void execute(int emit, void (*line)(const char *));
int eval_test(int id, const unsigned char *facts);
extern FILE *assembly;
void asm_line(const char *text);
const char *host_target(void);
const char *target_triple(const char *target);
enum Stage { ASSEMBLY, OBJECT, LINK };
int drive(enum Stage stage, const char *target, const char *input,
          const char *output, int object_input);
int same_file(const char *a, const char *b);
void print_targets(void);
int emit_esp32(int variant);
int emit_esp32_lx6(void);
int emit_esp32s3(void);
int emit_esp8266(void);
int emit_arm_mcu(const char *target);
int emit_avr(void);
int emit_zynq(void);
int emit_target(const char *target);
void emit_linux(int riscv);
int emit_wasm(const char *path);

#endif
