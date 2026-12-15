/*
 * A windowless GL context with an offscreen render target for jmlib.
 *
 * macOS: a CGL legacy-profile context (desktop GL 2.1 with framebuffer
 * objects; jmlib's GLSL 1.20 shaders), as the Mac app uses.
 * Elsewhere: EGL with OpenGL ES 3, surfaceless where the driver allows,
 * otherwise on a 1x1 pbuffer.
 *
 * The engine draws into a multisampled framebuffer, which jmtui_gl_read
 * resolves into a single-sampled one and reads back; or, with multisampling
 * turned off, straight into the single-sampled one.
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __APPLE__
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#else
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#endif

#define JMTUI_SAMPLES 4

typedef struct targets {
  int width;
  int height;
  int samples;
  GLuint draw_fbo;     /* what the engine draws into: draw_color/draw_depth */
  GLuint draw_color;
  GLuint draw_depth;
  GLuint read_fbo;     /* the resolved frame; the same as draw_fbo without multisampling */
  GLuint read_color;
} targets;

typedef struct jmtui_gl {
#ifdef __APPLE__
  CGLContextObj context;
#else
  EGLDisplay display;
  EGLSurface surface;
  EGLContext context;
#endif
  targets t;
  int single_sample; /* multisampling turned off */
} jmtui_gl;

static void set_error(char* err, size_t err_len, const char* fmt, ...) {
  if (!err || err_len == 0) return;
  va_list args;
  va_start(args, fmt);
  vsnprintf(err, err_len, fmt, args);
  va_end(args);
}

#ifdef __APPLE__

static int platform_create(jmtui_gl* gl, char* err, size_t err_len) {
  CGLPixelFormatAttribute accelerated[] = {
    kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute)kCGLOGLPVersion_Legacy,
    kCGLPFAAccelerated,
    kCGLPFAColorSize, (CGLPixelFormatAttribute)24,
    kCGLPFAAlphaSize, (CGLPixelFormatAttribute)8,
    kCGLPFADepthSize, (CGLPixelFormatAttribute)24,
    (CGLPixelFormatAttribute)0,
  };
  /* The same without kCGLPFAAccelerated, for machines with only the software renderer */
  CGLPixelFormatAttribute any[] = {
    kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute)kCGLOGLPVersion_Legacy,
    kCGLPFAColorSize, (CGLPixelFormatAttribute)24,
    kCGLPFAAlphaSize, (CGLPixelFormatAttribute)8,
    kCGLPFADepthSize, (CGLPixelFormatAttribute)24,
    (CGLPixelFormatAttribute)0,
  };
  CGLPixelFormatObj format = NULL;
  GLint count = 0;
  CGLError error = CGLChoosePixelFormat(accelerated, &format, &count);
  if (error != kCGLNoError || !format) {
    error = CGLChoosePixelFormat(any, &format, &count);
  }
  if (error != kCGLNoError || !format) {
    set_error(err, err_len, "CGLChoosePixelFormat: %s", CGLErrorString(error));
    return 0;
  }
  error = CGLCreateContext(format, NULL, &gl->context);
  CGLReleasePixelFormat(format);
  if (error != kCGLNoError || !gl->context) {
    set_error(err, err_len, "CGLCreateContext: %s", CGLErrorString(error));
    gl->context = NULL;
    return 0;
  }
  error = CGLSetCurrentContext(gl->context);
  if (error != kCGLNoError) {
    set_error(err, err_len, "CGLSetCurrentContext: %s", CGLErrorString(error));
    CGLDestroyContext(gl->context);
    gl->context = NULL;
    return 0;
  }
  return 1;
}

static int platform_make_current(jmtui_gl* gl) {
  if (CGLGetCurrentContext() == gl->context) return 1;
  return CGLSetCurrentContext(gl->context) == kCGLNoError;
}

static void platform_destroy(jmtui_gl* gl) {
  if (!gl->context) return;
  if (CGLGetCurrentContext() == gl->context) CGLSetCurrentContext(NULL);
  CGLDestroyContext(gl->context);
  gl->context = NULL;
}

#else

#ifndef EGL_PLATFORM_SURFACELESS_MESA
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#endif

static int has_extension(const char* list, const char* name) {
  if (!list) return 0;
  size_t len = strlen(name);
  for (const char* p = list; (p = strstr(p, name)) != NULL; p += len) {
    if ((p == list || p[-1] == ' ') && (p[len] == ' ' || p[len] == '\0')) return 1;
  }
  return 0;
}

static EGLDisplay open_display(void) {
  const char* client = eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
  if (has_extension(client, "EGL_MESA_platform_surfaceless")) {
    PFNEGLGETPLATFORMDISPLAYEXTPROC get_platform_display =
        (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    if (get_platform_display) {
      EGLDisplay display = get_platform_display(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
      if (display != EGL_NO_DISPLAY && eglInitialize(display, NULL, NULL)) return display;
    }
  }
  EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if (display != EGL_NO_DISPLAY && eglInitialize(display, NULL, NULL)) return display;
  return EGL_NO_DISPLAY;
}

static int platform_create(jmtui_gl* gl, char* err, size_t err_len) {
  gl->display = open_display();
  gl->surface = EGL_NO_SURFACE;
  gl->context = EGL_NO_CONTEXT;
  if (gl->display == EGL_NO_DISPLAY) {
    set_error(err, err_len, "no EGL display (0x%x)", eglGetError());
    return 0;
  }
  if (!eglBindAPI(EGL_OPENGL_ES_API)) {
    set_error(err, err_len, "eglBindAPI: 0x%x", eglGetError());
    eglTerminate(gl->display);
    return 0;
  }

  const char* extensions = eglQueryString(gl->display, EGL_EXTENSIONS);
  int surfaceless = has_extension(extensions, "EGL_KHR_surfaceless_context");
  EGLint config_attributes[] = {
    EGL_SURFACE_TYPE, surfaceless ? 0 : EGL_PBUFFER_BIT,
    EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
    EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
    EGL_DEPTH_SIZE, 24,
    EGL_NONE,
  };
  EGLConfig config;
  EGLint count = 0;
  if (!eglChooseConfig(gl->display, config_attributes, &config, 1, &count) || count < 1) {
    set_error(err, err_len, "eglChooseConfig: no OpenGL ES 3 config (0x%x)", eglGetError());
    eglTerminate(gl->display);
    return 0;
  }

  EGLint context_attributes[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_NONE };
  gl->context = eglCreateContext(gl->display, config, EGL_NO_CONTEXT, context_attributes);
  if (gl->context == EGL_NO_CONTEXT) {
    set_error(err, err_len, "eglCreateContext: 0x%x", eglGetError());
    eglTerminate(gl->display);
    return 0;
  }
  if (!surfaceless) {
    EGLint pbuffer_attributes[] = { EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE };
    gl->surface = eglCreatePbufferSurface(gl->display, config, pbuffer_attributes);
    if (gl->surface == EGL_NO_SURFACE) {
      set_error(err, err_len, "eglCreatePbufferSurface: 0x%x", eglGetError());
      eglDestroyContext(gl->display, gl->context);
      eglTerminate(gl->display);
      return 0;
    }
  }
  if (!eglMakeCurrent(gl->display, gl->surface, gl->surface, gl->context)) {
    set_error(err, err_len, "eglMakeCurrent: 0x%x", eglGetError());
    if (gl->surface != EGL_NO_SURFACE) eglDestroySurface(gl->display, gl->surface);
    eglDestroyContext(gl->display, gl->context);
    eglTerminate(gl->display);
    return 0;
  }
  return 1;
}

static int platform_make_current(jmtui_gl* gl) {
  if (eglGetCurrentContext() == gl->context) return 1;
  return eglMakeCurrent(gl->display, gl->surface, gl->surface, gl->context) == EGL_TRUE;
}

static void platform_destroy(jmtui_gl* gl) {
  if (gl->display == EGL_NO_DISPLAY) return;
  eglMakeCurrent(gl->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  if (gl->surface != EGL_NO_SURFACE) eglDestroySurface(gl->display, gl->surface);
  if (gl->context != EGL_NO_CONTEXT) eglDestroyContext(gl->display, gl->context);
  eglTerminate(gl->display);
  gl->display = EGL_NO_DISPLAY;
}

#endif

static void release_targets(targets* t) {
  if (t->read_fbo && t->read_fbo != t->draw_fbo) glDeleteFramebuffers(1, &t->read_fbo);
  if (t->draw_fbo) glDeleteFramebuffers(1, &t->draw_fbo);
  if (t->read_color && t->read_color != t->draw_color) glDeleteRenderbuffers(1, &t->read_color);
  if (t->draw_color) glDeleteRenderbuffers(1, &t->draw_color);
  if (t->draw_depth) glDeleteRenderbuffers(1, &t->draw_depth);
  memset(t, 0, sizeof(*t));
}

static GLuint make_renderbuffer(int samples, GLenum format, int width, int height) {
  GLuint buffer = 0;
  glGenRenderbuffers(1, &buffer);
  glBindRenderbuffer(GL_RENDERBUFFER, buffer);
  if (samples) glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, format, width, height);
  else glRenderbufferStorage(GL_RENDERBUFFER, format, width, height);
  return buffer;
}

/* Framebuffers of width x height, cleared to opaque black; 0 (with nothing left allocated) on failure */
static int make_targets(targets* t, int width, int height, int multisample, char* err, size_t err_len) {
  memset(t, 0, sizeof(*t));
  GLint max_samples = 0;
  if (multisample) glGetIntegerv(GL_MAX_SAMPLES, &max_samples);
  t->samples = max_samples < JMTUI_SAMPLES ? max_samples : JMTUI_SAMPLES;
  if (t->samples < 2) t->samples = 0;

  glGenFramebuffers(1, &t->draw_fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, t->draw_fbo);
  t->draw_color = make_renderbuffer(t->samples, GL_RGBA8, width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, t->draw_color);
  t->draw_depth = make_renderbuffer(t->samples, GL_DEPTH_COMPONENT24, width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t->draw_depth);
  GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
  if (status != GL_FRAMEBUFFER_COMPLETE) {
    set_error(err, err_len, "draw framebuffer incomplete (0x%x)", status);
    release_targets(t);
    return 0;
  }

  if (t->samples) {
    glGenFramebuffers(1, &t->read_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t->read_fbo);
    t->read_color = make_renderbuffer(0, GL_RGBA8, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, t->read_color);
    status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
      set_error(err, err_len, "read framebuffer incomplete (0x%x)", status);
      release_targets(t);
      return 0;
    }
  } else {
    t->read_fbo = t->draw_fbo;
    t->read_color = t->draw_color;
  }
  glBindRenderbuffer(GL_RENDERBUFFER, 0);
  t->width = width;
  t->height = height;

  /* A frame read before the engine draws is black, not undefined */
  GLfloat engine_clear[4];
  glGetFloatv(GL_COLOR_CLEAR_VALUE, engine_clear);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  GLuint fbos[2] = { t->draw_fbo, t->read_fbo };
  for (int i = 0; i < (t->samples ? 2 : 1); i++) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbos[i]);
    glClear(GL_COLOR_BUFFER_BIT);
  }
  glClearColor(engine_clear[0], engine_clear[1], engine_clear[2], engine_clear[3]);
  return 1;
}

jmtui_gl* jmtui_gl_create(char* err, size_t err_len) {
  jmtui_gl* gl = (jmtui_gl*)calloc(1, sizeof(jmtui_gl));
  if (!gl) {
    set_error(err, err_len, "out of memory");
    return NULL;
  }
  if (!platform_create(gl, err, err_len)) {
    free(gl);
    return NULL;
  }
  return gl;
}

void jmtui_gl_destroy(jmtui_gl* gl) {
  if (!gl) return;
  if (platform_make_current(gl)) release_targets(&gl->t);
  platform_destroy(gl);
  free(gl);
}

int jmtui_gl_make_current(jmtui_gl* gl) {
  return gl && platform_make_current(gl);
}

void jmtui_gl_bind(jmtui_gl* gl) {
  glBindFramebuffer(GL_FRAMEBUFFER, gl->t.draw_fbo);
}

int jmtui_gl_set_size(jmtui_gl* gl, int width, int height, char* err, size_t err_len) {
  if (width <= 0 || height <= 0) {
    set_error(err, err_len, "size %dx%d is empty", width, height);
    return 0;
  }
  if (!platform_make_current(gl)) {
    set_error(err, err_len, "the GL context could not be made current");
    return 0;
  }
  GLint max_size = 0;
  glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &max_size);
  if (width > max_size || height > max_size) {
    set_error(err, err_len, "size %dx%d is over the largest %d", width, height, max_size);
    return 0;
  }
  targets next;
  if (!make_targets(&next, width, height, !gl->single_sample, err, err_len)) {
    glBindFramebuffer(GL_FRAMEBUFFER, gl->t.draw_fbo);
    return 0;
  }
  release_targets(&gl->t);
  gl->t = next;
  glBindFramebuffer(GL_FRAMEBUFFER, gl->t.draw_fbo);
  return 1;
}

int jmtui_gl_read(jmtui_gl* gl, unsigned char* rgba, size_t len) {
  const targets* t = &gl->t;
  if (!t->draw_fbo || !platform_make_current(gl)) return 0;
  size_t row = (size_t)t->width * 4;
  if (len < row * (size_t)t->height) return 0;

  /* Only errors from the read count, not ones the engine left */
  for (int i = 0; i < 16 && glGetError() != GL_NO_ERROR; i++) {}
  if (t->samples) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, t->draw_fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, t->read_fbo);
    glBlitFramebuffer(0, 0, t->width, t->height, 0, 0, t->width, t->height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, t->read_fbo);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, t->width, t->height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
  glBindFramebuffer(GL_FRAMEBUFFER, t->draw_fbo);
  if (glGetError() != GL_NO_ERROR) return 0;

  /* GL's rows run bottom-up */
  unsigned char* tmp = (unsigned char*)malloc(row);
  if (!tmp) return 0;
  for (int top = 0, bottom = t->height - 1; top < bottom; top++, bottom--) {
    memcpy(tmp, rgba + (size_t)top * row, row);
    memcpy(rgba + (size_t)top * row, rgba + (size_t)bottom * row, row);
    memcpy(rgba + (size_t)bottom * row, tmp, row);
  }
  free(tmp);
  return 1;
}

int jmtui_gl_set_multisample(jmtui_gl* gl, int on, char* err, size_t err_len) {
  if (gl->single_sample == !on) return 1;
  gl->single_sample = !on;
  if (!gl->t.draw_fbo) return 1;
  if (jmtui_gl_set_size(gl, gl->t.width, gl->t.height, err, err_len)) return 1;
  gl->single_sample = !gl->single_sample;
  return 0;
}
