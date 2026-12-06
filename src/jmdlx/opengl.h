/*
 * JMDeluxe - Portable JuggleMaster based on wxWindows
 * (C) Per Johan Groland 2002-8, Gary Briggs 2003
 *
 * JuggleMaster is  free software; you can redistribute  it and/or modify
 * it under the  terms of the GNU General  Public License as published
 * by the Free  Software Foundation; either version 2  of the License,
 * or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT  ANY  WARRANTY;  without   even  the  implied  warranty  of
 * MERCHANTABILITY or  FITNESS FOR A PARTICULAR PURPOSE.   See the GNU
 * General Public License for more details.
 */

#ifndef OPENGL_H
#define OPENGL_H

#include <wx/wx.h>
#include "../jmlib/jmlib.h"
#include "../jmlib/jugglesaver/jmlib_jsaver.h"

// OpenGL
#if !wxUSE_GLCANVAS
    #error "OpenGL required: set wxUSE_GLCANVAS to 1 and rebuild wxWidgets library"
#endif

#include <wx/glcanvas.h>

class JMFrame;

class JMOpenGLCanvas : public wxGLCanvas {
public:
  JMOpenGLCanvas(JMFrame* parent, JMLib *j);
  ~JMOpenGLCanvas();

  void OnPaint(wxPaintEvent &event);
  void OnEraseBackground(wxEraseEvent& event);
  void OnSize(wxSizeEvent &event);
  void OnLMouseDown(wxMouseEvent &event);
  void OnLMouseUp(wxMouseEvent &event);
  void OnRMouseDown(wxMouseEvent &event);
  void OnLMouseDClick(wxMouseEvent& event);
  void OnMouseMove(wxMouseEvent& event);
  void OnMouseWheel(wxMouseEvent& event);
  void OnKeyDown(wxKeyEvent& event);

  void setRenderMode3D();
  void setRenderModeFlat();

  void enableAutoRotate()  { jmlib->setAutoRotate(true);  }
  void disableAutoRotate() { jmlib->setAutoRotate(false); }

  void ballColors(bool on);

  void initializeGL();
  void renderNow();  // Render immediately without waiting for paint event
  void updateSiteswapDisplay();  // Update siteswap overlay text
  void setShowSiteswap(bool show) { m_showSiteswap = show; }
  // The floor and shadows; the view frames down to the floor while it shows
  void setFloor(bool on);
private:
  JMFrame* parent;
  JMLib* jmlib;
  wxGLContext* m_context;

  long cur_x;
  long cur_y;
  bool toggleRotate;
  bool m_initialized;
  bool m_showSiteswap;  // Whether to show siteswap overlay
  wxPanel* siteswapOverlayPanel;  // Panel containing siteswap overlay text widgets
  wxStaticText* siteswapBefore;    // Text before active part
  wxStaticText* siteswapActive;    // Active part (highlighted in red)
  wxStaticText* siteswapAfter;     // Text after active part

  wxPanel* cameraPresetsPanel;
  wxButton* cameraPresetButtons[5];
  void updateCameraPresetsPosition();

  void SetBallColor(int color);
  DECLARE_EVENT_TABLE()
};

bool OpenGLSupported();

#endif