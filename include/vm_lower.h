#ifndef JBO_VM_LOWER_H
#define JBO_VM_LOWER_H

#include "jbo_vm.h"
#include <stddef.h>

/*
 * Lowering from JBO source statements into a JboVmProgram (ticket 0028 step 2).
 * Supports cpacu_sorcu, bartu_fancu, fancu/fanmo fancu, xruti, cusku,
 * local/global assignments, arithmetic, ffi_alloc, ffi_free, ffi_read/write,
 * and FFI calls inside function bodies and top-level code.
 */

typedef struct JboVmModule JboVmModule;

/* Compiles JBO source text into a runnable JboVmProgram.
 * Returns NULL on success, or an error message on failure.
 * Caller must free *out_mod with jbo_vm_module_free(). */
const char *jbo_vm_compile(const char *source, JboVmModule **out_mod);

const JboVmProgram *jbo_vm_module_program(const JboVmModule *mod);
void jbo_vm_module_free(JboVmModule *mod);

#endif
