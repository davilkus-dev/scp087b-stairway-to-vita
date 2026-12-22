#pragma once
// host stub: buffers are never drawn
typedef unsigned GLuint;
typedef int GLint;
typedef unsigned GLenum;
typedef int GLsizei;
typedef long GLsizeiptr;
typedef unsigned char GLboolean;
typedef float GLfloat;
#define GL_ARRAY_BUFFER 1
#define GL_ELEMENT_ARRAY_BUFFER 2
#define GL_STATIC_DRAW 3
#define GL_FLOAT 4
#define GL_FALSE 0
#define GL_TRUE 1
#define GL_UNSIGNED_BYTE 5
#define GL_UNSIGNED_SHORT 6
#define GL_TRIANGLES 7
inline void glGenBuffers(int n, GLuint *b) {
    static GLuint k = 1;
    for (int i = 0; i < n; ++i)
        b[i] = k++;
}
inline void glDeleteBuffers(int, const GLuint *) {}
inline void glBindBuffer(GLenum, GLuint) {}
inline void glBufferData(GLenum, GLsizeiptr, const void *, GLenum) {}
inline void glVertexAttribPointer(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *) {}
inline void glEnableVertexAttribArray(GLuint) {}
inline void glDisableVertexAttribArray(GLuint) {}
inline void glDrawElements(GLenum, GLsizei, GLenum, const void *) {}
