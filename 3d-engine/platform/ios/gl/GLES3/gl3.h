// Apple ships OpenGL ES under other header names. Apple also has no framebuffer 0: the
// screen is an ordinary framebuffer, so rlgl's "framebuffer 0" is redirected to it.
#pragma once
#include <OpenGLES/ES3/gl.h>

extern GLuint iosScreenFramebuffer;
static inline void iosBindFramebuffer(GLenum target, GLuint id) { glBindFramebuffer(target, id ? id : iosScreenFramebuffer); }
#define glBindFramebuffer iosBindFramebuffer
