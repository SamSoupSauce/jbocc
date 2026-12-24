#ifndef JBO_FFI_INPUT_H
#define JBO_FFI_INPUT_H
#include "ffi_runtime.h"

/* Single CLI event loop. Producers and consumers run on the UI thread. */
enum { INPUT_KEY = 1, INPUT_TEXT, INPUT_BUTTON, INPUT_SCROLL, INPUT_TOUCH, INPUT_DEVICE };
void ffi_input_register(FfiContext *ctx);
void ffi_input_push(int kind, int id, int action, double x, double y);
#endif
