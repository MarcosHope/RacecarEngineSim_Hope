// Minimal OpenGL 3.3 core loader — declares only the functions this project uses
// and resolves them through glfwGetProcAddress at runtime. This replaces glad/GLEW
// so the build has no code-generation step and no extra dependency.
//
// Do not include system GL headers (<GL/gl.h>) anywhere in this project;
// this header defines the GL types and constants itself.
#pragma once
#include <cstddef>

typedef unsigned int   GLenum;
typedef unsigned int   GLuint;
typedef unsigned int   GLbitfield;
typedef int            GLint;
typedef int            GLsizei;
typedef unsigned char  GLboolean;
typedef float          GLfloat;
typedef char           GLchar;
typedef std::ptrdiff_t GLsizeiptr;

#define GL_FALSE                 0
#define GL_TRUE                  1
#define GL_DEPTH_BUFFER_BIT      0x00000100
#define GL_COLOR_BUFFER_BIT      0x00004000
#define GL_LINES                 0x0001
#define GL_LINE_SMOOTH           0x0B20
#define GL_DEPTH_TEST            0x0B71
#define GL_BLEND                 0x0BE2
#define GL_SRC_ALPHA             0x0302
#define GL_ONE_MINUS_SRC_ALPHA   0x0303
#define GL_FLOAT                 0x1406
#define GL_ARRAY_BUFFER          0x8892
#define GL_STREAM_DRAW           0x88E0
#define GL_MULTISAMPLE           0x809D
#define GL_FRAGMENT_SHADER       0x8B30
#define GL_VERTEX_SHADER         0x8B31
#define GL_COMPILE_STATUS        0x8B81
#define GL_LINK_STATUS           0x8B82

#if defined(_WIN32) && !defined(_WIN64)
#define GLCALL __stdcall
#else
#define GLCALL
#endif

// Function pointers, loaded by glCoreLoad().
extern void (GLCALL *glEnable)(GLenum);
extern void (GLCALL *glDisable)(GLenum);
extern void (GLCALL *glClear)(GLbitfield);
extern void (GLCALL *glClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
extern void (GLCALL *glViewport)(GLint, GLint, GLsizei, GLsizei);
extern void (GLCALL *glLineWidth)(GLfloat);
extern void (GLCALL *glBlendFunc)(GLenum, GLenum);

extern GLuint (GLCALL *glCreateShader)(GLenum);
extern void   (GLCALL *glShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*);
extern void   (GLCALL *glCompileShader)(GLuint);
extern void   (GLCALL *glGetShaderiv)(GLuint, GLenum, GLint*);
extern void   (GLCALL *glGetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
extern void   (GLCALL *glDeleteShader)(GLuint);
extern GLuint (GLCALL *glCreateProgram)(void);
extern void   (GLCALL *glAttachShader)(GLuint, GLuint);
extern void   (GLCALL *glLinkProgram)(GLuint);
extern void   (GLCALL *glGetProgramiv)(GLuint, GLenum, GLint*);
extern void   (GLCALL *glGetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
extern void   (GLCALL *glDeleteProgram)(GLuint);
extern void   (GLCALL *glUseProgram)(GLuint);
extern GLint  (GLCALL *glGetUniformLocation)(GLuint, const GLchar*);
extern void   (GLCALL *glUniformMatrix4fv)(GLint, GLsizei, GLboolean, const GLfloat*);

extern void (GLCALL *glGenVertexArrays)(GLsizei, GLuint*);
extern void (GLCALL *glDeleteVertexArrays)(GLsizei, const GLuint*);
extern void (GLCALL *glBindVertexArray)(GLuint);
extern void (GLCALL *glGenBuffers)(GLsizei, GLuint*);
extern void (GLCALL *glDeleteBuffers)(GLsizei, const GLuint*);
extern void (GLCALL *glBindBuffer)(GLenum, GLuint);
extern void (GLCALL *glBufferData)(GLenum, GLsizeiptr, const void*, GLenum);
extern void (GLCALL *glEnableVertexAttribArray)(GLuint);
extern void (GLCALL *glVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
extern void (GLCALL *glDrawArrays)(GLenum, GLint, GLsizei);

// Loads all pointers above via glfwGetProcAddress. Requires a current GL context.
// Returns false if any function failed to resolve.
bool glCoreLoad();
