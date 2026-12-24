#include "argparse.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compiler.h"
#include "mempool.h"
#include "events.h"
#include "threads.h"
#include "segment.h"
#include "array.h"
#include "struct.h"
#include "package.h"
#include "lang.h"
#include "cimport.h"
#include "ffi_runtime.h"
#include "ffi_input.h"
#include "pkg_manifest.h"
#include "jbo_vm.h"
#include "vm_lower.h"
FfiContext *g_ffi_ctx;
const char *verbs[BASE] = {
    [PRAMI]="prami", [PENDO]="pendo", [NELCI]="nelci", [CITKA]="citka",
    [DUNDA]="dunda", [ZVATI]="zvati", [PONSE]="ponse",
    [DJUNO]="djuno", [ZGANA]="zgana", [TAVLA]="tavla"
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

static void cleanup(void) { ffi_ctx_destroy(g_ffi_ctx); free(code); free(messages); }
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
static size_t if_line[64], if_depth;
static unsigned char if_active[64];
enum { MAX_WHILE_DEPTH = 16, MAX_WHILE_BODY = 256, MAX_WHILE_ITERS = 100000 };
static int no_loop_limit;
typedef struct {
    size_t start_line;
    int is_for;
    int is_do;
    int has_cond;
    char cond[1025];
    char step[1025];
    char body[MAX_WHILE_BODY][1025];
    size_t body_lines[MAX_WHILE_BODY];
    size_t nbody;
    int nested;
} WhileFrame;
static WhileFrame while_stack[MAX_WHILE_DEPTH];
static WhileFrame while_replay[MAX_WHILE_DEPTH];
static size_t while_depth;
static size_t while_replay_depth;
static size_t while_iters;
static size_t line_number, function_start;
static int branch_active(void) { return !if_depth || if_active[if_depth - 1]; }
static const char *scope_marker(int op) {
    if (!reserve_instruction()) return "instruction storage exhausted";
    if (op == ENTER) {
        if (depth == 64) return "scope depth exceeds 64";
        opening[depth++] = line_number;
    } else {
        if (!depth) return "unmatched tu'u";
        math_leave(depth);
        struct_scope_leave(depth);
        event_scope_leave(depth);
        threads_scope_leave(depth);
        --depth;
    }
    code[count++] = (Instruction){op, 0, 0, 0};
    return NULL;
}
int english;
int EVAL;
static const char *package_path;
/* Opt-in local package search. Never fetch or execute manifest commands here. */
static const char *import_library(const char *coord, const char *output) {
    static char loaded[JBO_PKG_MAX_DEPS][320];
    static unsigned char loading[JBO_PKG_MAX_DEPS];
    static size_t count_loaded;
    const char *root = package_path ? package_path : getenv("JBO_PACKAGE_PATH");
    if (!root || !*root) return NULL;

    const char *name = strrchr(coord, '/');
    if (!name || strchr(coord, '@') || !jbo_pkg_is_valid_slug(name + 1))
        return "local imports require an unversioned package coordinate";
    ++name;
    if (!output) output = name;
    if (!jbo_pkg_is_valid_slug(output)) return "invalid library output name";
    char key[320];
    if (snprintf(key, sizeof key, "%s:%s", coord, output) >= (int)sizeof key)
        return "library import too long";
    for (size_t i = 0; i < count_loaded; ++i)
        if (!strcmp(loaded[i], key)) return loading[i] ? "cyclic library import" : NULL;
    if (count_loaded == JBO_PKG_MAX_DEPS) return "too many package imports";
    char path[1024], err[512];
    if (snprintf(path, sizeof path, "%s/%s/jbo.package.json", root, name) >= (int)sizeof path)
        return "package path too long";
    JboPkgManifest *m = malloc(sizeof *m);
    if (!m) return "out of memory importing package";
    if (!jbo_pkg_load_manifest(path, m, err, sizeof err)) {
        fprintf(stderr, "%s: %s\n", path, err);
        free(m);
        return "cannot load package";
    }
    const char *error = "missing matching library output";
    for (size_t i = 0; i < m->noutputs; ++i) {
        JboPkgOutput *o = &m->outputs[i];
        if (o->type != JBO_OUT_LIBRARY || strcmp(o->name, output) || strcmp(m->name, name)) continue;
        size_t index = count_loaded++;
        strcpy(loaded[index], key);
        loading[index] = 1;
        error = NULL;
        PackageScope *scope = package_push();
        if (!scope) { error = "out of memory saving package scope"; break; }
        for (size_t j = 0; j < o->njbo_deps && !error; ++j) {
            const char *dep = o->jbo_deps[j];
            if (!strchr(dep, '/')) error = import_library(coord, dep);
            else {
                char site[128], provider[128], package[128];
                if (!jbo_pkg_parse_coord(dep, site, sizeof site, provider, sizeof provider,
                                         package, sizeof package, NULL, 0, NULL, 0))
                    error = "expected library name or package coordinate in jbo_deps";
                else error = import_library(dep, NULL);
            }
        }
        for (size_t j = 0; j < o->nsources && !error; ++j) {
            if (o->sources[j][0] == '/') snprintf(path, sizeof path, "%s", o->sources[j]);
            else snprintf(path, sizeof path, "%s/%s", m->root_dir, o->sources[j]);
            FILE *file = fopen(path, "r");
            if (!file || compile_source(file, NULL)) error = "cannot compile library source";
            if (file) fclose(file);
            if (error) { fprintf(stderr, "%s\n", path); break; }
        }
        package_pop(scope);
        loading[index] = 0;
        break;
    }
    free(m);
    return error;
}

const char *compile_sentence(char *line, size_t start) {
    line_number = start;
    const char *sep = " ";
    if (loop_done) return "code after infinite loop";
    if (jbo_pkg_is_require_stmt(line)) {
        char coord[256];
        if (!jbo_pkg_extract_require_coord(line, coord, sizeof coord))
            return "invalid require statement (expected require <sitename>/<provider>/<package>[@n.n.n])";
        char output[64], extra;
        int fields = sscanf(line, "%*s %*s %63s %c", output, &extra);
        if (fields > 1) return "expected one library output name";
        const char *error = import_library(coord, fields == 1 ? output : NULL);
        line_number = start;
        return error;
    }
    if (ffi_is_stmt(line)) {
        if (listing) return NULL; /* --emit validates syntax without dlopen */
        if (!EVAL && selected_target) return NULL; /* cross-compile must not execute host FFI calls */
        if (!g_ffi_ctx) {
            g_ffi_ctx = ffi_ctx_create();
            if (!g_ffi_ctx) return "cannot allocate FFI context";
            ffi_input_register(g_ffi_ctx);
        }
        return ffi_stmt(g_ffi_ctx, line);
    }
    if (in_function() || !strcmp(line,"fanmo fancu") || !strcmp(line,"fanmo pamei")) return function_line(line);
    if (while_depth) {
        WhileFrame *wf = &while_stack[while_depth - 1];
        int end_while = !strcmp(line,"fanmo cabna");
        int end_for = !strcmp(line,"fanmo ro");
        int end_do = !strcmp(line,"fanmo gasnu");
        if (wf->is_do && !wf->nested && !wf->has_cond &&
            !strncmp(line,"cabna",5) && isspace((unsigned char)line[5])) {
            size_t len = strlen(line);
            if (!(len >= 12 && !strcmp(line + len - 6, " gasnu"))) {
                const char *cond = line + 5;
                while (isspace((unsigned char)*cond)) ++cond;
                size_t clen = strlen(cond);
                while (clen && isspace((unsigned char)cond[clen - 1])) --clen;
                if (!clen) return "missing condition after cabna";
                memcpy(wf->cond, cond, clen);
                wf->cond[clen] = 0;
                wf->has_cond = 1;
                return NULL;
            }
        }
        if (end_while || end_for || end_do) {
            if (wf->nested > 0) {
                --wf->nested;
                if (wf->nbody == MAX_WHILE_BODY) return "loop body exceeds 256 statements";
                strcpy(wf->body[wf->nbody], line);
                wf->body_lines[wf->nbody++] = start;
                return NULL;
            }
            if ((end_for && !wf->is_for) || (end_while && (wf->is_for || wf->is_do)) || (end_do && !wf->is_do))
                return wf->is_for ? "expected fanmo ro to close ro loop"
                     : wf->is_do  ? "expected fanmo gasnu to close gasnu loop"
                                  : "expected fanmo cabna to close cabna loop";
            if (wf->is_do && !wf->has_cond)
                return "missing cabna condition before fanmo gasnu";
            if (while_replay_depth == MAX_WHILE_DEPTH) return "loop nesting depth exceeds 16";
            size_t slot = while_replay_depth++;
            while_replay[slot] = *wf;
            WhileFrame *frame = &while_replay[slot];
            --while_depth;
            const char *err = NULL;
            for (;;) {
                int ok = 1;
                if (!frame->is_do) {
                    err = eval_cond(frame->cond, depth, &ok);
                    if (err || !ok) break;
                }
                if (!no_loop_limit && !g_ffi_ctx && ++while_iters > MAX_WHILE_ITERS) {
                    err = "loop iteration limit exceeded";
                    break;
                }
                for (size_t j = 0; j < frame->nbody; ++j) {
                    char copy[1025];
                    strcpy(copy, frame->body[j]);
                    err = compile_sentence(copy, frame->body_lines[j]);
                    if (err) break;
                }
                if (err) break;
                if (frame->is_for) {
                    char step[1025];
                    strcpy(step, frame->step);
                    err = compile_math(step, depth);
                    if (err) break;
                }
                if (frame->is_do) {
                    err = eval_cond(frame->cond, depth, &ok);
                    if (err || !ok) break;
                }
            }
            --while_replay_depth;
            return err;
        }
        if ((!strncmp(line,"cabna",5) && (!line[5] || isspace((unsigned char)line[5])) &&
             strlen(line) >= 12 && !strcmp(line + strlen(line) - 6, " gasnu")) ||
            (!strncmp(line,"ro",2) && (!line[2] || isspace((unsigned char)line[2]))) ||
            !strcmp(line,"gasnu"))
            ++wf->nested;
        if (wf->nbody == MAX_WHILE_BODY) return "loop body exceeds 256 statements";
        strcpy(wf->body[wf->nbody], line);
        wf->body_lines[wf->nbody++] = start;
        return NULL;
    }
    if (!strcmp(line,"fanmo cabna")) return branch_active() ? "unmatched fanmo cabna" : NULL;
    if (!strcmp(line,"fanmo ro")) return branch_active() ? "unmatched fanmo ro" : NULL;
    if (!strcmp(line,"fanmo gasnu")) return branch_active() ? "unmatched fanmo gasnu" : NULL;
    if (!strcmp(line,"gasnu")) {
        if (!branch_active()) return NULL;
        if (while_depth == MAX_WHILE_DEPTH) return "loop nesting depth exceeds 16";
        WhileFrame *wf = &while_stack[while_depth++];
        wf->start_line = start;
        wf->is_for = 0;
        wf->is_do = 1;
        wf->has_cond = 0;
        wf->cond[0] = 0;
        wf->step[0] = 0;
        wf->nbody = 0;
        wf->nested = 0;
        return NULL;
    }
    if (!strncmp(line,"ro",2) && (!line[2] || isspace((unsigned char)line[2]))) {
        if (!branch_active()) return NULL;
        if (while_depth == MAX_WHILE_DEPTH) return "loop nesting depth exceeds 16";
        size_t len = strlen(line);
        if (len < 9 || strcmp(line + len - 6, " gasnu"))
            return "expected gasnu after ro header";
        const char *hdr = line + 2;
        while (isspace((unsigned char)*hdr)) ++hdr;
        const char *end = line + len - 6;
        const char *s1 = memchr(hdr, ';', (size_t)(end - hdr));
        if (!s1) return "expected 'init; condition; step' in ro loop";
        const char *s2 = memchr(s1 + 1, ';', (size_t)(end - (s1 + 1)));
        if (!s2) return "expected 'init; condition; step' in ro loop";
        char init[1025], cond[1025], step[1025];
        size_t l1 = (size_t)(s1 - hdr);
        size_t l2 = (size_t)(s2 - (s1 + 1));
        size_t l3 = (size_t)(end - (s2 + 1));
        while (l1 && isspace((unsigned char)hdr[l1 - 1])) --l1;
        const char *p2 = s1 + 1; while (l2 && isspace((unsigned char)*p2)) { ++p2; --l2; }
        while (l2 && isspace((unsigned char)p2[l2 - 1])) --l2;
        const char *p3 = s2 + 1; while (l3 && isspace((unsigned char)*p3)) { ++p3; --l3; }
        while (l3 && isspace((unsigned char)p3[l3 - 1])) --l3;
        if (!l1 || !l2 || !l3) return "ro loop requires non-empty init, condition and step";
        memcpy(init, hdr, l1); init[l1] = 0;
        memcpy(cond, p2, l2);  cond[l2] = 0;
        memcpy(step, p3, l3);  step[l3] = 0;
        /* If init is a bare identifier without assignment/operators, default it to 0 if undefined. */
        int bare = 1;
        for (size_t k = 0; k < l1; ++k)
            if (!isalnum((unsigned char)init[k]) && init[k] != '_') { bare = 0; break; }
        if (bare) {
            if (!math_line(init)) {
                char assign[1032];
                snprintf(assign, sizeof assign, "%s = 0", init);
                const char *err = compile_math(assign, depth);
                if (err) return err;
            }
        } else {
            const char *err = compile_math(init, depth);
            if (err) return err;
        }
        WhileFrame *wf = &while_stack[while_depth++];
        wf->start_line = start;
        wf->is_for = 1;
        wf->is_do = 0;
        wf->has_cond = 1;
        strcpy(wf->cond, cond);
        strcpy(wf->step, step);
        wf->nbody = 0;
        wf->nested = 0;
        return NULL;
    }
    if (!strncmp(line,"cabna",5) && (!line[5] || isspace((unsigned char)line[5]))) {
        if (!branch_active()) return NULL;
        if (while_depth == MAX_WHILE_DEPTH) return "loop nesting depth exceeds 16";
        size_t len = strlen(line);
        if (len < 12 || strcmp(line + len - 6, " gasnu"))
            return "expected gasnu after cabna condition";
        const char *cond = line + 5;
        while (isspace((unsigned char)*cond)) ++cond;
        size_t clen = (size_t)((line + len - 6) - cond);
        while (clen && isspace((unsigned char)cond[clen - 1])) --clen;
        if (!clen) return "missing condition after cabna";
        WhileFrame *wf = &while_stack[while_depth++];
        wf->start_line = start;
        wf->is_for = 0;
        wf->is_do = 0;
        wf->has_cond = 1;
        memcpy(wf->cond, cond, clen);
        wf->cond[clen] = 0;
        wf->step[0] = 0;
        wf->nbody = 0;
        wf->nested = 0;
        return NULL;
    }
    if (!strcmp(line,"fanmo ganai")) {
        if (!if_depth) return "unmatched fanmo ganai";
        --if_depth;
        return NULL;
    }
    if (!strncmp(line,"ganai",5) && (!line[5] || isspace((unsigned char)line[5]))) {
        if (if_depth == 64) return "ganai nesting depth exceeds 64";
        size_t len = strlen(line);
        if (len < 9 || strcmp(line + len - 3, " gi"))
            return "expected gi after ganai condition";
        if_line[if_depth] = start;
        if (!branch_active()) {
            if_active[if_depth++] = 0;
            return NULL;
        }
        const char *cond = line + 5;
        while (isspace((unsigned char)*cond)) ++cond;
        size_t clen = (size_t)((line + len - 3) - cond);
        while (clen && isspace((unsigned char)cond[clen - 1])) --clen;
        if (!clen) return "missing condition after ganai";
        char buf[1025];
        memcpy(buf, cond, clen);
        buf[clen] = 0;
        int ok = 0;
        const char *error = eval_cond(buf, depth, &ok);
        if (error) return error;
        if_active[if_depth++] = (unsigned char)ok;
        return NULL;
    }
    if (!branch_active()) return NULL;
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
    if (segment_is_stmt(line)) return segment_stmt(line, selected_target);
    if (!segment_is_active()) return NULL;
    if (!strcmp(line, "tu'e")) return scope_marker(ENTER);
    if (!strcmp(line, "tu'u")) return scope_marker(LEAVE);
    if (!strncmp(line, "test", 4) && (!line[4] || isspace((unsigned char)line[4])))
        return listing ? "test expressions cannot be listed with --emit" : compile_test(line + 4);
    if (event_is_stmt(line)) return event_stmt(line, depth);
    if (threads_is_stmt(line)) return threads_stmt(line, depth);
    if (!strncmp(line, "cusku", 5) && (!line[5] || isspace((unsigned char)line[5]))) {
        const char *q = line + 5;
        while (isspace((unsigned char)*q)) ++q;
        size_t ql = strlen(q);
        if (ql >= 2 && q[0] == '"' && q[ql - 1] == '"') {
            if (!reserve_instruction()) return "instruction storage exhausted";
            size_t di = 0;
            for (size_t si = 1; si + 1 < ql; ++si) {
                char ch = q[si];
                if (ch == '\\' && si + 2 < ql) {
                    ++si;
                    switch (q[si]) {
                    case 'n':  ch = '\n'; break;
                    case 'r':  ch = '\r'; break;
                    case 't':  ch = '\t'; break;
                    case '\\': ch = '\\'; break;
                    case '"':  ch = '"';  break;
                    default:   ch = q[si]; break;
                    }
                }
                if (di + 1 >= sizeof messages[0]) return "quoted text exceeds 127 characters";
                messages[count][di++] = ch;
            }
            messages[count][di] = 0;
            code[count++] = (Instruction){PRINT, 0, 0, 0};
            return NULL;
        }
        if (struct_is_lerfu(q)) {
            if (!reserve_instruction()) return "instruction storage exhausted";
            if (!struct_get_lerfu_str(q, messages[count], sizeof messages[0]))
                return "failed to read .lerfu string";
            code[count++] = (Instruction){PRINT, 0, 0, 0};
            return NULL;
        }
        return "cusku/print requires a double-quoted string (\"...\") or a .lerfu string variable";
    }
    if (package_is_stmt(line)) return package_stmt(line);
    if (struct_is_stmt(line)) return struct_stmt(line, depth);
    if (array_is_stmt(line)) return array_stmt(line, depth);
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
    size_t facts_len = (size_t)RELATIONS * MA * MA;
    unsigned char *facts = calloc(facts_len, 1);
    if (!facts) { fputs("Error: out of memory allocating fact table\n", stderr); return; }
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
                for (size_t j = 0; j < facts_len; ++j)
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
            static const char *conv_names[] = {"", "te ", "ve ", "xe "};
            static const char *scale_names[] = {"", "na'e ", "no'e ", "to'e "};
            int conv_id = v / CONV_STRIDE; v %= CONV_STRIDE;
            int scale_id = v / SCALE_STRIDE; v %= SCALE_STRIDE;
            printf("%s ", ops[ins.op]);
            if (v >= POLARITY_STRIDE) { printf("na "); v -= POLARITY_STRIDE; }
            if (scale_id > 0 && scale_id < 4) fputs(scale_names[scale_id], stdout);
            if (conv_id > 0 && conv_id < 4) fputs(conv_names[conv_id], stdout);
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
    free(facts);
}

static int try_run_vm_trailer(const char *exe_path) {
    FILE *f = fopen(exe_path, "rb");
    if (!f) return -1;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return -1; }
    long total = ftell(f);
    if (total < 12) { fclose(f); return -1; }
    if (fseek(f, total - 12, SEEK_SET) != 0) { fclose(f); return -1; }
    unsigned char foot[12];
    if (fread(foot, 1, 12, f) != 12 || memcmp(foot + 8, "JBVM", 4) != 0) { fclose(f); return -1; }
    uint64_t len = 0;
    for (int i = 0; i < 8; ++i) len |= (uint64_t)foot[i] << (8 * i);
    if (len == 0 || len > (uint64_t)(total - 12)) { fclose(f); return -1; }
    unsigned char *buf = malloc((size_t)len);
    if (!buf) { fclose(f); return 1; }
    if (fseek(f, total - 12 - (long)len, SEEK_SET) != 0 || fread(buf, 1, (size_t)len, f) != (size_t)len) {
        free(buf); fclose(f); return 1;
    }
    fclose(f);
    const char *err = NULL;
    JboVmImage *img = jbo_vm_image_load(buf, (size_t)len, &err);
    free(buf);
    if (!img) { fprintf(stderr, "Error: %s\n", err ? err : "invalid VM image"); return 1; }
    FfiContext *ffi = ffi_ctx_create();
    if (!ffi) { jbo_vm_image_free(img); fputs("Error: cannot allocate FFI context\n", stderr); return 1; }
    ffi_input_register(ffi);
    err = jbo_vm_run(jbo_vm_image_program(img), NULL, ffi, NULL);
    ffi_ctx_destroy(ffi);
    jbo_vm_image_free(img);
    if (err) { fprintf(stderr, "Error: %s\n", err); return 1; }
    return 0;
}

static int resolve_target_runtime(const char *target, const char *self_exe, char *out_path, size_t cap) {
    if (!target) {
        snprintf(out_path, cap, "%s", self_exe);
        return 1;
    }
    const char *home = getenv("HOME");
    char cache_dir[512];
    snprintf(cache_dir, sizeof cache_dir, "%s/.cache/jbo/runtimes/%s", home ? home : "/tmp", target);
    snprintf(out_path, cap, "%s/jbo%s", cache_dir, strncmp(target, "windows", 7) == 0 ? ".exe" : "");
    FILE *probe = fopen(out_path, "rb");
    if (probe) { fclose(probe); return 1; }
    const char *cc = NULL;
    if (!strcmp(target, "windows-x64")) cc = "x86_64-w64-mingw32-gcc";
    else if (!strcmp(target, "windows-arm64")) cc = "aarch64-w64-mingw32-gcc";
    else if (!strcmp(target, "linux-x64")) cc = "x86_64-linux-gnu-gcc";
    else if (!strcmp(target, "linux-arm64")) cc = "aarch64-linux-gnu-gcc";
    else if (!strcmp(target, "macos-x64")) cc = "o64-clang";
    else if (!strcmp(target, "macos-arm64")) cc = "oa64-clang";
    if (!cc) {
        fprintf(stderr, "Error: on-demand FFI runtime build is not supported for target '%s'\n", target);
        return 0;
    }
    char chk[256];
    snprintf(chk, sizeof chk, "command -v %s >/dev/null 2>&1", cc);
    if (system(chk) != 0) {
        fprintf(stderr, "Error: missing cross-toolchain '%s' for target '%s' (cannot build FFI runtime on demand)\n", cc, target);
        return 0;
    }
    char cmd[1024];
    snprintf(cmd, sizeof cmd, "mkdir -p '%s' && cmake -S . -B '%s/build' -DCMAKE_C_COMPILER='%s' >/dev/null 2>&1 && cmake --build '%s/build' --target jbocc -j >/dev/null 2>&1 && cp '%s/build/jbo' '%s'",
             cache_dir, cache_dir, cc, cache_dir, cache_dir, out_path);
    if (system(cmd) != 0) {
        fprintf(stderr, "Error: failed to build FFI runtime for target '%s' with '%s'\n", target, cc);
        return 0;
    }
    return 1;
}

int main(int argc, char **argv) {
    int trailer_rc = try_run_vm_trailer(argv[0]);
    if (trailer_rc >= 0) return trailer_rc;
    if (argc >= 2) {
        int allow_shell = 0;
        const char *target_name = NULL;
        const char *manifest_path = "jbo.package.json";
        for (int i = 2; i < argc; ++i) {
            if (!strcmp(argv[i], "--allow-shell")) allow_shell = 1;
            else if (!strcmp(argv[i], "--manifest") && i + 1 < argc) manifest_path = argv[++i];
            else if (!target_name && argv[i][0] != '-') target_name = argv[i];
        }
        if (!strcmp(argv[1], "init"))     return jbo_pkg_cmd_init(target_name ? target_name : ".");
        if (!strcmp(argv[1], "validate")) return jbo_pkg_cmd_validate(manifest_path);
        if (!strcmp(argv[1], "fetch"))    return jbo_pkg_cmd_fetch(manifest_path);
        if (!strcmp(argv[1], "build"))    return jbo_pkg_cmd_build(manifest_path, target_name, allow_shell, argv[0]);
        if (!strcmp(argv[1], "run"))      return jbo_pkg_cmd_run(manifest_path, target_name, allow_shell, argv[0]);
    }
    int run = 0, object = 0, asm_mode = 0, list_targets = 0, bind_c = 0;
    int ffi_pack = 0, ffi_shared = 0, use_vm = 0;
    int max_mem = 0;
    const char *source = NULL, *wasm_path = NULL;
    const char *target = NULL, *output = NULL, *input_lang = NULL;
    const char *usage[] = {"jbocc [options] (FILE | - | --eval STR)", NULL};
    struct argparse_option options[] = {
        OPT_HELP(),
        OPT_BOOLEAN('e', "english", &english, "translate printed quotes into English", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN(0, "bind-c", &bind_c, "parse C header (+ optional .c sources) into <out>.jbo and <out>.a", NULL, 0, OPT_NONEG),
        OPT_STRING(0, "package-path", &package_path, "local root containing package directories", NULL, 0, 0),
        OPT_STRING(0, "input-language", &input_lang, "input token language: jbo (default), en, or .json path (-il)", NULL, 0, 0),
        OPT_INTEGER('M', "max-memory", &max_mem, "limit dynamic memory pool to N bytes (0 = unlimited)", NULL, 0, 0),
        OPT_BOOLEAN(0, "emit", &listing, "show instructions", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN('S', "asm", &asm_mode, "stop after emitting assembly (.S)", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN('c', "compile", &object, "assemble without linking (.o)", NULL, 0, OPT_NONEG),
        OPT_STRING('o', "output", &output, "name the output file (- for assembly stdout)", NULL, 0, 0),
        OPT_STRING(0, "eval", &source, "compile inline source instead of a file", NULL, 0, 0),
        OPT_BOOLEAN(0, "run", &run, "evaluate without compiling a binary", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN(0, "no-loop-limit", &no_loop_limit, "disable cabna loop iteration cap (auto-disabled for FFI apps)", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN(0, "list-targets", &list_targets, "list assembly targets and exit", NULL, 0, OPT_NONEG),
        OPT_STRING('t', "target", &target, "select target (see --list-targets)", NULL, 0, 0),
        OPT_STRING(0, "wasm", &wasm_path, "write a portable WebAssembly module", NULL, 0, 0),
        OPT_BOOLEAN(0, "ffi-pack", &ffi_pack, "bundle FFI runtime + program (static FFI mode)", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN(0, "ffi-shared", &ffi_shared, "bundle FFI runtime + program (load shared libs next to executable)", NULL, 0, OPT_NONEG),
        OPT_BOOLEAN(0, "vm", &use_vm, "run program directly on the jbo_vm bytecode VM", NULL, 0, OPT_NONEG),
        OPT_END()
    };
    struct argparse parser;
    argparse_init(&parser, options, usage, 0);
    argparse_describe(&parser, "Use - for stdin. By default, link a host executable.", NULL);
    const char **args = calloc((size_t)argc + 1, sizeof *args);
    if (!args) { perror("arguments"); return 1; }
    for (int i = 0; i < argc; i++)
        args[i] = !strcmp(argv[i], "-il") ? "--input-language" : argv[i];
    int files = argparse_parse(&parser, argc, args);
    if (bind_c) {
        if (files < 1) {
            free(args);
            fputs("Error: --bind-c requires a C header file\n", stderr);
            return 2;
        }
        const char *hdr = args[0];
        const char *prefix = output ? output : "cbind";
        int rc = cimport_bind(hdr, args + 1, files - 1, prefix);
        free(args);
        return rc;
    }
    const char *path = files == 1 ? args[0] : NULL;
    free(args);
    if (list_targets) { print_targets(); return 0; }
    if (max_mem < 0) {
        fputs("Error: --max-memory must be >= 0\n", stderr);
        return 2;
    }
    if (max_mem > 0) jbo_pool_set_limit((size_t)max_mem);
    if (input_lang) {
        const char *lerr = lang_select(input_lang);
        if (lerr) {
            fprintf(stderr, "Error: %s\n", lerr);
            return 2;
        }
    }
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
    if (ffi_pack && ffi_shared) {
        fputs("Error: choose either --ffi-pack or --ffi-shared\n", stderr);
        return 2;
    }
    if (ffi_pack || ffi_shared || use_vm) {
        char *buf = NULL;
        if (source) {
            buf = malloc(strlen(source) + 1);
            if (!buf) return 1;
            strcpy(buf, source);
        } else {
            FILE *f = !strcmp(path, "-") ? stdin : fopen(path, "rb");
            if (!f) { perror(path); return 1; }
            size_t cap = 4096, len = 0;
            buf = malloc(cap);
            if (!buf) { if (f != stdin) fclose(f); return 1; }
            while (!feof(f)) {
                if (len + 4096 > cap) { cap *= 2; char *nb = realloc(buf, cap); if (!nb) { free(buf); if (f != stdin) fclose(f); return 1; } buf = nb; }
                len += fread(buf + len, 1, 4096, f);
            }
            buf[len] = 0;
            if (f != stdin) fclose(f);
        }
        JboVmModule *mod = NULL;
        const char *cerr = jbo_vm_compile(buf, &mod);
        free(buf);
        if (cerr) { fprintf(stderr, "Error: %s\n", cerr); return 1; }
        if (use_vm && !ffi_pack && !ffi_shared) {
            FfiContext *ffi = ffi_ctx_create();
            if (!ffi) { jbo_vm_module_free(mod); fputs("Error: cannot allocate FFI context\n", stderr); return 1; }
            ffi_input_register(ffi);
            const char *verr = jbo_vm_run(jbo_vm_module_program(mod), NULL, ffi, NULL);
            ffi_ctx_destroy(ffi);
            jbo_vm_module_free(mod);
            if (verr) { fprintf(stderr, "Error: %s\n", verr); return 1; }
            return 0;
        }
        unsigned char *img = NULL; size_t img_len = 0;
        if (!jbo_vm_image_save(jbo_vm_module_program(mod), &img, &img_len)) {
            jbo_vm_module_free(mod);
            fputs("Error: cannot serialize VM program\n", stderr);
            return 1;
        }
        jbo_vm_module_free(mod);
        const char *out_file = output ? output : "a.out";
        char runtime_exe[1024];
        if (!resolve_target_runtime(target, argv[0], runtime_exe, sizeof runtime_exe)) {
            free(img);
            return 1;
        }
        FILE *self_f = fopen(runtime_exe, "rb");
        if (!self_f) { free(img); perror(runtime_exe); return 1; }
        FILE *out_f = fopen(out_file, "wb");
        if (!out_f) { fclose(self_f); free(img); perror(out_file); return 1; }
        unsigned char copy_buf[8192];
        size_t nread;
        while ((nread = fread(copy_buf, 1, sizeof copy_buf, self_f)) > 0) fwrite(copy_buf, 1, nread, out_f);
        fclose(self_f);
        fwrite(img, 1, img_len, out_f);
        free(img);
        unsigned char foot[12];
        uint64_t l64 = (uint64_t)img_len;
        for (int i = 0; i < 8; ++i) foot[i] = (unsigned char)((l64 >> (8 * i)) & 0xff);
        memcpy(foot + 8, "JBVM", 4);
        fwrite(foot, 1, 12, out_f);
        int bad = ferror(out_f) || fclose(out_f);
        if (bad) { perror(out_file); return 1; }
#ifndef _WIN32
        {
            char cmd[512];
            snprintf(cmd, sizeof cmd, "chmod +x '%s'", out_file);
            (void)system(cmd);
        }
#endif
        return 0;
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
    EVAL = run;
    int failed = compile_source(in,source);
    if (in && in != stdin) fclose(in);
    if (failed) return 1;
    if (in_function()) {
        fprintf(stderr, "line %zu: missing fanmo fancu\n", function_start);
        return 1;
    }
    if (in_struct()) {
        fputs("Error: missing fanmo stura\n", stderr);
        return 1;
    }
    if (in_event_handler()) {
        fputs("Error: missing fanmo ca / end when\n", stderr);
        return 1;
    }
    {
        const char *derr = event_drain(0);
        if (derr) { fprintf(stderr, "Error: %s\n", derr); return 1; }
    }
    if (depth) {
        fprintf(stderr, "line %zu: missing tu'u for tu'e\n", opening[depth-1]);
        return 1;
    }
    if (loop_line) {
        fprintf(stderr,"line %zu: missing fanmo rapli\n", loop_line);
        return 1;
    }
    if (if_depth) {
        fprintf(stderr,"line %zu: missing fanmo ganai\n", if_line[if_depth-1]);
        return 1;
    }
    if (while_depth) {
        WhileFrame *wf = &while_stack[while_depth-1];
        fprintf(stderr,"line %zu: missing %s\n", wf->start_line,
                wf->is_for ? "fanmo ro" : wf->is_do ? "fanmo gasnu" : "fanmo cabna");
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
