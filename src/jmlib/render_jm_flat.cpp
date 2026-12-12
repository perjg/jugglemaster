/*
 * JMLib - Portable JuggleMaster Library
 * Version 2.1
 * (C) Per Johan Groland 2000-2008, Gary Briggs 2003
 *
 * Based on JuggleMaster Version 1.60
 * Copyright (c) 1995-1996 Ken Matsuoka
 *
 * JuggleSaver support based on Juggler3D
 * Copyright (c) 2005-2008 Brian Apps <brian@jugglesaver.co.uk>
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT  ANY  WARRANTY;  without   even  the  implied  warranty  of
 * MERCHANTABILITY or  FITNESS FOR A PARTICULAR PURPOSE.   See the
 * Modified BSD License for more details.
 */

#include "render_jm_flat.h"
#ifdef JUGGLESAVER_SUPPORT
#include "jugglesaver/render_common.h"
#endif

#ifdef USE_OPENGL_ES
#include "jugglesaver/shaders.h"
#include <stdio.h>
#endif

float v_arr[2200];

#ifndef USE_OPENGL_ES
// The 3D shader renderer leaves its program, VBO and generic attributes bound;
// any of them overrides the client-side arrays of the fixed-function 2D path
static void resetFixedFunctionState() {
#ifdef USE_SHADER_RENDERING
  glUseProgram(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  GLint maxAttribs = 0;
  glGetIntegerv(GL_MAX_VERTEX_ATTRIBS, &maxAttribs);
  for (GLint a = 0; a < maxAttribs; a++) glDisableVertexAttribArray(a);
#endif
}
#endif

void JMFlatOpenGL::doCoordTransform(bool flipY, bool centerOrigin) {
  arm*  jmlib_ap    = &(jmlib->ap);
  ball* jmlib_rhand = &(jmlib->rhand);
  ball* jmlib_lhand = &(jmlib->lhand);
  hand* jmlib_handp = &(jmlib->handpoly);

  JML_INT32 w = jmlib->getImageWidth();
  JML_INT32 h = jmlib->getImageHeight();
  JML_INT32 half_h, half_w;

  float currentZ = 0.0f;

  if (centerOrigin) {
    half_h = h / 2;
    half_w = w / 2;
  }
  else {
    half_h = 0;
	half_w = 0;
  }

  ballRadius = jmlib->getBallRadius() * scalingFactor;

  // Transform arm coordinates: flip Y if needed, center, and scale
  for(int i=0;i<=5;i++) {
    if (flipY) {
      ap.rarm_y[i] = (JML_FLOAT)(h - jmlib_ap->ry[i]);
      ap.larm_y[i] = (JML_FLOAT)(h - jmlib_ap->ly[i]);
    }
    else {
      ap.rarm_y[i] = (JML_FLOAT)jmlib_ap->ry[i];
      ap.larm_y[i] = (JML_FLOAT)jmlib_ap->ly[i];
    }
    ap.rarm_x[i] = (JML_FLOAT)jmlib_ap->rx[i];
    ap.larm_x[i] = (JML_FLOAT)jmlib_ap->lx[i];

    ap.rarm_y[i] = (ap.rarm_y[i] - half_h) * scalingFactor;
    ap.larm_y[i] = (ap.larm_y[i] - half_h) * scalingFactor;
    ap.rarm_x[i] = (ap.rarm_x[i] - half_w) * scalingFactor;
    ap.larm_x[i] = (ap.larm_x[i] - half_w) * scalingFactor;
  }

  // Calculate z coordinates for arms (layered depth)
  for(int i=0;i<=5;i++) {
    if (i == 1 || i == 2)
      currentZ -= ballRadius * 3.5f;
    ap.rarm_z[i] = currentZ;
    ap.larm_z[i] = currentZ;
  }

  // right and left hand
  if (flipY) {
    rhand.gy = (JML_FLOAT)(h - jmlib_rhand->gy);
    lhand.gy = (JML_FLOAT)(h - jmlib_lhand->gy);
  }
  else {
    rhand.gy = (JML_FLOAT)jmlib_rhand->gy;
    lhand.gy = (JML_FLOAT)jmlib_lhand->gy;
  }

  rhand.gy = (rhand.gy - half_h) * scalingFactor;
  lhand.gy = (lhand.gy - half_h) * scalingFactor;
  rhand.gx = (jmlib_rhand->gx - half_w) * scalingFactor;
  lhand.gx = (jmlib_lhand->gx - half_w) * scalingFactor;
  rhand.gz = baseZoffset;
  lhand.gz = baseZoffset;

  // Transform hand polygon coordinates
  JML_INT32 poly_max_y = 0;

  if (flipY) {
    for (int i=0; i<10; i++) {
      if (jmlib_handp->ly[i] > poly_max_y)
	    poly_max_y = jmlib_handp->ly[i];
    }
  }

  for (int i=0; i<10; i++) {
    if (flipY) {
      handpoly.ry[i] = (JML_INT32)((poly_max_y - jmlib_handp->ry[i]) * scalingFactor);
			handpoly.ly[i] = (JML_INT32)((poly_max_y - jmlib_handp->ly[i]) * scalingFactor);
    }
    else {
      handpoly.ry[i] = (JML_INT32)(jmlib_handp->ry[i] * scalingFactor);
			handpoly.ly[i] = (JML_INT32)(jmlib_handp->ly[i] * scalingFactor);
    }
    handpoly.rx[i] = (JML_INT32)(jmlib_handp->rx[i] * scalingFactor);
		handpoly.lx[i] = (JML_INT32)(jmlib_handp->lx[i] * scalingFactor);
  }

  // head
  if (flipY) ap.head_y = (JML_FLOAT)(h - jmlib_ap->hy);
  else       ap.head_y = (JML_FLOAT)jmlib_ap->hy;

  ap.head_y = (ap.head_y   - half_h) * scalingFactor;
  ap.head_x = (jmlib_ap->hx - half_w) * scalingFactor;
  ap.head_z = currentZ;
  ap.head_radius = jmlib_ap->hr * scalingFactor;

  // Transform ball coordinates
  for(int i = jmlib->numBalls() - 1; i >= 0; i--) {
    if (flipY) b[i].gy = (JML_FLOAT)(h - jmlib->b[i].gy);
    else       b[i].gy = (JML_FLOAT)jmlib->b[i].gy;

	b[i].gy = (b[i].gy        - half_h) * scalingFactor;
	b[i].gx = (jmlib->b[i].gx - half_w) * scalingFactor;
	b[i].gz = baseZoffset;
  }
}

void JMFlatOpenGL::doRotation(float angle) {
#ifdef USE_OPENGL_ES
  modelViewMatrix.rotate(angle, 0.0f, 1.0f, 0.0f);
#else
  glRotatef(angle, 0.0f, 1.0f, 0.0f);
#endif
}

float JMFlatOpenGL::calculateZDelta(float angle, float length) {
  return abs(length * cos(angle));
}

void JMFlatOpenGL::calculateZoomFactor() {
  zoomFactorX = (float)width  / (float)jmlib->getImageWidth();
  zoomFactorY = (float)height / (float)jmlib->getImageHeight();

  // adjust for aspect ratio
  if (width < height) zoomFactorY *= ((float)width  / (float)height);
  else                zoomFactorX *= ((float)height / (float)width);
}

void JMFlatOpenGL::initializeFlatRenderMode() {
  scalingFactor = 0.90f;

	zoomFactorX_JS = 40.0f;
	zoomFactorY_JS = 50.0f;

#ifdef USE_OPENGL_ES
  // Initialize shaders and VBO for ES 3.0 / WebGL 2.0, once per renderer (re-entered on every switch to 2D)
  if (!flatShader) {
    flatShader = new ShaderProgram();
    if(!flatShader->loadFromStrings(flatColorVertexShader, flatColorFragmentShader)) {
      fprintf(stderr, "ERROR: Failed to load flat color shader\n");
      delete flatShader;
      flatShader = nullptr;
    }
  }

  if (!lineShader) {
    lineShader = new ShaderProgram();
    if(!lineShader->loadFromStrings(lineVertexShader, lineFragmentShader)) {
      fprintf(stderr, "ERROR: Failed to load line shader\n");
      delete lineShader;
      lineShader = nullptr;
    }
  }

  // Create dynamic VBO (VAO not needed for GLSL 1.20 / OpenGL 2.1)
  if (!vbo) {
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v_arr), nullptr, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
  }

  modelViewMatrix.loadIdentity();
  currentColor[0] = 1.0f;
  currentColor[1] = 1.0f;
  currentColor[2] = 1.0f;
  currentColor[3] = 1.0f;

  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glLineWidth(1.0f);
#else
  // Desktop OpenGL
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();

  glDisable(GL_SMOOTH);
  glDisable(GL_LIGHTING);
  glDisable(GL_LIGHT0);
  glDisable(GL_LIGHT1);
  glDisable(GL_DEPTH_TEST);
  glEnable(GL_LINE_SMOOTH);
  glDisable(GL_CULL_FACE);

  glLineWidth(1.0f);
  glShadeModel(GL_FLAT);
#endif

  calculateZoomFactor();
}

void JMFlatOpenGL::drawFlat() {
  doCoordTransform(false, true);
  int i = 0;

  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

#ifdef USE_OPENGL_ES
  // Setup orthographic projection and scaling for ES 3.0
  projectionMatrix.loadIdentity();
  Matrix4 projMat = ortho(-width/2.0f, width/2.0f, height/2.0f, -height/2.0f, -10.0f, 10.0f);
  projectionMatrix.multiply(projMat);

  modelViewMatrix.loadIdentity();
  modelViewMatrix.scale(zoomFactorX, zoomFactorY, 1.0f);

  currentColor[0] = 1.0f;
  currentColor[1] = 1.0f;
  currentColor[2] = 1.0f;
  currentColor[3] = 1.0f;
#else
  // Desktop OpenGL fixed pipeline
  resetFixedFunctionState();
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glOrtho(-width/2, width/2, height/2, -height/2, -10.0f, 10.0f);
  glScalef(zoomFactorX, zoomFactorY, 0.0f);

  glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
#endif

  // Draw stick figure: arms, hands, head, and balls
  for(i=0;i<5;i++) {
    drawLine(ap.rarm_x[i], ap.rarm_y[i], ap.rarm_x[i+1], ap.rarm_y[i+1]);
    drawLine(ap.larm_x[i], ap.larm_y[i], ap.larm_x[i+1], ap.larm_y[i+1]);
  }

  for (i=1; i<=10; i++) {
    drawLine(rhand.gx + handpoly.rx[i-1],
             rhand.gy + handpoly.ry[i-1],
	         rhand.gx + handpoly.rx[i%10],
             rhand.gy + handpoly.ry[i%10]);
  }

  for (i=1; i<=10; i++) {
    drawLine(lhand.gx + handpoly.lx[i-1],
             lhand.gy + handpoly.ly[i-1],
             lhand.gx + handpoly.lx[i%10],
             lhand.gy + handpoly.ly[i%10]);
  }

  drawCircle(ap.head_x, ap.head_y, ap.head_radius);
#ifdef USE_OPENGL_ES
  currentColor[0] = 1.0f;
  currentColor[1] = 0.0f;
  currentColor[2] = 0.0f;
  currentColor[3] = 1.0f;
#else
  glColor4f(1.0f, 0.0f, 0.0f, 1.0f);
#endif

  int r = (11*jmlib->dpm/DW);
  for(i = jmlib->numBalls() - 1; i >= 0; i--) {
    if (coloredBalls) setObjectColor(i);
#ifdef JUGGLESAVER_SUPPORT
    if (GetTrails()) {
      // placed as doCoordTransform places the balls
      float xs[FLIGHT_SAMPLES], ys[FLIGHT_SAMPLES], done;
      int n = jmlib->getFlightPath(i, xs, ys, FLIGHT_SAMPLES, GetTrails() == TRAILS_FULL, &done);
      for (int k = 0; k < n; k++) {
        xs[k] = (xs[k] - jmlib->getImageWidth() / 2) * scalingFactor + r;
        ys[k] = (ys[k] - jmlib->getImageHeight() / 2) * scalingFactor + r;
      }
      drawFlightDots(xs, ys, n, done, ballRadius);
    }
#endif
    drawFilledCircle(b[i].gx+r, b[i].gy+r, ballRadius);
  }

  glFlush();
}

void JMFlatOpenGL::initialize(int width, int height) {
  this->width  = width;
  this->height = height;
  baseZoffset = -40.0f;

  initializeFlatRenderMode();
}

JMFlatOpenGL::JMFlatOpenGL(JuggleMaster* jmlib) {
  autoRotate = true;
  coloredBalls = true;
  this->jmlib = jmlib;
#ifdef USE_OPENGL_ES
  flatShader = NULL;
  lineShader = NULL;
  vao = 0;
  vbo = 0;
  currentColor[0] = currentColor[1] = currentColor[2] = currentColor[3] = 1.0f;
#endif
}

JMFlatOpenGL::~JMFlatOpenGL() {
#ifdef USE_OPENGL_ES
  delete flatShader;
  delete lineShader;
  if (vbo) glDeleteBuffers(1, &vbo);
  if (vao) glDeleteVertexArrays(1, &vao);
#endif
}

void JMFlatOpenGL::resize(int width, int height) {
  this->width  = width;
  this->height = height;
  calculateZoomFactor();
}

void JMFlatOpenGL::render() {
  drawFlat();
}

void JMFlatOpenGL::drawLine(float x1, float y1, float x2, float y2) {
  v_arr[0] = x1;
  v_arr[1] = y1;
  v_arr[2] = x2;
  v_arr[3] = y2;

#ifdef USE_OPENGL_ES
  if (!lineShader || !lineShader->isValid()) {
    fprintf(stderr, "ERROR: Line shader not initialized in drawLine\n");
    return;
  }

  lineShader->use();
  Matrix4 mvp = projectionMatrix.top() * modelViewMatrix.top();
  lineShader->setMatrix4("uMVPMatrix", mvp.m);
  lineShader->setVec4("uColor", currentColor[0], currentColor[1], currentColor[2], currentColor[3]);

  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferSubData(GL_ARRAY_BUFFER, 0, 4 * sizeof(float), v_arr);

  GLint posLoc = lineShader->getAttribLocation("aPosition");
  if (posLoc >= 0) {
    glVertexAttribPointer(posLoc, 2, GL_FLOAT, GL_FALSE, 0, 0);
    glEnableVertexAttribArray(posLoc);
  }

  glDrawArrays(GL_LINE_STRIP, 0, 2);

  if (posLoc >= 0) glDisableVertexAttribArray(posLoc);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
#else
  glEnableClientState(GL_VERTEX_ARRAY);
  glVertexPointer(2, GL_FLOAT , 0, v_arr);
  glDrawArrays(GL_LINE_STRIP, 0, 2);
#endif
}

void JMFlatOpenGL::drawCircle(float x, float y, float radius) {
  float originX  = x;
  float originY  = y;
  float vectorY1 = originY + radius;
  float vectorX1 = originX;
  float angle    = 0.0f;
  float vectorX;
  float vectorY;

  int offset = 0;

  for(angle=0.0f;angle<=(2.0f*3.14159f);angle+=0.02f) {
    vectorX=originX+(radius*(float)sin((double)angle));
    vectorY=originY+(radius*(float)cos((double)angle));
    v_arr[offset++] = vectorX1;
    v_arr[offset++] = vectorY1;
    vectorY1=vectorY;
    vectorX1=vectorX;
  }

#ifdef USE_OPENGL_ES
  if (!lineShader || !lineShader->isValid()) {
    fprintf(stderr, "ERROR: Line shader not initialized in drawCircle\n");
    return;
  }

  lineShader->use();
  Matrix4 mvp = projectionMatrix.top() * modelViewMatrix.top();
  lineShader->setMatrix4("uMVPMatrix", mvp.m);
  lineShader->setVec4("uColor", currentColor[0], currentColor[1], currentColor[2], currentColor[3]);

  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferSubData(GL_ARRAY_BUFFER, 0, offset * sizeof(float), v_arr);

  GLint posLoc = lineShader->getAttribLocation("aPosition");
  if (posLoc >= 0) {
    glVertexAttribPointer(posLoc, 2, GL_FLOAT, GL_FALSE, 0, 0);
    glEnableVertexAttribArray(posLoc);
  }

  glDrawArrays(GL_LINE_STRIP, 0, offset/2);

  if (posLoc >= 0) glDisableVertexAttribArray(posLoc);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
#else
  glEnableClientState(GL_VERTEX_ARRAY);
  glVertexPointer(2, GL_FLOAT , 0, v_arr);
  glDrawArrays(GL_LINE_STRIP, 0, offset/2);
#endif
}

void JMFlatOpenGL::drawFilledCircle(float x, float y, float radius, int step) {
  float originX  = x;
  float originY  = y;
  float vectorY1 = originY;
  float vectorX1 = originX;
  float angle    = 0.0;
  float vectorX;
  float vectorY;

  int offset = 0;

  for(int i=0;i<=360;i+=step) {
    angle = (float)(((double)i) / 57.29577957795135f);
    vectorX = originX + (radius * (float)sin((double)angle));
    vectorY = originY + (radius * (float)cos((double)angle));

    v_arr[offset++] = originX;
    v_arr[offset++] = originY;
    v_arr[offset++] = vectorX1;
    v_arr[offset++] = vectorY1;
    v_arr[offset++] = vectorX;
    v_arr[offset++] = vectorY;

    vectorY1 = vectorY;
    vectorX1 = vectorX;
  }

#ifdef USE_OPENGL_ES
  if (!flatShader || !flatShader->isValid()) {
    fprintf(stderr, "ERROR: Flat shader not initialized in drawFilledCircle\n");
    return;
  }

  flatShader->use();
  Matrix4 mvp = projectionMatrix.top() * modelViewMatrix.top();
  flatShader->setMatrix4("uMVPMatrix", mvp.m);
  flatShader->setVec4("uColor", currentColor[0], currentColor[1], currentColor[2], currentColor[3]);

  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferSubData(GL_ARRAY_BUFFER, 0, offset * sizeof(float), v_arr);

  GLint posLoc = flatShader->getAttribLocation("aPosition");
  if (posLoc >= 0) {
    glVertexAttribPointer(posLoc, 2, GL_FLOAT, GL_FALSE, 0, 0);
    glEnableVertexAttribArray(posLoc);
  }

  glDrawArrays(GL_TRIANGLES, 0, offset/2);

  if (posLoc >= 0) glDisableVertexAttribArray(posLoc);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
#else
  glEnableClientState(GL_VERTEX_ARRAY);
  glVertexPointer(2, GL_FLOAT , 0, v_arr);
  glDrawArrays(GL_TRIANGLES, 0, offset/2);
#endif
}


void JMFlatOpenGL::getColor(float* rgba) {
#ifdef USE_OPENGL_ES
  for (int k = 0; k < 4; k++) rgba[k] = currentColor[k];
#else
  glGetFloatv(GL_CURRENT_COLOR, rgba);
#endif
}

void JMFlatOpenGL::setColor(const float* rgba) {
#ifdef USE_OPENGL_ES
  for (int k = 0; k < 4; k++) currentColor[k] = rgba[k];
#else
  glColor4f(rgba[0], rgba[1], rgba[2], rgba[3]);
#endif
}

// The dotted line along a flight (GetTrails) through the n points (xs, ys), for an object of the
// radius given: dots evenly along it from the throw, those the object has passed (up to
// done of the way) in the colour being drawn with and bigger, the rest grey
void JMFlatOpenGL::drawFlightDots(const float* xs, const float* ys, int n, float done, float radius) {
  float own[4], grey[4] = {0.55f, 0.55f, 0.55f, 1.0f};
  getColor(own);
  const float gap = 0.65f * radius, at = done * (n - 1);
  float length = 0.0f, next = 0.0f;
  for (int k = 0; k + 1 < n; k++) {
    float dx = xs[k + 1] - xs[k], dy = ys[k + 1] - ys[k];
    float seg = sqrtf(dx * dx + dy * dy);
    if (seg < 1e-6f) continue;
    for (; next <= length + seg; next += gap) {
      float u = (next - length) / seg;
      bool flown = k + u <= at;
      setColor(flown ? own : grey);
      drawFilledCircle(xs[k] + u * dx, ys[k] + u * dy, (flown ? 0.18f : 0.14f) * radius, 30);
    }
    length += seg;
  }
  setColor(own);
}

void JMFlatOpenGL::setBallColor(int color) {
#ifdef USE_OPENGL_ES
  if      (color == 0) { currentColor[0] = 1.0f; currentColor[1] = 0.0f; currentColor[2] = 0.0f; }
  else if (color == 1) { currentColor[0] = 0.0f; currentColor[1] = 1.0f; currentColor[2] = 0.0f; }
  else if (color == 2) { currentColor[0] = 1.0f; currentColor[1] = 1.0f; currentColor[2] = 0.0f; }
  else if (color == 3) { currentColor[0] = 0.0f; currentColor[1] = 0.0f; currentColor[2] = 1.0f; }
  else if (color == 4) { currentColor[0] = 1.0f; currentColor[1] = 0.0f; currentColor[2] = 1.0f; }
  else if (color == 5) { currentColor[0] = 0.0f; currentColor[1] = 1.0f; currentColor[2] = 1.0f; }
  currentColor[3] = 1.0f;
#else
  if      (color == 0) glColor4f(1.0f, 0.0f, 0.0f, 1.0f);
  else if (color == 1) glColor4f(0.0f, 1.0f, 0.0f, 1.0f);
  else if (color == 2) glColor4f(1.0f, 1.0f, 0.0f, 1.0f);
  else if (color == 3) glColor4f(0.0f, 0.0f, 1.0f, 1.0f);
  else if (color == 4) glColor4f(1.0f, 0.0f, 1.0f, 1.0f);
  else if (color == 5) glColor4f(0.0f, 1.0f, 1.0f, 1.0f);
#endif
}

// Object i in its own colour, or in the one the object colouring gives it
void JMFlatOpenGL::setObjectColor(int i) {
#ifdef JUGGLESAVER_SUPPORT
  if (HasShownColours()) {
    const float* c = ObjectColour(i);
#ifdef USE_OPENGL_ES
    currentColor[0] = c[0]; currentColor[1] = c[1]; currentColor[2] = c[2]; currentColor[3] = 1.0f;
#else
    glColor4f(c[0], c[1], c[2], 1.0f);
#endif
    return;
  }
#endif
  setBallColor(i % 6);
}

#ifdef JUGGLESAVER_SUPPORT

#include <math.h>

static float FlatShoulderPos[3] = {0.45f, 1.05f, 1.7f};
static float BallRadius = 5.0f;

// Quick and dirty 2D stickman rendering of JuggleSaver patterns
void JMFlatOpenGL::renderJS(RENDER_STATE* pState) {
	float Time = pState->Time;
  PATTERN_INFO* pPattern = pState->pPattern;

  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

#ifdef USE_OPENGL_ES
  projectionMatrix.loadIdentity();
  Matrix4 projMat = ortho(-width/2.0f, width/2.0f, -height/2.0f, height/2.0f, -10.0f, 10.0f);
  projectionMatrix.multiply(projMat);

  modelViewMatrix.loadIdentity();
  modelViewMatrix.scale(zoomFactorX, zoomFactorY, 1.0f);

  currentColor[0] = 1.0f;
  currentColor[1] = 1.0f;
  currentColor[2] = 1.0f;
  currentColor[3] = 1.0f;
#else
  resetFixedFunctionState();
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glOrtho(-width/2, width/2, -height/2, height/2, -10.0f, 10.0f);

  // Scale to fit full window
  glScalef(zoomFactorX, zoomFactorY, 0.0f);

  glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
#endif

	if (pPattern->Jugglers > 1) {
		renderPassingJS(pState);
		return;
	}

	drawArmJS(pState, Time, true);
	drawArmJS(pState, Time, false);

	// torso
	drawLine(0, 0, 0, (-FlatShoulderPos[0] * 2 * zoomFactorY_JS) - jmlib->getImageHeight()/4);

	// shoulders
	drawLine(0, 0, (FlatShoulderPos[1]) * zoomFactorX_JS, 0);
	drawLine(0, 0, -(FlatShoulderPos[1]) * zoomFactorX_JS, 0);

	// head
	drawCircle(0, 0.75f * zoomFactorX_JS, 0.5f * zoomFactorX_JS);

	// the floor a bounce pattern bounces on, kept in view
	if (pPattern->Bounces) {
		float h = jmlib->getImageHeight(), w = jmlib->getImageWidth();
		float floorY = FLOOR_Y * zoomFactorY_JS - h / 4;
		if (floorY < -h / 2 + h / 20)
			zoomFactorY_JS *= 0.9f;
		drawLine(-w / 2, floorY, w / 2, floorY);
	}

	// balls
	for (int i = 0; i < pPattern->Objects; i++) {
    POS ObjPos;
    GetObjectPosition(pPattern, i, Time, 0.0f, &ObjPos);

		if (coloredBalls) setObjectColor(i);
		if (GetTrails()) {
			FLIGHT_PATH path;
			GetFlightPath(pPattern, i, Time, 0.0f, GetTrails() == TRAILS_FULL, &path);
			float xs[FLIGHT_SAMPLES], ys[FLIGHT_SAMPLES];
			for (int k = 0; k < path.Points; k++) {
				xs[k] = path.At[k].x * zoomFactorX_JS;
				ys[k] = path.At[k].y * zoomFactorY_JS - jmlib->getImageHeight()/4;
			}
			drawFlightDots(xs, ys, path.Points, path.Done, BallRadius * 2.0f);
		}

		drawFilledCircle(ObjPos.x * zoomFactorX_JS,
			               (ObjPos.y * zoomFactorY_JS) - jmlib->getImageHeight()/4,
										 BallRadius * 2.0f);

		if (ObjPos.y * zoomFactorY_JS > jmlib->getImageHeight()/4 + jmlib->getImageHeight()/2 - jmlib->getImageHeight()/10)
			zoomFactorY_JS *= 0.9f;
  }
}

// Several jugglers: a side view of the whole formation (world x across, y up),
// each juggler a profile stick figure
void JMFlatOpenGL::renderPassingJS(RENDER_STATE* pState) {
	PATTERN_INFO* pPattern = pState->pPattern;
	float Time = pState->Time;
	float base = jmlib->getImageHeight() / 4.0f;
	PlaceJugglers(pPattern, Time);

	// Arm reach beyond the outermost place a juggler takes
	float halfWidth = 0.0f;
	JUGGLER_PLACEMENT places[JS_MAX_JUGGLERS * FORMATION_SAMPLES];
	int n = FormationPlaces(pPattern, places, JS_MAX_JUGGLERS * FORMATION_SAMPLES);
	for (int i = 0; i < n; i++)
		halfWidth = max(halfWidth, fabsf(places[i].x) + 4.0f);
	float sx = min(zoomFactorX_JS, jmlib->getImageWidth() * 0.48f / halfWidth);
	// as tall as the highest throw allows: it peaks at Height above the hands,
	// and the view shows up to 0.65 of the image height above them
	float highest = 0.0f;
	for (int s = 0; s < pPattern->ThrowLen; s++)
		highest = max(highest, pPattern->pThrowInfo[s].FromPos.y);
	highest += pPattern->Height + 1.0f;
	float sy = min(sx, jmlib->getImageHeight() * 0.65f / highest);
	// a bounce pattern's floor stays above the bottom edge
	if (pPattern->Bounces)
		sy = min(sy, jmlib->getImageHeight() * 0.2f / -FLOOR_Y);
	float shoulderY = 2.1f;  // the 3D model's shoulder height

	for (int j = 0; j < pPattern->Jugglers; j++) {
		// the torso sits 1.7 behind the hands in the juggler's own frame
		float s = sinf(pPattern->Placement[j].Facing * 3.14159265f / 180.0f);
		float bx = (pPattern->Placement[j].x - 1.7f * s) * sx;
		float top = shoulderY * sy - base;

		drawLine(bx, top, bx, top - 3.1f * sy);  // torso down to the hips
		drawCircle(bx, top + 0.75f * sx, 0.5f * sx);

		for (int side = 0; side < 2; side++) {
			POS hand;
			GetHandPositionEx(pPattern, JugglerHand(pPattern, j, side), Time, &hand);
			float hx = hand.x * sx;
			float hy = hand.y * sy - base - BallRadius;
			// elbow below the midpoint, as a bent arm hangs
			float ex = (bx + hx) / 2.0f;
			float ey = (top + hy) / 2.0f - 0.6f * sy;
			drawLine(bx, top, ex, ey);
			drawLine(ex, ey, hx, hy);
			drawLine(hx - 0.3f * sx, hy, hx + 0.3f * sx, hy);
		}
	}

	if (pPattern->Bounces) {
		float w = jmlib->getImageWidth();
		drawLine(-w / 2, FLOOR_Y * sy - base, w / 2, FLOOR_Y * sy - base);
	}

	for (int i = 0; i < pPattern->Objects; i++) {
		POS ObjPos;
		GetObjectPosition(pPattern, i, Time, 0.0f, &ObjPos);
		if (coloredBalls) setObjectColor(i);
		if (GetTrails()) {
			FLIGHT_PATH path;
			GetFlightPath(pPattern, i, Time, 0.0f, GetTrails() == TRAILS_FULL, &path);
			float xs[FLIGHT_SAMPLES], ys[FLIGHT_SAMPLES];
			for (int k = 0; k < path.Points; k++) {
				xs[k] = path.At[k].x * sx;
				ys[k] = path.At[k].y * sy - base;
			}
			drawFlightDots(xs, ys, path.Points, path.Done, BallRadius * 2.0f);
		}
		drawFilledCircle(ObjPos.x * sx, ObjPos.y * sy - base, BallRadius * 2.0f);
	}
}

void JMFlatOpenGL::resetJS(const char* site) {
	zoomFactorY_JS = 50.0f;

	// the highest character as the highest throw; in a bounce site, whose letters are
	// not throws, the highest throw as the engine reads it
	int highest_throw = 0, bounces = 0, len = 0;
	PASSING_LAYOUT layout;
	EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
	for (int i = 0; ext != NULL && i < len; i++) {
		bounces |= (ext[i].Flags & HAS_BOUNCE) != 0;
		highest_throw = max(highest_throw, ext[i].Weight / layout.Jugglers);
	}
	free(ext);

	if (!bounces) {
		char c = 0;
		for (size_t i = 0; i < strlen(site); i++)
			if (site[i] > c) c = site[i];
		if (c >= '0' && c <= '9') highest_throw = c - '0';
		else if (c >= 'a' && c <= 'z') highest_throw = c - 'a' + 10;
		else highest_throw = c - 'A' + 9;
	}

	for (int i = 0; i < highest_throw-1; i++)
		zoomFactorY_JS *= 0.9f;
}

void JMFlatOpenGL::drawArmJS(RENDER_STATE* pState, float TimePos, bool is_left) {
  POS Pos;

  GetHandPosition(pState->pPattern, is_left, TimePos, &Pos);

	// hand
	drawLine(Pos.x * zoomFactorX_JS - 0.3f * zoomFactorX_JS,
					 (Pos.y * zoomFactorY_JS) - jmlib->getImageHeight()/4 - BallRadius,
					 Pos.x * zoomFactorX_JS + 0.3f * zoomFactorX_JS,
					 (Pos.y * zoomFactorY_JS) - jmlib->getImageHeight()/4 - BallRadius);

	// arm
	float x1 = is_left ? FlatShoulderPos[1] * zoomFactorX_JS : -FlatShoulderPos[1] * zoomFactorX_JS;
	float y1 = 0.0f;
	float x2 = Pos.x * zoomFactorX_JS;
	float y2 = (Pos.y * zoomFactorY_JS) - jmlib->getImageHeight()/4 - BallRadius;

	float len = sqrt ( (x2-x1)*(x2-x1) + (y2-y1)*(y2-y1) );
	float angle = is_left ?  1.0f : -1.0f;
	float b = sin(angle) * len/2.0f;

	if (is_left) {
		drawLine(x1, y1, x2/3+b, y2/3-b);
		drawLine(x2/3+b, y2/3-b, x2, y2);
	}
	else {
		drawLine(x1, y1, x2/3+b, y2/3+b);
		drawLine(x2/3+b, y2/3+b, x2, y2);
	}
}

#endif
