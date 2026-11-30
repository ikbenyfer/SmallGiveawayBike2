/* GEGENEREERD door tools/gen_gl.py - niet met de hand aanpassen. */
#ifndef SGB_GL_FUNCS_H
#define SGB_GL_FUNCS_H

typedef void (APIENTRY *SGBPFN_glClear)(GLbitfield mask);
typedef void (APIENTRY *SGBPFN_glClearColor)(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
typedef void (APIENTRY *SGBPFN_glClearDepth)(GLdouble d);
typedef void (APIENTRY *SGBPFN_glViewport)(GLint x, GLint y, GLsizei w, GLsizei h);
typedef void (APIENTRY *SGBPFN_glScissor)(GLint x, GLint y, GLsizei w, GLsizei h);
typedef void (APIENTRY *SGBPFN_glEnable)(GLenum cap);
typedef void (APIENTRY *SGBPFN_glDisable)(GLenum cap);
typedef void (APIENTRY *SGBPFN_glBlendFunc)(GLenum s, GLenum d);
typedef void (APIENTRY *SGBPFN_glBlendEquation)(GLenum mode);
typedef void (APIENTRY *SGBPFN_glDepthFunc)(GLenum f);
typedef void (APIENTRY *SGBPFN_glDepthMask)(GLboolean f);
typedef void (APIENTRY *SGBPFN_glCullFace)(GLenum mode);
typedef void (APIENTRY *SGBPFN_glFrontFace)(GLenum mode);
typedef void (APIENTRY *SGBPFN_glColorMask)(GLboolean r, GLboolean g, GLboolean b, GLboolean a);
typedef void (APIENTRY *SGBPFN_glPolygonOffset)(GLfloat factor, GLfloat units);
typedef const GLubyte* (APIENTRY *SGBPFN_glGetString)(GLenum name);
typedef const GLubyte* (APIENTRY *SGBPFN_glGetStringi)(GLenum name, GLuint index);
typedef void (APIENTRY *SGBPFN_glGetIntegerv)(GLenum pname, GLint *data);
typedef GLenum (APIENTRY *SGBPFN_glGetError)(void);
typedef void (APIENTRY *SGBPFN_glFinish)(void);
typedef void (APIENTRY *SGBPFN_glFlush)(void);
typedef void (APIENTRY *SGBPFN_glPixelStorei)(GLenum pname, GLint param);
typedef void (APIENTRY *SGBPFN_glReadPixels)(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void *pixels);
typedef void (APIENTRY *SGBPFN_glReadBuffer)(GLenum src);
typedef void (APIENTRY *SGBPFN_glDrawBuffer)(GLenum buf);
typedef void (APIENTRY *SGBPFN_glDrawBuffers)(GLsizei n, const GLenum *bufs);
typedef void (APIENTRY *SGBPFN_glGenTextures)(GLsizei n, GLuint *t);
typedef void (APIENTRY *SGBPFN_glDeleteTextures)(GLsizei n, const GLuint *t);
typedef void (APIENTRY *SGBPFN_glBindTexture)(GLenum target, GLuint t);
typedef void (APIENTRY *SGBPFN_glActiveTexture)(GLenum unit);
typedef void (APIENTRY *SGBPFN_glTexImage2D)(GLenum target, GLint level, GLint ifmt, GLsizei w, GLsizei h, GLint border, GLenum fmt, GLenum type, const void *px);
typedef void (APIENTRY *SGBPFN_glTexSubImage2D)(GLenum target, GLint level, GLint x, GLint y, GLsizei w, GLsizei h, GLenum fmt, GLenum type, const void *px);
typedef void (APIENTRY *SGBPFN_glUniform4iv)(GLint loc, GLsizei n, const GLint *v);
typedef void (APIENTRY *SGBPFN_glTexSubImage3D)(GLenum target, GLint level, GLint x, GLint y, GLint z, GLsizei w, GLsizei h, GLsizei d, GLenum fmt, GLenum type, const void *px);
typedef void (APIENTRY *SGBPFN_glTexImage3D)(GLenum target, GLint level, GLint ifmt, GLsizei w, GLsizei h, GLsizei d, GLint border, GLenum fmt, GLenum type, const void *px);
typedef void (APIENTRY *SGBPFN_glTexParameteri)(GLenum target, GLenum pname, GLint param);
typedef void (APIENTRY *SGBPFN_glTexParameterf)(GLenum target, GLenum pname, GLfloat param);
typedef void (APIENTRY *SGBPFN_glTexParameterfv)(GLenum target, GLenum pname, const GLfloat *params);
typedef void (APIENTRY *SGBPFN_glGenerateMipmap)(GLenum target);
typedef void (APIENTRY *SGBPFN_glGenSamplers)(GLsizei n, GLuint *s);
typedef void (APIENTRY *SGBPFN_glBindSampler)(GLuint unit, GLuint s);
typedef void (APIENTRY *SGBPFN_glSamplerParameteri)(GLuint s, GLenum pname, GLint param);
typedef void (APIENTRY *SGBPFN_glGenBuffers)(GLsizei n, GLuint *b);
typedef void (APIENTRY *SGBPFN_glDeleteBuffers)(GLsizei n, const GLuint *b);
typedef void (APIENTRY *SGBPFN_glBindBuffer)(GLenum target, GLuint b);
typedef void (APIENTRY *SGBPFN_glBufferData)(GLenum target, GLsizeiptr size, const void *data, GLenum usage);
typedef void (APIENTRY *SGBPFN_glBufferSubData)(GLenum target, GLintptr off, GLsizeiptr size, const void *data);
typedef void (APIENTRY *SGBPFN_glGenVertexArrays)(GLsizei n, GLuint *a);
typedef void (APIENTRY *SGBPFN_glDeleteVertexArrays)(GLsizei n, const GLuint *a);
typedef void (APIENTRY *SGBPFN_glBindVertexArray)(GLuint a);
typedef void (APIENTRY *SGBPFN_glVertexAttribPointer)(GLuint i, GLint size, GLenum type, GLboolean norm, GLsizei stride, const void *ptr);
typedef void (APIENTRY *SGBPFN_glEnableVertexAttribArray)(GLuint i);
typedef void (APIENTRY *SGBPFN_glVertexAttribDivisor)(GLuint i, GLuint divisor);
typedef void (APIENTRY *SGBPFN_glDrawArrays)(GLenum mode, GLint first, GLsizei count);
typedef void (APIENTRY *SGBPFN_glDrawElements)(GLenum mode, GLsizei count, GLenum type, const void *idx);
typedef void (APIENTRY *SGBPFN_glDrawArraysInstanced)(GLenum mode, GLint first, GLsizei count, GLsizei inst);
typedef void (APIENTRY *SGBPFN_glDrawElementsInstanced)(GLenum mode, GLsizei count, GLenum type, const void *idx, GLsizei inst);
typedef GLuint (APIENTRY *SGBPFN_glCreateShader)(GLenum type);
typedef void (APIENTRY *SGBPFN_glDeleteShader)(GLuint s);
typedef void (APIENTRY *SGBPFN_glShaderSource)(GLuint s, GLsizei n, const GLchar *const *str, const GLint *len);
typedef void (APIENTRY *SGBPFN_glCompileShader)(GLuint s);
typedef void (APIENTRY *SGBPFN_glGetShaderiv)(GLuint s, GLenum pname, GLint *p);
typedef void (APIENTRY *SGBPFN_glGetShaderInfoLog)(GLuint s, GLsizei max, GLsizei *len, GLchar *log);
typedef GLuint (APIENTRY *SGBPFN_glCreateProgram)(void);
typedef void (APIENTRY *SGBPFN_glDeleteProgram)(GLuint p);
typedef void (APIENTRY *SGBPFN_glAttachShader)(GLuint p, GLuint s);
typedef void (APIENTRY *SGBPFN_glBindAttribLocation)(GLuint p, GLuint i, const GLchar *name);
typedef void (APIENTRY *SGBPFN_glBindFragDataLocation)(GLuint p, GLuint color, const GLchar *name);
typedef void (APIENTRY *SGBPFN_glLinkProgram)(GLuint p);
typedef void (APIENTRY *SGBPFN_glGetProgramiv)(GLuint p, GLenum pname, GLint *v);
typedef void (APIENTRY *SGBPFN_glGetProgramInfoLog)(GLuint p, GLsizei max, GLsizei *len, GLchar *log);
typedef void (APIENTRY *SGBPFN_glUseProgram)(GLuint p);
typedef GLint (APIENTRY *SGBPFN_glGetUniformLocation)(GLuint p, const GLchar *name);
typedef void (APIENTRY *SGBPFN_glUniform1i)(GLint loc, GLint v);
typedef void (APIENTRY *SGBPFN_glUniform1f)(GLint loc, GLfloat v);
typedef void (APIENTRY *SGBPFN_glUniform2f)(GLint loc, GLfloat a, GLfloat b);
typedef void (APIENTRY *SGBPFN_glUniform3f)(GLint loc, GLfloat a, GLfloat b, GLfloat c);
typedef void (APIENTRY *SGBPFN_glUniform4f)(GLint loc, GLfloat a, GLfloat b, GLfloat c, GLfloat d);
typedef void (APIENTRY *SGBPFN_glUniform1fv)(GLint loc, GLsizei n, const GLfloat *v);
typedef void (APIENTRY *SGBPFN_glUniform2fv)(GLint loc, GLsizei n, const GLfloat *v);
typedef void (APIENTRY *SGBPFN_glUniform3fv)(GLint loc, GLsizei n, const GLfloat *v);
typedef void (APIENTRY *SGBPFN_glUniform4fv)(GLint loc, GLsizei n, const GLfloat *v);
typedef void (APIENTRY *SGBPFN_glUniformMatrix4fv)(GLint loc, GLsizei n, GLboolean transpose, const GLfloat *v);
typedef void (APIENTRY *SGBPFN_glGenFramebuffers)(GLsizei n, GLuint *f);
typedef void (APIENTRY *SGBPFN_glDeleteFramebuffers)(GLsizei n, const GLuint *f);
typedef void (APIENTRY *SGBPFN_glBindFramebuffer)(GLenum target, GLuint f);
typedef void (APIENTRY *SGBPFN_glFramebufferTexture2D)(GLenum target, GLenum att, GLenum textarget, GLuint t, GLint level);
typedef void (APIENTRY *SGBPFN_glFramebufferTextureLayer)(GLenum target, GLenum att, GLuint t, GLint level, GLint layer);
typedef GLenum (APIENTRY *SGBPFN_glCheckFramebufferStatus)(GLenum target);
typedef void (APIENTRY *SGBPFN_glBlitFramebuffer)(GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1, GLbitfield mask, GLenum filter);

extern SGBPFN_glClear sgb_glClear;
extern SGBPFN_glClearColor sgb_glClearColor;
extern SGBPFN_glClearDepth sgb_glClearDepth;
extern SGBPFN_glViewport sgb_glViewport;
extern SGBPFN_glScissor sgb_glScissor;
extern SGBPFN_glEnable sgb_glEnable;
extern SGBPFN_glDisable sgb_glDisable;
extern SGBPFN_glBlendFunc sgb_glBlendFunc;
extern SGBPFN_glBlendEquation sgb_glBlendEquation;
extern SGBPFN_glDepthFunc sgb_glDepthFunc;
extern SGBPFN_glDepthMask sgb_glDepthMask;
extern SGBPFN_glCullFace sgb_glCullFace;
extern SGBPFN_glFrontFace sgb_glFrontFace;
extern SGBPFN_glColorMask sgb_glColorMask;
extern SGBPFN_glPolygonOffset sgb_glPolygonOffset;
extern SGBPFN_glGetString sgb_glGetString;
extern SGBPFN_glGetStringi sgb_glGetStringi;
extern SGBPFN_glGetIntegerv sgb_glGetIntegerv;
extern SGBPFN_glGetError sgb_glGetError;
extern SGBPFN_glFinish sgb_glFinish;
extern SGBPFN_glFlush sgb_glFlush;
extern SGBPFN_glPixelStorei sgb_glPixelStorei;
extern SGBPFN_glReadPixels sgb_glReadPixels;
extern SGBPFN_glReadBuffer sgb_glReadBuffer;
extern SGBPFN_glDrawBuffer sgb_glDrawBuffer;
extern SGBPFN_glDrawBuffers sgb_glDrawBuffers;
extern SGBPFN_glGenTextures sgb_glGenTextures;
extern SGBPFN_glDeleteTextures sgb_glDeleteTextures;
extern SGBPFN_glBindTexture sgb_glBindTexture;
extern SGBPFN_glActiveTexture sgb_glActiveTexture;
extern SGBPFN_glTexImage2D sgb_glTexImage2D;
extern SGBPFN_glTexSubImage2D sgb_glTexSubImage2D;
extern SGBPFN_glUniform4iv sgb_glUniform4iv;
extern SGBPFN_glTexSubImage3D sgb_glTexSubImage3D;
extern SGBPFN_glTexImage3D sgb_glTexImage3D;
extern SGBPFN_glTexParameteri sgb_glTexParameteri;
extern SGBPFN_glTexParameterf sgb_glTexParameterf;
extern SGBPFN_glTexParameterfv sgb_glTexParameterfv;
extern SGBPFN_glGenerateMipmap sgb_glGenerateMipmap;
extern SGBPFN_glGenSamplers sgb_glGenSamplers;
extern SGBPFN_glBindSampler sgb_glBindSampler;
extern SGBPFN_glSamplerParameteri sgb_glSamplerParameteri;
extern SGBPFN_glGenBuffers sgb_glGenBuffers;
extern SGBPFN_glDeleteBuffers sgb_glDeleteBuffers;
extern SGBPFN_glBindBuffer sgb_glBindBuffer;
extern SGBPFN_glBufferData sgb_glBufferData;
extern SGBPFN_glBufferSubData sgb_glBufferSubData;
extern SGBPFN_glGenVertexArrays sgb_glGenVertexArrays;
extern SGBPFN_glDeleteVertexArrays sgb_glDeleteVertexArrays;
extern SGBPFN_glBindVertexArray sgb_glBindVertexArray;
extern SGBPFN_glVertexAttribPointer sgb_glVertexAttribPointer;
extern SGBPFN_glEnableVertexAttribArray sgb_glEnableVertexAttribArray;
extern SGBPFN_glVertexAttribDivisor sgb_glVertexAttribDivisor;
extern SGBPFN_glDrawArrays sgb_glDrawArrays;
extern SGBPFN_glDrawElements sgb_glDrawElements;
extern SGBPFN_glDrawArraysInstanced sgb_glDrawArraysInstanced;
extern SGBPFN_glDrawElementsInstanced sgb_glDrawElementsInstanced;
extern SGBPFN_glCreateShader sgb_glCreateShader;
extern SGBPFN_glDeleteShader sgb_glDeleteShader;
extern SGBPFN_glShaderSource sgb_glShaderSource;
extern SGBPFN_glCompileShader sgb_glCompileShader;
extern SGBPFN_glGetShaderiv sgb_glGetShaderiv;
extern SGBPFN_glGetShaderInfoLog sgb_glGetShaderInfoLog;
extern SGBPFN_glCreateProgram sgb_glCreateProgram;
extern SGBPFN_glDeleteProgram sgb_glDeleteProgram;
extern SGBPFN_glAttachShader sgb_glAttachShader;
extern SGBPFN_glBindAttribLocation sgb_glBindAttribLocation;
extern SGBPFN_glBindFragDataLocation sgb_glBindFragDataLocation;
extern SGBPFN_glLinkProgram sgb_glLinkProgram;
extern SGBPFN_glGetProgramiv sgb_glGetProgramiv;
extern SGBPFN_glGetProgramInfoLog sgb_glGetProgramInfoLog;
extern SGBPFN_glUseProgram sgb_glUseProgram;
extern SGBPFN_glGetUniformLocation sgb_glGetUniformLocation;
extern SGBPFN_glUniform1i sgb_glUniform1i;
extern SGBPFN_glUniform1f sgb_glUniform1f;
extern SGBPFN_glUniform2f sgb_glUniform2f;
extern SGBPFN_glUniform3f sgb_glUniform3f;
extern SGBPFN_glUniform4f sgb_glUniform4f;
extern SGBPFN_glUniform1fv sgb_glUniform1fv;
extern SGBPFN_glUniform2fv sgb_glUniform2fv;
extern SGBPFN_glUniform3fv sgb_glUniform3fv;
extern SGBPFN_glUniform4fv sgb_glUniform4fv;
extern SGBPFN_glUniformMatrix4fv sgb_glUniformMatrix4fv;
extern SGBPFN_glGenFramebuffers sgb_glGenFramebuffers;
extern SGBPFN_glDeleteFramebuffers sgb_glDeleteFramebuffers;
extern SGBPFN_glBindFramebuffer sgb_glBindFramebuffer;
extern SGBPFN_glFramebufferTexture2D sgb_glFramebufferTexture2D;
extern SGBPFN_glFramebufferTextureLayer sgb_glFramebufferTextureLayer;
extern SGBPFN_glCheckFramebufferStatus sgb_glCheckFramebufferStatus;
extern SGBPFN_glBlitFramebuffer sgb_glBlitFramebuffer;

#ifndef SGB_GL_NO_DEFINES
#define glClear sgb_glClear
#define glClearColor sgb_glClearColor
#define glClearDepth sgb_glClearDepth
#define glViewport sgb_glViewport
#define glScissor sgb_glScissor
#define glEnable sgb_glEnable
#define glDisable sgb_glDisable
#define glBlendFunc sgb_glBlendFunc
#define glBlendEquation sgb_glBlendEquation
#define glDepthFunc sgb_glDepthFunc
#define glDepthMask sgb_glDepthMask
#define glCullFace sgb_glCullFace
#define glFrontFace sgb_glFrontFace
#define glColorMask sgb_glColorMask
#define glPolygonOffset sgb_glPolygonOffset
#define glGetString sgb_glGetString
#define glGetStringi sgb_glGetStringi
#define glGetIntegerv sgb_glGetIntegerv
#define glGetError sgb_glGetError
#define glFinish sgb_glFinish
#define glFlush sgb_glFlush
#define glPixelStorei sgb_glPixelStorei
#define glReadPixels sgb_glReadPixels
#define glReadBuffer sgb_glReadBuffer
#define glDrawBuffer sgb_glDrawBuffer
#define glDrawBuffers sgb_glDrawBuffers
#define glGenTextures sgb_glGenTextures
#define glDeleteTextures sgb_glDeleteTextures
#define glBindTexture sgb_glBindTexture
#define glActiveTexture sgb_glActiveTexture
#define glTexImage2D sgb_glTexImage2D
#define glTexSubImage2D sgb_glTexSubImage2D
#define glUniform4iv sgb_glUniform4iv
#define glTexSubImage3D sgb_glTexSubImage3D
#define glTexImage3D sgb_glTexImage3D
#define glTexParameteri sgb_glTexParameteri
#define glTexParameterf sgb_glTexParameterf
#define glTexParameterfv sgb_glTexParameterfv
#define glGenerateMipmap sgb_glGenerateMipmap
#define glGenSamplers sgb_glGenSamplers
#define glBindSampler sgb_glBindSampler
#define glSamplerParameteri sgb_glSamplerParameteri
#define glGenBuffers sgb_glGenBuffers
#define glDeleteBuffers sgb_glDeleteBuffers
#define glBindBuffer sgb_glBindBuffer
#define glBufferData sgb_glBufferData
#define glBufferSubData sgb_glBufferSubData
#define glGenVertexArrays sgb_glGenVertexArrays
#define glDeleteVertexArrays sgb_glDeleteVertexArrays
#define glBindVertexArray sgb_glBindVertexArray
#define glVertexAttribPointer sgb_glVertexAttribPointer
#define glEnableVertexAttribArray sgb_glEnableVertexAttribArray
#define glVertexAttribDivisor sgb_glVertexAttribDivisor
#define glDrawArrays sgb_glDrawArrays
#define glDrawElements sgb_glDrawElements
#define glDrawArraysInstanced sgb_glDrawArraysInstanced
#define glDrawElementsInstanced sgb_glDrawElementsInstanced
#define glCreateShader sgb_glCreateShader
#define glDeleteShader sgb_glDeleteShader
#define glShaderSource sgb_glShaderSource
#define glCompileShader sgb_glCompileShader
#define glGetShaderiv sgb_glGetShaderiv
#define glGetShaderInfoLog sgb_glGetShaderInfoLog
#define glCreateProgram sgb_glCreateProgram
#define glDeleteProgram sgb_glDeleteProgram
#define glAttachShader sgb_glAttachShader
#define glBindAttribLocation sgb_glBindAttribLocation
#define glBindFragDataLocation sgb_glBindFragDataLocation
#define glLinkProgram sgb_glLinkProgram
#define glGetProgramiv sgb_glGetProgramiv
#define glGetProgramInfoLog sgb_glGetProgramInfoLog
#define glUseProgram sgb_glUseProgram
#define glGetUniformLocation sgb_glGetUniformLocation
#define glUniform1i sgb_glUniform1i
#define glUniform1f sgb_glUniform1f
#define glUniform2f sgb_glUniform2f
#define glUniform3f sgb_glUniform3f
#define glUniform4f sgb_glUniform4f
#define glUniform1fv sgb_glUniform1fv
#define glUniform2fv sgb_glUniform2fv
#define glUniform3fv sgb_glUniform3fv
#define glUniform4fv sgb_glUniform4fv
#define glUniformMatrix4fv sgb_glUniformMatrix4fv
#define glGenFramebuffers sgb_glGenFramebuffers
#define glDeleteFramebuffers sgb_glDeleteFramebuffers
#define glBindFramebuffer sgb_glBindFramebuffer
#define glFramebufferTexture2D sgb_glFramebufferTexture2D
#define glFramebufferTextureLayer sgb_glFramebufferTextureLayer
#define glCheckFramebufferStatus sgb_glCheckFramebufferStatus
#define glBlitFramebuffer sgb_glBlitFramebuffer
#endif

#define SGB_GL_LIST(X) \
    X(glClear) \
    X(glClearColor) \
    X(glClearDepth) \
    X(glViewport) \
    X(glScissor) \
    X(glEnable) \
    X(glDisable) \
    X(glBlendFunc) \
    X(glBlendEquation) \
    X(glDepthFunc) \
    X(glDepthMask) \
    X(glCullFace) \
    X(glFrontFace) \
    X(glColorMask) \
    X(glPolygonOffset) \
    X(glGetString) \
    X(glGetStringi) \
    X(glGetIntegerv) \
    X(glGetError) \
    X(glFinish) \
    X(glFlush) \
    X(glPixelStorei) \
    X(glReadPixels) \
    X(glReadBuffer) \
    X(glDrawBuffer) \
    X(glDrawBuffers) \
    X(glGenTextures) \
    X(glDeleteTextures) \
    X(glBindTexture) \
    X(glActiveTexture) \
    X(glTexImage2D) \
    X(glTexSubImage2D) \
    X(glUniform4iv) \
    X(glTexSubImage3D) \
    X(glTexImage3D) \
    X(glTexParameteri) \
    X(glTexParameterf) \
    X(glTexParameterfv) \
    X(glGenerateMipmap) \
    X(glGenSamplers) \
    X(glBindSampler) \
    X(glSamplerParameteri) \
    X(glGenBuffers) \
    X(glDeleteBuffers) \
    X(glBindBuffer) \
    X(glBufferData) \
    X(glBufferSubData) \
    X(glGenVertexArrays) \
    X(glDeleteVertexArrays) \
    X(glBindVertexArray) \
    X(glVertexAttribPointer) \
    X(glEnableVertexAttribArray) \
    X(glVertexAttribDivisor) \
    X(glDrawArrays) \
    X(glDrawElements) \
    X(glDrawArraysInstanced) \
    X(glDrawElementsInstanced) \
    X(glCreateShader) \
    X(glDeleteShader) \
    X(glShaderSource) \
    X(glCompileShader) \
    X(glGetShaderiv) \
    X(glGetShaderInfoLog) \
    X(glCreateProgram) \
    X(glDeleteProgram) \
    X(glAttachShader) \
    X(glBindAttribLocation) \
    X(glBindFragDataLocation) \
    X(glLinkProgram) \
    X(glGetProgramiv) \
    X(glGetProgramInfoLog) \
    X(glUseProgram) \
    X(glGetUniformLocation) \
    X(glUniform1i) \
    X(glUniform1f) \
    X(glUniform2f) \
    X(glUniform3f) \
    X(glUniform4f) \
    X(glUniform1fv) \
    X(glUniform2fv) \
    X(glUniform3fv) \
    X(glUniform4fv) \
    X(glUniformMatrix4fv) \
    X(glGenFramebuffers) \
    X(glDeleteFramebuffers) \
    X(glBindFramebuffer) \
    X(glFramebufferTexture2D) \
    X(glFramebufferTextureLayer) \
    X(glCheckFramebufferStatus) \
    X(glBlitFramebuffer)

#endif
