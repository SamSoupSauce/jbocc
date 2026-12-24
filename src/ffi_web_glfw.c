#ifdef __EMSCRIPTEN__

#include "ffi_runtime.h"
#include "ffi_input.h"
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#include <stdint.h>
#include <string.h>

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

/* Optional host registration hook (e.g. static WebGL bindings provided by a downstream host). */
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

static unsigned char keys[349], buttons[8];
static double cursor_x, cursor_y, time_origin;

static EM_BOOL key_event(int type, const EmscriptenKeyboardEvent *e, void *data) {
    (void)data;
    int key = e->keyCode;
    switch (key) {
        case 27: key = 256; break;
        case 13: key = 257; break;
        case 9: key = 258; break;
        case 8: key = 259; break;
        case 39: key = 262; break;
        case 37: key = 263; break;
        case 40: key = 264; break;
        case 38: key = 265; break;
        default:
            if (key != 32 && !(key >= 48 && key <= 57) && !(key >= 65 && key <= 90))
                return EM_FALSE;
    }
    keys[key] = type == EMSCRIPTEN_EVENT_KEYDOWN;
    ffi_input_push(INPUT_KEY, key, keys[key] && e->repeat ? 2 : keys[key], 0, 0);
    return EM_FALSE;
}

static EM_BOOL mouse_event(int type, const EmscriptenMouseEvent *e, void *data) {
    (void)data;
    double w = 0, h = 0;
    emscripten_get_element_css_size("#canvas", &w, &h);
    cursor_x = w > 0 ? e->targetX * g_canvas_w / w : e->targetX;
    cursor_y = h > 0 ? e->targetY * g_canvas_h / h : e->targetY;
    if (type == EMSCRIPTEN_EVENT_MOUSEDOWN || type == EMSCRIPTEN_EVENT_MOUSEUP) {
        int button = e->button == 1 ? 2 : e->button == 2 ? 1 : e->button;
        ffi_input_push(INPUT_BUTTON, button, type == EMSCRIPTEN_EVENT_MOUSEDOWN, cursor_x, cursor_y);
    }
    for (int i = 0; i < 5; ++i) buttons[i] = !!(e->buttons & (1 << i));
    return EM_FALSE;
}

static EM_BOOL clear_input(int type, const EmscriptenFocusEvent *e, void *data) {
    (void)type; (void)e; (void)data;
    memset(keys, 0, sizeof keys);
    memset(buttons, 0, sizeof buttons);
    return EM_FALSE;
}

static EM_BOOL touch_event(int type, const EmscriptenTouchEvent *e, void *data) {
    (void)data;
    int action = type == EMSCRIPTEN_EVENT_TOUCHSTART ? 1 :
                 type == EMSCRIPTEN_EVENT_TOUCHMOVE ? 2 :
                 type == EMSCRIPTEN_EVENT_TOUCHCANCEL ? 3 : 0;
    double w = 0, h = 0;
    emscripten_get_element_css_size("#canvas", &w, &h);
    for (int i = 0; i < e->numTouches; ++i) {
        const EmscriptenTouchPoint *p = &e->touches[i];
        if (p->isChanged)
            ffi_input_push(INPUT_TOUCH, p->identifier, action,
                w > 0 ? p->targetX * g_canvas_w / w : p->targetX,
                h > 0 ? p->targetY * g_canvas_h / h : p->targetY);
    }
    return EM_TRUE;
}

static EM_BOOL wheel_event(int type, const EmscriptenWheelEvent *e, void *data) {
    (void)type; (void)data;
    ffi_input_push(INPUT_SCROLL, 0, 0, e->deltaX, -e->deltaY);
    return EM_FALSE;
}

static EM_BOOL text_event(int type, const EmscriptenKeyboardEvent *e, void *data) {
    (void)type; (void)data;
    if (e->charCode) ffi_input_push(INPUT_TEXT, e->charCode, 0, 0, 0);
    return EM_FALSE;
}

static void input_callbacks(int enable) {
    emscripten_set_touchstart_callback("#canvas", NULL, 0, enable ? touch_event : NULL);
    emscripten_set_touchmove_callback("#canvas", NULL, 0, enable ? touch_event : NULL);
    emscripten_set_touchend_callback("#canvas", NULL, 0, enable ? touch_event : NULL);
    emscripten_set_touchcancel_callback("#canvas", NULL, 0, enable ? touch_event : NULL);
    emscripten_set_wheel_callback("#canvas", NULL, 0, enable ? wheel_event : NULL);
    emscripten_set_keypress_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, 0, enable ? text_event : NULL);
    clear_input(0, NULL, NULL);
    emscripten_set_blur_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, 0, enable ? clear_input : NULL);
    emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, 0, enable ? key_event : NULL);
    emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, 0, enable ? key_event : NULL);
    emscripten_set_mousemove_callback("#canvas", NULL, 0, enable ? mouse_event : NULL);
    emscripten_set_mousedown_callback("#canvas", NULL, 0, enable ? mouse_event : NULL);
    emscripten_set_mouseup_callback("#canvas", NULL, 0, enable ? mouse_event : NULL);
}

#define GLFW_FN(name) static JboValue web_##name(size_t n, const JboValue *a, void *ctx)
GLFW_FN(glfwGetKey) {
    (void)ctx;
    int key = n == 2 ? (int)jbo_val_to_double(a[1]) : -1;
    return jbo_val_i32(key >= 0 && key < 349 && keys[key]);
}
GLFW_FN(glfwGetMouseButton) {
    (void)ctx;
    int button = n == 2 ? (int)jbo_val_to_double(a[1]) : -1;
    return jbo_val_i32(button >= 0 && button < 8 && buttons[button]);
}
GLFW_FN(glfwGetCursorPos) {
    (void)ctx;
    if (n == 3 && a[1].kind == JBO_VAL_PTR && a[2].kind == JBO_VAL_PTR) {
        ffi_write_f64(a[1].as.ptr, 0, cursor_x);
        ffi_write_f64(a[2].as.ptr, 0, cursor_y);
    }
    return jbo_val_void();
}
GLFW_FN(glfwSetWindowShouldClose) {
    (void)ctx;
    if (n == 2) g_should_close = jbo_val_to_double(a[1]) != 0;
    return jbo_val_void();
}
GLFW_FN(glfwSetWindowTitle) {
    (void)ctx;
    if (n == 2 && a[1].kind == JBO_VAL_STR && a[1].as.str)
        emscripten_set_window_title(a[1].as.str);
    return jbo_val_void();
}
GLFW_FN(glfwSetWindowSize) {
    (void)ctx;
    if (n == 3) {
        int w = jbo_val_to_double(a[1]), h = jbo_val_to_double(a[2]);
        if (w > 0 && h > 0 && emscripten_set_canvas_element_size("#canvas", w, h) == EMSCRIPTEN_RESULT_SUCCESS) {
            g_canvas_w = w;
            g_canvas_h = h;
            g_canvas_resized = 1;
        }
    }
    return jbo_val_void();
}
GLFW_FN(glfwGetTime) {
    (void)n; (void)a; (void)ctx;
    return jbo_val_f64((emscripten_get_now() - time_origin) / 1000.0);
}
#undef GLFW_FN

static JboValue web_glfw_init(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
    time_origin = emscripten_get_now();
    g_should_close = 0;
    return jbo_val_i32(1);
}

static JboValue web_glfw_terminate(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
    if (g_gl_ctx > 0) {
        input_callbacks(0);
        emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, 0, NULL);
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
    input_callbacks(1);
    return jbo_val_c_ptr(&g_window_sentinel);
}

static JboValue web_glfw_destroy_window(size_t nargs, const JboValue *args, void *ctx) {
    (void)nargs; (void)args; (void)ctx;
    if (g_gl_ctx > 0) {
        input_callbacks(0);
        emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, 0, NULL);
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

void ffi_web_register_gl(FfiContext *ctx);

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
    ffi_register_static_func(ctx, "glfw", "glfwGetKey", web_glfwGetKey, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwGetMouseButton", web_glfwGetMouseButton, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwGetCursorPos", web_glfwGetCursorPos, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwSetWindowShouldClose", web_glfwSetWindowShouldClose, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwSetWindowTitle", web_glfwSetWindowTitle, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwSetWindowSize", web_glfwSetWindowSize, NULL);
    ffi_register_static_func(ctx, "glfw", "glfwGetTime", web_glfwGetTime, NULL);
    ffi_web_register_gl(ctx);
    ffi_web_register_host(ctx);
}

#else
/* Non-Emscripten builds compile this unit as an empty translation unit. */
typedef int jbocc_ffi_web_glfw_unused;
#endif /* __EMSCRIPTEN__ */
