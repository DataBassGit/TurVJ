/* gl.c - see gl.h. */
#include "gl.h"

#include <stdio.h>
#include <string.h>

const char *const TV_GL_FULLSCREEN_VS = "#version 300 es\n"
                                        "layout(location=0) in vec2 a_pos;\n"
                                        "out vec2 uv;\n"
                                        "void main(){ uv = a_pos*0.5+0.5; gl_Position = vec4(a_pos,0.0,1.0); }\n";

static GLuint quad_vao;

static GLuint compile(GLenum type, const char *src, char *log, int log_len)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        if (log && log_len > 0) {
            glGetShaderInfoLog(s, log_len, NULL, log);
        }
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint tv_gl_program(const char *vs, const char *fs, char *log, int log_len)
{
    if (log && log_len > 0) {
        log[0] = 0;
    }
    GLuint v = compile(GL_VERTEX_SHADER, vs, log, log_len);
    if (!v) {
        return 0;
    }
    GLuint f = compile(GL_FRAGMENT_SHADER, fs, log, log_len);
    if (!f) {
        glDeleteShader(v);
        return 0;
    }
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        if (log && log_len > 0) {
            glGetProgramInfoLog(p, log_len, NULL, log);
        }
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

void tv_gl_quad_init(void)
{
    static const float verts[] = {-1, -1, 1, -1, -1, 1, 1, 1};
    GLuint vbo;
    glGenVertexArrays(1, &quad_vao);
    glBindVertexArray(quad_vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof verts, verts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, NULL);
    glBindVertexArray(0);
}

void tv_gl_quad_draw(void)
{
    glBindVertexArray(quad_vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

int tv_gl_target_create(tv_gl_target *t, int width, int height)
{
    t->width = width;
    t->height = height;
    glGenTextures(1, &t->tex);
    glBindTexture(GL_TEXTURE_2D, t->tex);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, width, height);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &t->fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->tex, 0);
    int ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!ok) {
        tv_gl_target_destroy(t);
        return -1;
    }
    return 0;
}

void tv_gl_target_destroy(tv_gl_target *t)
{
    if (t->fbo) {
        glDeleteFramebuffers(1, &t->fbo);
    }
    if (t->tex) {
        glDeleteTextures(1, &t->tex);
    }
    memset(t, 0, sizeof *t);
}

int tv_gl_has_extension(const char *name)
{
    GLint n = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &n);
    for (GLint i = 0; i < n; i++) {
        const char *e = (const char *)glGetStringi(GL_EXTENSIONS, (GLuint)i);
        if (e && strcmp(e, name) == 0) {
            return 1;
        }
    }
    return 0;
}
