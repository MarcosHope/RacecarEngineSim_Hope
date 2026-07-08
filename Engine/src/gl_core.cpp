#include "gl_core.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

void (GLCALL *glEnable)(GLenum) = nullptr;
void (GLCALL *glDisable)(GLenum) = nullptr;
void (GLCALL *glClear)(GLbitfield) = nullptr;
void (GLCALL *glClearColor)(GLfloat, GLfloat, GLfloat, GLfloat) = nullptr;
void (GLCALL *glViewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
void (GLCALL *glLineWidth)(GLfloat) = nullptr;
void (GLCALL *glBlendFunc)(GLenum, GLenum) = nullptr;

GLuint (GLCALL *glCreateShader)(GLenum) = nullptr;
void   (GLCALL *glShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*) = nullptr;
void   (GLCALL *glCompileShader)(GLuint) = nullptr;
void   (GLCALL *glGetShaderiv)(GLuint, GLenum, GLint*) = nullptr;
void   (GLCALL *glGetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
void   (GLCALL *glDeleteShader)(GLuint) = nullptr;
GLuint (GLCALL *glCreateProgram)(void) = nullptr;
void   (GLCALL *glAttachShader)(GLuint, GLuint) = nullptr;
void   (GLCALL *glLinkProgram)(GLuint) = nullptr;
void   (GLCALL *glGetProgramiv)(GLuint, GLenum, GLint*) = nullptr;
void   (GLCALL *glGetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*) = nullptr;
void   (GLCALL *glDeleteProgram)(GLuint) = nullptr;
void   (GLCALL *glUseProgram)(GLuint) = nullptr;
GLint  (GLCALL *glGetUniformLocation)(GLuint, const GLchar*) = nullptr;
void   (GLCALL *glUniformMatrix4fv)(GLint, GLsizei, GLboolean, const GLfloat*) = nullptr;

void (GLCALL *glGenVertexArrays)(GLsizei, GLuint*) = nullptr;
void (GLCALL *glDeleteVertexArrays)(GLsizei, const GLuint*) = nullptr;
void (GLCALL *glBindVertexArray)(GLuint) = nullptr;
void (GLCALL *glGenBuffers)(GLsizei, GLuint*) = nullptr;
void (GLCALL *glDeleteBuffers)(GLsizei, const GLuint*) = nullptr;
void (GLCALL *glBindBuffer)(GLenum, GLuint) = nullptr;
void (GLCALL *glBufferData)(GLenum, GLsizeiptr, const void*, GLenum) = nullptr;
void (GLCALL *glEnableVertexAttribArray)(GLuint) = nullptr;
void (GLCALL *glVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = nullptr;
void (GLCALL *glDrawArrays)(GLenum, GLint, GLsizei) = nullptr;

bool glCoreLoad() {
    bool ok = true;
#define LOAD_GL(name) \
    do { \
        name = reinterpret_cast<decltype(name)>( \
            reinterpret_cast<void*>(glfwGetProcAddress(#name))); \
        if (!(name)) ok = false; \
    } while (0)

    LOAD_GL(glEnable);
    LOAD_GL(glDisable);
    LOAD_GL(glClear);
    LOAD_GL(glClearColor);
    LOAD_GL(glViewport);
    LOAD_GL(glLineWidth);
    LOAD_GL(glBlendFunc);

    LOAD_GL(glCreateShader);
    LOAD_GL(glShaderSource);
    LOAD_GL(glCompileShader);
    LOAD_GL(glGetShaderiv);
    LOAD_GL(glGetShaderInfoLog);
    LOAD_GL(glDeleteShader);
    LOAD_GL(glCreateProgram);
    LOAD_GL(glAttachShader);
    LOAD_GL(glLinkProgram);
    LOAD_GL(glGetProgramiv);
    LOAD_GL(glGetProgramInfoLog);
    LOAD_GL(glDeleteProgram);
    LOAD_GL(glUseProgram);
    LOAD_GL(glGetUniformLocation);
    LOAD_GL(glUniformMatrix4fv);

    LOAD_GL(glGenVertexArrays);
    LOAD_GL(glDeleteVertexArrays);
    LOAD_GL(glBindVertexArray);
    LOAD_GL(glGenBuffers);
    LOAD_GL(glDeleteBuffers);
    LOAD_GL(glBindBuffer);
    LOAD_GL(glBufferData);
    LOAD_GL(glEnableVertexAttribArray);
    LOAD_GL(glVertexAttribPointer);
    LOAD_GL(glDrawArrays);

#undef LOAD_GL
    return ok;
}
