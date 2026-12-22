// NOT vitaGL: the few GL names the 2D layer's headers and painter.cpp use, for tests/test_text_batch.py only. The
// functions are implemented by harness.cpp, which records what would be drawn. Never part of a build.
#pragma once

#include <cstddef>
#include <cstdint>

using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLenum = unsigned int;
using GLfloat = float;
using GLboolean = unsigned char;

enum : GLenum {
    GL_FALSE = 0,
    GL_ARRAY_BUFFER = 1,
    GL_FLOAT,
    GL_TRIANGLES,
    GL_TRIANGLE_STRIP,
    GL_TEXTURE_2D,
    GL_DEPTH_TEST,
    GL_CULL_FACE,
    GL_BLEND,
    GL_SRC_ALPHA,
    GL_ONE_MINUS_SRC_ALPHA,
    GL_SCISSOR_TEST,
    GL_COLOR_BUFFER_BIT,
    GL_TEXTURE0 = 100,
};

void glUseProgram(GLuint program);
void glUniform1i(GLint location, GLint a);
void glUniform1f(GLint location, GLfloat a);
void glUniform2f(GLint location, GLfloat a, GLfloat b);
void glUniform4f(GLint location, GLfloat a, GLfloat b, GLfloat c, GLfloat d);
void glActiveTexture(GLenum unit);
void glBindTexture(GLenum target, GLuint texture);
void glBindBuffer(GLenum target, GLuint buffer);
void glVertexAttribPointer(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride,
                           const void *pointer);
void glEnableVertexAttribArray(GLuint index);
void glDisableVertexAttribArray(GLuint index);
void glDrawArrays(GLenum mode, GLint first, GLsizei count);
void glEnable(GLenum cap);
void glDisable(GLenum cap);
void glBlendFunc(GLenum source, GLenum destination);
void glClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void glClear(GLenum mask);
