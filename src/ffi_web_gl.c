#ifdef __EMSCRIPTEN__
#include "ffi_runtime.h"
#include <GLES2/gl2.h>

/* Static calls receive the interpreter's original values (typically doubles).
 * Check arity independently of the signature declared by the script. */
#define NUM(i) jbo_val_to_double(args[i])
#define PTR(i) (args[i].kind == JBO_VAL_PTR ? args[i].as.ptr : NULL)
#define STR(i) (args[i].kind == JBO_VAL_STR ? args[i].as.str : NULL)
#define OFFSET(i) ((const void *)(uintptr_t)NUM(i))
#define GL_CALL(name, count, result) \
    static JboValue web_##name(size_t n, const JboValue *args, void *ctx) { \
        (void)ctx; (void)args; \
        if (n != count) return jbo_val_void(); \
        return result; \
    }
#define GL_VOID(name, count, ...) GL_CALL(name, count, (name(__VA_ARGS__), jbo_val_void()))

GL_CALL(glGetError, 0, jbo_val_u32(glGetError()))
GL_CALL(glGetString, 1, jbo_val_str((const char *)glGetString(NUM(0))))
GL_VOID(glViewport, 4, NUM(0), NUM(1), NUM(2), NUM(3))
GL_VOID(glScissor, 4, NUM(0), NUM(1), NUM(2), NUM(3))
GL_VOID(glClearColor, 4, NUM(0), NUM(1), NUM(2), NUM(3))
GL_VOID(glClear, 1, NUM(0))
GL_VOID(glEnable, 1, NUM(0))
GL_VOID(glDisable, 1, NUM(0))
GL_VOID(glCullFace, 1, NUM(0))
GL_VOID(glDepthFunc, 1, NUM(0))
GL_VOID(glDepthMask, 1, NUM(0))
GL_VOID(glBlendFunc, 2, NUM(0), NUM(1))
GL_VOID(glGenBuffers, 2, NUM(0), PTR(1))
GL_VOID(glDeleteBuffers, 2, NUM(0), PTR(1))
GL_VOID(glBindBuffer, 2, NUM(0), NUM(1))
GL_VOID(glBufferData, 4, NUM(0), NUM(1), PTR(2), NUM(3))
GL_VOID(glBufferSubData, 4, NUM(0), NUM(1), NUM(2), PTR(3))
GL_CALL(glCreateShader, 1, jbo_val_u32(glCreateShader(NUM(0))))
GL_VOID(glDeleteShader, 1, NUM(0))
GL_VOID(glShaderSource, 4, NUM(0), NUM(1), PTR(2), PTR(3))
GL_VOID(glCompileShader, 1, NUM(0))
GL_VOID(glGetShaderiv, 3, NUM(0), NUM(1), PTR(2))
GL_CALL(glCreateProgram, 0, jbo_val_u32(glCreateProgram()))
GL_VOID(glDeleteProgram, 1, NUM(0))
GL_VOID(glAttachShader, 2, NUM(0), NUM(1))
GL_VOID(glLinkProgram, 1, NUM(0))
GL_VOID(glUseProgram, 1, NUM(0))
GL_VOID(glGetProgramiv, 3, NUM(0), NUM(1), PTR(2))
GL_CALL(glGetAttribLocation, 2, jbo_val_i32(glGetAttribLocation(NUM(0), STR(1))))
GL_VOID(glEnableVertexAttribArray, 1, NUM(0))
GL_VOID(glDisableVertexAttribArray, 1, NUM(0))
GL_VOID(glVertexAttribPointer, 6, NUM(0), NUM(1), NUM(2), NUM(3), NUM(4), OFFSET(5))
GL_CALL(glGetUniformLocation, 2, jbo_val_i32(glGetUniformLocation(NUM(0), STR(1))))
GL_VOID(glUniform1i, 2, NUM(0), NUM(1))
GL_VOID(glUniform1f, 2, NUM(0), NUM(1))
GL_VOID(glUniform2f, 3, NUM(0), NUM(1), NUM(2))
GL_VOID(glUniform3f, 4, NUM(0), NUM(1), NUM(2), NUM(3))
GL_VOID(glUniform4f, 5, NUM(0), NUM(1), NUM(2), NUM(3), NUM(4))
GL_VOID(glUniformMatrix4fv, 4, NUM(0), NUM(1), NUM(2), PTR(3))
GL_VOID(glDrawArrays, 3, NUM(0), NUM(1), NUM(2))
GL_VOID(glDrawElements, 4, NUM(0), NUM(1), NUM(2), OFFSET(3))
GL_VOID(glGetShaderInfoLog, 4, NUM(0), NUM(1), PTR(2), PTR(3))
GL_VOID(glGetProgramInfoLog, 4, NUM(0), NUM(1), PTR(2), PTR(3))

GL_VOID(glActiveTexture, 1, NUM(0))
GL_VOID(glGenTextures, 2, NUM(0), PTR(1))
GL_VOID(glBindTexture, 2, NUM(0), NUM(1))
GL_VOID(glDeleteTextures, 2, NUM(0), PTR(1))
GL_VOID(glTexImage2D, 9, NUM(0), NUM(1), NUM(2), NUM(3), NUM(4), NUM(5), NUM(6), NUM(7), PTR(8))
GL_VOID(glTexSubImage2D, 9, NUM(0), NUM(1), NUM(2), NUM(3), NUM(4), NUM(5), NUM(6), NUM(7), PTR(8))
GL_VOID(glTexParameteri, 3, NUM(0), NUM(1), NUM(2))
GL_VOID(glTexParameterf, 3, NUM(0), NUM(1), NUM(2))
GL_VOID(glGenerateMipmap, 1, NUM(0))
GL_VOID(glPixelStorei, 2, NUM(0), NUM(1))
GL_VOID(glReadPixels, 7, NUM(0), NUM(1), NUM(2), NUM(3), NUM(4), NUM(5), PTR(6))
GL_VOID(glGenFramebuffers, 2, NUM(0), PTR(1))
GL_VOID(glDeleteFramebuffers, 2, NUM(0), PTR(1))
GL_VOID(glBindFramebuffer, 2, NUM(0), NUM(1))
GL_VOID(glFramebufferTexture2D, 5, NUM(0), NUM(1), NUM(2), NUM(3), NUM(4))
GL_VOID(glGenRenderbuffers, 2, NUM(0), PTR(1))
GL_VOID(glDeleteRenderbuffers, 2, NUM(0), PTR(1))
GL_VOID(glBindRenderbuffer, 2, NUM(0), NUM(1))
GL_VOID(glRenderbufferStorage, 4, NUM(0), NUM(1), NUM(2), NUM(3))
GL_VOID(glFramebufferRenderbuffer, 4, NUM(0), NUM(1), NUM(2), NUM(3))
GL_VOID(glGetIntegerv, 2, NUM(0), PTR(1))
GL_VOID(glBlendEquation, 1, NUM(0))
GL_VOID(glBlendFuncSeparate, 4, NUM(0), NUM(1), NUM(2), NUM(3))
GL_VOID(glBlendEquationSeparate, 2, NUM(0), NUM(1))
GL_VOID(glColorMask, 4, NUM(0), NUM(1), NUM(2), NUM(3))
GL_VOID(glFrontFace, 1, NUM(0))
GL_VOID(glLineWidth, 1, NUM(0))
GL_VOID(glPolygonOffset, 2, NUM(0), NUM(1))
GL_VOID(glStencilFunc, 3, NUM(0), NUM(1), NUM(2))
GL_VOID(glStencilOp, 3, NUM(0), NUM(1), NUM(2))
GL_VOID(glStencilMask, 1, NUM(0))
GL_VOID(glClearStencil, 1, NUM(0))
GL_VOID(glUniformMatrix3fv, 4, NUM(0), NUM(1), NUM(2), PTR(3))
GL_VOID(glUniformMatrix2fv, 4, NUM(0), NUM(1), NUM(2), PTR(3))
GL_VOID(glBindAttribLocation, 3, NUM(0), NUM(1), STR(2))
GL_VOID(glFlush, 0)
GL_VOID(glFinish, 0)
GL_CALL(glCheckFramebufferStatus, 1, jbo_val_u32(glCheckFramebufferStatus(NUM(0))))

void ffi_web_register_gl(FfiContext *ctx) {
    const char *aliases[] = {"gl", "gles2"};
    for (size_t i = 0; i < sizeof aliases / sizeof aliases[0]; ++i) {
        ffi_register_static_lib(ctx, aliases[i]);
#define REGISTER(name) ffi_register_static_func(ctx, aliases[i], #name, web_##name, NULL)
        REGISTER(glGetError);
        REGISTER(glGetString);
        REGISTER(glViewport);
        REGISTER(glScissor);
        REGISTER(glClearColor);
        REGISTER(glClear);
        REGISTER(glEnable);
        REGISTER(glDisable);
        REGISTER(glCullFace);
        REGISTER(glDepthFunc);
        REGISTER(glDepthMask);
        REGISTER(glBlendFunc);
        REGISTER(glGenBuffers);
        REGISTER(glDeleteBuffers);
        REGISTER(glBindBuffer);
        REGISTER(glBufferData);
        REGISTER(glBufferSubData);
        REGISTER(glCreateShader);
        REGISTER(glDeleteShader);
        REGISTER(glShaderSource);
        REGISTER(glCompileShader);
        REGISTER(glGetShaderiv);
        REGISTER(glCreateProgram);
        REGISTER(glDeleteProgram);
        REGISTER(glAttachShader);
        REGISTER(glLinkProgram);
        REGISTER(glUseProgram);
        REGISTER(glGetProgramiv);
        REGISTER(glGetAttribLocation);
        REGISTER(glEnableVertexAttribArray);
        REGISTER(glDisableVertexAttribArray);
        REGISTER(glVertexAttribPointer);
        REGISTER(glGetUniformLocation);
        REGISTER(glUniform1i);
        REGISTER(glUniform1f);
        REGISTER(glUniform2f);
        REGISTER(glUniform3f);
        REGISTER(glUniform4f);
        REGISTER(glUniformMatrix4fv);
        REGISTER(glDrawArrays);
        REGISTER(glDrawElements);
        REGISTER(glGetShaderInfoLog);
        REGISTER(glGetProgramInfoLog);
        REGISTER(glActiveTexture);
        REGISTER(glGenTextures);
        REGISTER(glBindTexture);
        REGISTER(glDeleteTextures);
        REGISTER(glTexImage2D);
        REGISTER(glTexSubImage2D);
        REGISTER(glTexParameteri);
        REGISTER(glTexParameterf);
        REGISTER(glGenerateMipmap);
        REGISTER(glPixelStorei);
        REGISTER(glReadPixels);
        REGISTER(glGenFramebuffers);
        REGISTER(glDeleteFramebuffers);
        REGISTER(glBindFramebuffer);
        REGISTER(glFramebufferTexture2D);
        REGISTER(glGenRenderbuffers);
        REGISTER(glDeleteRenderbuffers);
        REGISTER(glBindRenderbuffer);
        REGISTER(glRenderbufferStorage);
        REGISTER(glFramebufferRenderbuffer);
        REGISTER(glGetIntegerv);
        REGISTER(glBlendEquation);
        REGISTER(glBlendFuncSeparate);
        REGISTER(glBlendEquationSeparate);
        REGISTER(glColorMask);
        REGISTER(glFrontFace);
        REGISTER(glLineWidth);
        REGISTER(glPolygonOffset);
        REGISTER(glStencilFunc);
        REGISTER(glStencilOp);
        REGISTER(glStencilMask);
        REGISTER(glClearStencil);
        REGISTER(glUniformMatrix3fv);
        REGISTER(glUniformMatrix2fv);
        REGISTER(glBindAttribLocation);
        REGISTER(glFlush);
        REGISTER(glFinish);
        REGISTER(glCheckFramebufferStatus);
#undef REGISTER
    }
}
#endif
