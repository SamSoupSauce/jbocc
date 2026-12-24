#include "ffi_input.h"

enum { CAPACITY = 256 };
typedef struct {
    int kind, id, action;
    double x, y;
} InputEvent;
static InputEvent queue[CAPACITY];
static unsigned head, count, dropped;

void ffi_input_push(int kind, int id, int action, double x, double y) {
    if (count == CAPACITY) {
        head = (head + 1) % CAPACITY;
        --count;
        ++dropped;
    }
    queue[(head + count++) % CAPACITY] = (InputEvent){kind, id, action, x, y};
}

static JboValue next_event(size_t n, const JboValue *args, void *user) {
    (void)user;
    if (!count || n != 1 || args[0].kind != JBO_VAL_PTR || !args[0].as.ptr)
        return jbo_val_i32(0);
    void *out = args[0].as.ptr;
    InputEvent *e = &queue[head];
    ffi_write_i32(out, 0, e->kind);
    ffi_write_i32(out, 4, e->id);
    ffi_write_i32(out, 8, e->action);
    ffi_write_i32(out, 12, (int32_t)dropped);
    ffi_write_f64(out, 16, e->x);
    ffi_write_f64(out, 24, e->y);
    head = (head + 1) % CAPACITY;
    --count;
    return jbo_val_i32(e->kind);
}

#ifndef __EMSCRIPTEN__
static JboValue on_input(size_t n, const JboValue *args, void *user) {
    (void)user;
    if (n == 5) ffi_input_push(INPUT_KEY, args[1].as.i32, args[3].as.i32, args[2].as.i32, args[4].as.i32);
    if (n == 4) ffi_input_push(INPUT_BUTTON, args[1].as.i32, args[2].as.i32, 0, args[3].as.i32);
    if (n == 3) ffi_input_push(INPUT_SCROLL, 0, 0, args[1].as.f64, args[2].as.f64);
    if (n == 2 && args[0].kind == JBO_VAL_PTR) ffi_input_push(INPUT_TEXT, args[1].as.u32, 0, 0, 0);
    if (n == 2 && args[0].kind == JBO_VAL_I32)
        ffi_input_push(INPUT_DEVICE, args[0].as.i32, args[1].as.i32 == 0x40001, 0, 0);
    return jbo_val_void();
}

typedef struct {
    const char *symbol;
    size_t argc;
    JboValueKind types[5];
    void *callback;
} Hook;
static Hook hooks[] = {
    {"glfwSetKeyCallback", 5, {JBO_VAL_PTR,JBO_VAL_I32,JBO_VAL_I32,JBO_VAL_I32,JBO_VAL_I32}, NULL},
    {"glfwSetMouseButtonCallback", 4, {JBO_VAL_PTR,JBO_VAL_I32,JBO_VAL_I32,JBO_VAL_I32}, NULL},
    {"glfwSetScrollCallback", 3, {JBO_VAL_PTR,JBO_VAL_F64,JBO_VAL_F64}, NULL},
    {"glfwSetCharCallback", 2, {JBO_VAL_PTR,JBO_VAL_U32}, NULL},
    {"glfwSetJoystickCallback", 2, {JBO_VAL_I32,JBO_VAL_I32}, NULL}
};
#endif

static JboValue listen(size_t n, const JboValue *args, void *user) {
    if (n != 1 || args[0].kind != JBO_VAL_PTR || !args[0].as.ptr) return jbo_val_i32(0);
#ifdef __EMSCRIPTEN__
    (void)user; /* HTML callbacks are installed at window creation. */
#else
    FfiContext *ctx = user;
    for (size_t i = 0; i < sizeof hooks / sizeof *hooks; ++i) {
        Hook *h = &hooks[i];
        if (!h->callback)
            h->callback = ffi_create_callback(ctx, JBO_VAL_VOID, h->argc, h->types, on_input, NULL, NULL);
        if (!h->callback) return jbo_val_i32(0);
        /* Use libffi for the setters too. No compile-time GLFW dependency. */
        JboValueKind types[] = {JBO_VAL_PTR, JBO_VAL_PTR};
        JboValue values[] = {args[0], jbo_val_c_ptr(h->callback)};
        int global = h->types[0] == JBO_VAL_I32;
        JboValue result;
        if (!ffi_bind_func(ctx, h->symbol, "glfw", h->symbol, JBO_VAL_PTR, -1,
                           2 - global, types, NULL, 0) ||
            !ffi_call_func(ctx, h->symbol, 2 - global, values + global, &result))
            return jbo_val_i32(0);
    }
#endif
    head = count = dropped = 0;
    return jbo_val_i32(1);
}

void ffi_input_register(FfiContext *ctx) {
    ffi_register_static_func(ctx, "jbo_input", "input_listen", listen, ctx);
    ffi_register_static_func(ctx, "jbo_input", "input_next", next_event, ctx);
}
