#ifndef JBO_VM_H
#define JBO_VM_H

#include "jbo_value.h"
#include "ffi_runtime.h"
#include <stddef.h>
#include <stdint.h>

/*
 * Runtime VM (ticket 0028). A typed stack machine that runs a compiled
 * program, including FFI calls. The compiler lowers statements to this
 * bytecode; programs that use no FFI never include the VM.
 */

typedef enum {
    VM_PUSH_CONST,   /* push consts[a] */
    VM_POP,
    VM_DUP,
    VM_LOAD,         /* push local[a] */
    VM_STORE,        /* pop into local[a] */
    VM_LOAD_G,       /* push global[a] */
    VM_STORE_G,      /* pop into global[a] */
    VM_ADD, VM_SUB, VM_MUL, VM_DIV, VM_MOD, VM_NEG,
    VM_EQ, VM_NE, VM_LT, VM_LE, VM_GT, VM_GE, VM_NOT,
    VM_JMP,          /* pc = a */
    VM_JZ,           /* pop; if zero, pc = a */
    VM_JNZ,          /* pop; if non-zero, pc = a */
    VM_CALL,         /* call funcs[a] with its nargs arguments */
    VM_RET,          /* return top of stack (or void if empty frame) */
    VM_ALLOC,        /* pop size; push ptr */
    VM_FREE,         /* pop ptr */
    VM_MEM_READ,     /* a = JboValueKind; pop offset, pop ptr; push value */
    VM_MEM_WRITE,    /* a = JboValueKind; pop value, pop offset, pop ptr */
    VM_FFI_CALL,     /* call binds[a]; pops its args; pushes result if non-void */
    VM_CALLBACK,     /* create C callback for funcs[a]; pushes ptr */
    VM_PRINT,        /* pop value, print it with a trailing newline */
    VM_HALT
} JboVmOp;

typedef struct { uint8_t op; int32_t a; } JboVmInsn;

typedef struct {
    const JboVmInsn *code;
    size_t ncode;
    size_t nargs;
    size_t nlocals; /* includes the arguments */
} JboVmFunc;

typedef struct {
    const char *alias;
    const char *path;   /* resolved by the host; see --ffi-pack / --ffi-shared */
} JboVmLib;

typedef struct {
    const char *name;
    size_t nfields;
    JboValueKind field_types[8];
    const char *field_names[8];
} JboVmStruct;

typedef struct {
    const char *alias;
    const char *lib;
    const char *symbol;
    JboValueKind ret;
    size_t nargs;
    JboValueKind args[8];
    int ret_struct_id;
    int arg_struct_ids[8];
} JboVmBind;

typedef struct {
    const JboVmFunc *funcs; size_t nfuncs;
    const JboValue *consts; size_t nconsts;
    const JboVmLib *libs;   size_t nlibs;
    const JboVmBind *binds; size_t nbinds;
    size_t nglobals;
    size_t entry;           /* index of the function to run first */
    const JboVmStruct *structs; size_t nstructs;
} JboVmProgram;

typedef struct {
    uint64_t max_fuel;      /* 0 = unlimited */
    uint32_t max_depth;     /* 0 = 256 */
} JboVmLimits;

/* Runs the program. Returns NULL on success, or a static/last-error string.
 * *out receives the entry function's return value when out is non-NULL. */
const char *jbo_vm_run(const JboVmProgram *prog, const JboVmLimits *limits,
                       FfiContext *ffi, JboValue *out);

/* Serialized program image (little-endian, magic "JBVM", version 1).
 * Used to append a compiled program to a runtime binary. Constants of kind
 * void, struct and non-null pointer are not serializable. */
typedef struct JboVmImage JboVmImage;
int jbo_vm_image_save(const JboVmProgram *prog, unsigned char **out, size_t *out_len); /* 1 on success; caller frees *out */
JboVmImage *jbo_vm_image_load(const unsigned char *data, size_t len, const char **err);
const JboVmProgram *jbo_vm_image_program(const JboVmImage *img);
void jbo_vm_image_free(JboVmImage *img);

#endif
