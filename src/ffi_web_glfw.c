#ifdef __EMSCRIPTEN__

#include "ffi_runtime.h"
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#include <stdint.h>

/*
 * Minimal GLFW + WebGL 1.0 shim for Emscripten/WASM (Ticket 0013).
 *
 * Targets "#canvas" with a WebGL 1.0 (GLSL ES 1.00) context so pure JBO apps
 * using cpacu_sorcu glfw / bartu_fancu glfw* run unchanged in the browser.
 *
 * When built with -sASYNCIFY and -DJBOCC_HAS_ASYNCIFY=1, glfwSwapBuffers()
 * yields to the browser event loop via emscripten_sleep(0) so synchronous
 * `cabna glfwWindowShouldClose(win) == 0 gasnu ... fanmo cabna.` loops never
 * freeze the main thread.
 */

static EMSCRIPTEN_WEBGL_CONTEXT_HANDLE g_gl_ctx = 0;
static int g_window_sentinel = 1;
static int g_should_close = 0;
static int g_canvas_w = 800;
static int g_canvas_h = 600;
static int g_canvas_resized = 0;

/* Optional host registration hook (e.g. jbogl static WebGL bindings). */
__attribute__((weak)) void ffi_web_register_host(FfiContext *ctx) {
    (void)ctx;
}

void ffi_web_request_close(void) {
    g_should_close = 1;
}

int ffi_web_get_canvas_size(int *out_w, int *out_h) {
    if (out_w) *out_w = g_canvas_w;
    if (out_h) *out_h = g_canvas_h;
    int changed = g_canvas_resized;
    g_canvas_resized = 0;
    return changed;
}

static EM_BOOL on_web_resize(int event_type, const EmscriptenUiEvent *ev, void *user_data) {
    (void)event_type;
    (void)ev;
    (void)user_data;
    int w = 0, h = 0;
    if (emscripten_get_canvas_element_size("#canvas", &w, &h) == EMSCRIPTEN_RESULT_SUCCESS &&
        w > 0 && h > 0 && (w != g_canvas_w || h != g_canvas_h)) {
        g_canvas_w = w;
        g_canvas_h = h;
        g_canvas_resized = 1;
    }
    return EM_FALSE;
}

static JboValue web_glfw_init(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
    g_should_close = 0;
    return jbo_val_i32(1);
}

static JboValue web_glfw_terminate(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
    if (g_gl_ctx > 0) {
        emscripten_webgl_destroy_context(g_gl_ctx);
        g_gl_ctx = 0;
    }
    return jbo_val_void();
}

static JboValue web_glfw_window_hint(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
    return jbo_val_void();
}

static JboValue web_glfw_create_window(size_t nargs, const JboValue *args, void *ctx) {
    (void)ctx;
    int w = (nargs > 0) ? (int)jbo_val_to_double(args[0]) : 800;
    int h = (nargs > 1) ? (int)jbo_val_to_double(args[1]) : 600;
    if (w <= 0) w = 800;
    if (h <= 0) h = 600;
    g_canvas_w = w;
    g_canvas_h = h;
    emscripten_set_canvas_element_size("#canvas", w, h);

    EmscriptenWebGLContextAttributes attrs;
    emscripten_webgl_init_context_attributes(&attrs);
    attrs.majorVersion = 1;
    attrs.minorVersion = 0;
    attrs.alpha = EM_TRUE;
    attrs.depth = EM_TRUE;
    attrs.stencil = EM_FALSE;
    attrs.antialias = EM_TRUE;
    attrs.preserveDrawingBuffer = EM_FALSE;

    g_gl_ctx = emscripten_webgl_create_context("#canvas", &attrs);
    if (g_gl_ctx <= 0) return jbo_val_c_ptr(NULL);
    emscripten_webgl_make_context_current(g_gl_ctx);
    emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, EM_FALSE, on_web_resize);
    return jbo_val_c_ptr(&g_window_sentinel);
}

static JboValue web_glfw_destroy_window(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
    if (g_gl_ctx > 0) {
        emscripten_webgl_destroy_context(g_gl_ctx);
        g_gl_ctx = 0;
    }
    return jbo_val_void();
}

static JboValue web_glfw_make_context_current(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
    if (g_gl_ctx > 0) emscripten_webgl_make_context_current(g_gl_ctx);
    return jbo_val_void();
}

static JboValue web_glfw_swap_interval(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
    return jbo_val_void();
}

static JboValue web_glfw_window_should_close(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
    return jbo_val_i32(g_should_close);
}

static JboValue web_glfw_swap_buffers(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
#ifdef JBOCC_HAS_ASYNCIFY
    emscripten_sleep(0);
#endif
    return jbo_val_void();
}

static JboValue web_glfw_poll_events(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
    int w = 0, h = 0;
    if (emscripten_get_canvas_element_size("#canvas", &w, &h) == EMSCRIPTEN_RESULT_SUCCESS &&
        w > 0 && h > 0 && (w != g_canvas_w || h != g_canvas_h)) {
        g_canvas_w = w;
        g_canvas_h = h;
        g_canvas_resized = 1;
    }
    return jbo_val_void();
}

static JboValue web_glfw_get_framebuffer_size(size_t nargs, const JboValue *args, void *ctx) {
    (void)ctx;
    if (nargs >= 2 && args[1].as.ptr) ffi_write_i32(args[1].as.ptr, 0, g_canvas_w);
    if (nargs >= 3 && args[2].as.ptr) ffi_write_i32(args[2].as.ptr, 0, g_canvas_h);
    return jbo_val_void();
}

void ffi_web_register_defaults(FfiContext *ctx) {
    if (!ctx) return;
    ffi_register_static_lib(ctx, "glfw");
    ffi_register_static_func(ctx, "glfw", "glfwInit", web_glfw_init, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwTerminate", web_glfw_terminate, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwWindowHint", web_glfw_window_hint, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwCreateWindow", web_glfw_create_window, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwDestroyWindow", web_glfw_destroy_window, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwMakeContextCurrent", web_glfw_make_context_current, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwSwapInterval", web_glfw_swap_interval, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwWindowShouldClose", web_glfw_window_should_close, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwSwapBuffers", web_glfw_swap_buffers, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwPollEvents", web_glfw_poll_events, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwGetFramebufferSize", web_glfw_get_framebuffer_size, NULL);
    ffi_web_register_host(ctx);
}

#else
/* Non-Emscripten builds compile this unit as an empty translation unit. */
typedef int jbocc_ffi_web_glfw_unused;
#endif /* __EMSCRIPTEN__ */
