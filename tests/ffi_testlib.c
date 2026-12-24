#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    int32_t x;
    int32_t y;
} TestPoint;

int32_t test_add_i32(int32_t a, int32_t b) {
    return a + b;
}

double test_mul_f64(double a, double b) {
    return a * b;
}

float test_add_f32(float a, float b) {
    return a + b;
}

size_t test_strlen(const char *s) {
    return s ? strlen(s) : 0;
}

const char *test_greeting(void) {
    return "hello-from-c-ffi";
}

void test_get_size(void *handle, int32_t *w, int32_t *h) {
    (void)handle;
    if (w) *w = 800;
    if (h) *h = 600;
}

void *test_get_opaque(int32_t non_null) {
    static int sentinel = 42;
    return non_null ? (void *)&sentinel : NULL;
}

int32_t test_point_sum(TestPoint p) {
    return p.x + p.y;
}

int32_t test_invoke_cb(int32_t (*cb)(int32_t), int32_t x) {
    return cb ? cb(x) : -1;
}

int32_t test_invoke_ptr_cb(int32_t (*cb)(void *), void *p) {
    return cb ? cb(p) : -1;
}

int32_t test_MixedCase(int32_t x) {
    return x * 3 + 1;
}

int32_t test_check_ptr_same(void *a, void *b) {
    return a == b ? 1 : 0;
}

float test_sum_f32_buf(const float *buf, int32_t count) {
    if (!buf || count <= 0) return 0.0f;
    float sum = 0.0f;
    for (int32_t i = 0; i < count; ++i) sum += buf[i];
    return sum;
}

int32_t test_shader_source(const char *const *src, uint64_t first, uint64_t second) {
    return src && *src && !strcmp(*src, "a\nb") && first == 0 && second == 12;
}

/* Synthetic GLFW setters exercise the CLI event bridge without a display. */
typedef void (*KeyFn)(void *, int, int, int, int);
typedef void (*MouseFn)(void *, int, int, int);
typedef void (*ScrollFn)(void *, double, double);
typedef void (*TextFn)(void *, unsigned);
typedef void (*JoystickFn)(int, int);
static KeyFn key_fn;
static TextFn text_fn;
static ScrollFn scroll_fn;
KeyFn glfwSetKeyCallback(void *w, KeyFn fn) { (void)w; key_fn = fn; return NULL; }
MouseFn glfwSetMouseButtonCallback(void *w, MouseFn fn) { (void)w; (void)fn; return NULL; }
TextFn glfwSetCharCallback(void *w, TextFn fn) { (void)w; text_fn = fn; return NULL; }
ScrollFn glfwSetScrollCallback(void *w, ScrollFn fn) { (void)w; scroll_fn = fn; return NULL; }
JoystickFn glfwSetJoystickCallback(JoystickFn fn) { (void)fn; return NULL; }
void test_events(void *w) {
    if (key_fn) key_fn(w, 65, 30, 2, 0);
    if (text_fn) text_fn(w, 0x03bb);
    if (scroll_fn) scroll_fn(w, 1.5, -2.5);
}
