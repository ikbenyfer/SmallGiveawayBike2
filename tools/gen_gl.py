"""Maakt src/platform/gl_funcs.h: de lijst OpenGL-functies die de engine zelf laadt.

Elke functie wordt een pointer sgb_<naam> plus een #define <naam> sgb_<naam>, zodat de code
gewoon glClear(...) kan schrijven. Laden gebeurt in gl.c via SDL_GL_GetProcAddress.
Uitvoer wordt gecommit; opnieuw maken: python tools/gen_gl.py
"""
import os

FUNCS = """
void glClear(GLbitfield mask)
void glClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
void glClearDepth(GLdouble d)
void glViewport(GLint x, GLint y, GLsizei w, GLsizei h)
void glScissor(GLint x, GLint y, GLsizei w, GLsizei h)
void glEnable(GLenum cap)
void glDisable(GLenum cap)
void glBlendFunc(GLenum s, GLenum d)
void glBlendEquation(GLenum mode)
void glDepthFunc(GLenum f)
void glDepthMask(GLboolean f)
void glCullFace(GLenum mode)
void glFrontFace(GLenum mode)
void glColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a)
void glPolygonOffset(GLfloat factor, GLfloat units)
const GLubyte* glGetString(GLenum name)
const GLubyte* glGetStringi(GLenum name, GLuint index)
void glGetIntegerv(GLenum pname, GLint *data)
GLenum glGetError(void)
void glFinish(void)
void glFlush(void)
void glPixelStorei(GLenum pname, GLint param)
void glReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void *pixels)
void glReadBuffer(GLenum src)
void glDrawBuffer(GLenum buf)
void glDrawBuffers(GLsizei n, const GLenum *bufs)
void glGenTextures(GLsizei n, GLuint *t)
void glDeleteTextures(GLsizei n, const GLuint *t)
void glBindTexture(GLenum target, GLuint t)
void glActiveTexture(GLenum unit)
void glTexImage2D(GLenum target, GLint level, GLint ifmt, GLsizei w, GLsizei h, GLint border, GLenum fmt, GLenum type, const void *px)
void glTexSubImage2D(GLenum target, GLint level, GLint x, GLint y, GLsizei w, GLsizei h, GLenum fmt, GLenum type, const void *px)
void glUniform4iv(GLint loc, GLsizei n, const GLint *v)
void glTexSubImage3D(GLenum target, GLint level, GLint x, GLint y, GLint z, GLsizei w, GLsizei h, GLsizei d, GLenum fmt, GLenum type, const void *px)
void glTexImage3D(GLenum target, GLint level, GLint ifmt, GLsizei w, GLsizei h, GLsizei d, GLint border, GLenum fmt, GLenum type, const void *px)
void glTexParameteri(GLenum target, GLenum pname, GLint param)
void glTexParameterf(GLenum target, GLenum pname, GLfloat param)
void glTexParameterfv(GLenum target, GLenum pname, const GLfloat *params)
void glGenerateMipmap(GLenum target)
void glGenSamplers(GLsizei n, GLuint *s)
void glBindSampler(GLuint unit, GLuint s)
void glSamplerParameteri(GLuint s, GLenum pname, GLint param)
void glGenBuffers(GLsizei n, GLuint *b)
void glDeleteBuffers(GLsizei n, const GLuint *b)
void glBindBuffer(GLenum target, GLuint b)
void glBufferData(GLenum target, GLsizeiptr size, const void *data, GLenum usage)
void glBufferSubData(GLenum target, GLintptr off, GLsizeiptr size, const void *data)
void glGenVertexArrays(GLsizei n, GLuint *a)
void glDeleteVertexArrays(GLsizei n, const GLuint *a)
void glBindVertexArray(GLuint a)
void glVertexAttribPointer(GLuint i, GLint size, GLenum type, GLboolean norm, GLsizei stride, const void *ptr)
void glEnableVertexAttribArray(GLuint i)
void glVertexAttribDivisor(GLuint i, GLuint divisor)
void glDrawArrays(GLenum mode, GLint first, GLsizei count)
void glDrawElements(GLenum mode, GLsizei count, GLenum type, const void *idx)
void glDrawArraysInstanced(GLenum mode, GLint first, GLsizei count, GLsizei inst)
void glDrawElementsInstanced(GLenum mode, GLsizei count, GLenum type, const void *idx, GLsizei inst)
GLuint glCreateShader(GLenum type)
void glDeleteShader(GLuint s)
void glShaderSource(GLuint s, GLsizei n, const GLchar *const *str, const GLint *len)
void glCompileShader(GLuint s)
void glGetShaderiv(GLuint s, GLenum pname, GLint *p)
void glGetShaderInfoLog(GLuint s, GLsizei max, GLsizei *len, GLchar *log)
GLuint glCreateProgram(void)
void glDeleteProgram(GLuint p)
void glAttachShader(GLuint p, GLuint s)
void glBindAttribLocation(GLuint p, GLuint i, const GLchar *name)
void glBindFragDataLocation(GLuint p, GLuint color, const GLchar *name)
void glLinkProgram(GLuint p)
void glGetProgramiv(GLuint p, GLenum pname, GLint *v)
void glGetProgramInfoLog(GLuint p, GLsizei max, GLsizei *len, GLchar *log)
void glUseProgram(GLuint p)
GLint glGetUniformLocation(GLuint p, const GLchar *name)
void glUniform1i(GLint loc, GLint v)
void glUniform1f(GLint loc, GLfloat v)
void glUniform2f(GLint loc, GLfloat a, GLfloat b)
void glUniform3f(GLint loc, GLfloat a, GLfloat b, GLfloat c)
void glUniform4f(GLint loc, GLfloat a, GLfloat b, GLfloat c, GLfloat d)
void glUniform1fv(GLint loc, GLsizei n, const GLfloat *v)
void glUniform2fv(GLint loc, GLsizei n, const GLfloat *v)
void glUniform3fv(GLint loc, GLsizei n, const GLfloat *v)
void glUniform4fv(GLint loc, GLsizei n, const GLfloat *v)
void glUniformMatrix4fv(GLint loc, GLsizei n, GLboolean transpose, const GLfloat *v)
void glGenFramebuffers(GLsizei n, GLuint *f)
void glDeleteFramebuffers(GLsizei n, const GLuint *f)
void glBindFramebuffer(GLenum target, GLuint f)
void glFramebufferTexture2D(GLenum target, GLenum att, GLenum textarget, GLuint t, GLint level)
void glFramebufferTextureLayer(GLenum target, GLenum att, GLuint t, GLint level, GLint layer)
GLenum glCheckFramebufferStatus(GLenum target)
void glBlitFramebuffer(GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1, GLbitfield mask, GLenum filter)
"""


def parse(line):
    head, args = line.split('(', 1)
    args = '(' + args
    parts = head.split()
    name = parts[-1]
    ret = ' '.join(parts[:-1])
    if ret.endswith('*'):
        pass
    if name.startswith('*'):
        ret += '*'
        name = name[1:]
    return ret, name, args


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, '..', 'src', 'platform', 'gl_funcs.h')
    rows = [parse(l.strip()) for l in FUNCS.strip().splitlines() if l.strip()]
    with open(out, 'w', newline='\n') as f:
        f.write('/* GEGENEREERD door tools/gen_gl.py - niet met de hand aanpassen. */\n')
        f.write('#ifndef SGB_GL_FUNCS_H\n#define SGB_GL_FUNCS_H\n\n')
        for ret, name, args in rows:
            f.write('typedef %s (APIENTRY *SGBPFN_%s)%s;\n' % (ret, name, args))
        f.write('\n')
        for ret, name, args in rows:
            f.write('extern SGBPFN_%s sgb_%s;\n' % (name, name))
        f.write('\n#ifndef SGB_GL_NO_DEFINES\n')
        for ret, name, args in rows:
            f.write('#define %s sgb_%s\n' % (name, name))
        f.write('#endif\n\n#define SGB_GL_LIST(X) \\\n')
        f.write(' \\\n'.join('    X(%s)' % name for _, name, _ in rows))
        f.write('\n\n#endif\n')
    print('geschreven:', os.path.normpath(out), len(rows), 'functies')


if __name__ == '__main__':
    main()
