/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * (C) Per Johan Groland 2000-2008, 2025-2026, Gary Briggs 2003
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

#ifndef JMLIB_JSAVER
#define JMLIB_JSAVER

#include "../jmlib.h"
#include "jugglesaver.h"
#include "js_passing.h"
#include "../diagram.h"

#include <string>
#include <vector>

// Default JuggleSaver-scale animation speed (also the UI slider default)
#define JS_SPEED_DEF 3.0f

class JuggleSaver : public JMLib {
  friend class JMLib;
  friend class JMLibWrapper;
private:
  JML_BOOL initialized;
  JML_BOOL is_juggling;
  int width_, height_;
  RENDER_STATE state;
	trackball_state* trackball;
  float fixedFrameRate;      // > 0 pins dt to 1/fps (deterministic test stepping)
  unsigned lastFrameTime;    // wall clock of previous frame, microseconds
  JML_BOOL haveLastFrameTime;
  float SpinSpeed;
  float TranslateSpeed;
  float SavedSpinSpeed;
  float SavedTranslateSpeed;
  JML_BOOL spin;
  float JuggleSpeed;
  JML_CHAR* pattern;  // The current pattern
  JML_CHAR* siteswap; // The current siteswap
  JML_CHAR* pattname; // The name of the current pattern
  PASSING_PATTERN* passing;  // the pattern as written, when in a passing or sync notation
  JML_CHAR* rowText[JS_MAX_JUGGLERS];  // each juggler's part of it
  JML_CHAR* sharedSite;     // a four-handed site with its J<n>: prefix
  Diagram diagram;
  void clearPassing();
  const PASSING_TOKEN* currentToken(int row);
  static const JML_CHAR *possible_styles[];

  JML_BOOL applyPattern();

  // Smooth changes: a pattern set while another plays is juggled into, by a transition of its own
  // (ExpandChange) that then hands over to it
  JML_BOOL smoothChanges;
  JML_BOOL changeArmed;        // the next pattern set may be juggled into (the wrapper says so)
  PATTERN_INFO* changeFrom;    // the pattern playing when it was set, and its time
  float changeFromTime;
  std::string playingSite;     // the site state.pPattern juggles
  std::string changeFromSite;
  std::vector<signed char> playingStyle;  // the style rows it was set up with
  std::vector<signed char> changeFromStyle;
  std::vector<signed char> changeToStyle;
  PATTERN_INFO* changeTo;      // while the transition plays: the pattern it hands over to
  float changeDone;            // when it does, and that pattern's time then
  float changeToTime;
  float changeStarted;         // from when it juggles that pattern's throws
  JML_BOOL beginChange(PATTERN_INFO* from);
  void finishChange();
  void dropChange();

  JuggleSaver();
public:
  ~JuggleSaver();

  virtual void initialize();
  void reInitialize();
  virtual void shutdown();

  virtual engine_t getType() { return JUGGLING_ENGINE_JUGGLESAVER; }

  virtual void render();

  virtual JML_BOOL setPattern(const JML_CHAR* name, const JML_CHAR* site, JML_FLOAT hr = HR_DEF, JML_FLOAT dr = DR_DEF);
  virtual JML_BOOL setPattern(const JML_CHAR* site) { return setPattern(site, site); }
  virtual JML_BOOL setStyle(const JML_CHAR* name, JML_UINT8 length, const JML_INT8* data, JML_INT32 offset = 0) { return TRUE; }
  virtual JML_BOOL setStyle(const JML_CHAR* name) { return TRUE; }
  virtual JML_BOOL setPatternAndStyle(JML_CHAR* name, JML_CHAR* site, JML_CHAR* styleName, JML_FLOAT hr = HR_DEF, JML_FLOAT dr = DR_DEF)
    { return setPattern(name, site, hr, dr); }
  virtual JML_CHAR **getStyles(void);
  virtual JML_INT32 numStyles();
  virtual void setPatternDefault(void);
  virtual void setStyleDefault(void) {}

  virtual void setHR(JML_FLOAT HR) {}
  virtual JML_FLOAT getHR() { return HR_DEF; }
  virtual void setDR(JML_FLOAT DR) {}
  virtual JML_FLOAT getDR() { return HR_DEF; }

  virtual JML_INT32 numBalls(void);
  virtual JML_INT32 numJugglers(void);
  virtual JML_BOOL isFeed(void);
  virtual void setFeedWidth(JML_INT32 width);
  virtual void setCameraOffset(JML_FLOAT deltaX, JML_FLOAT deltaY) { SetCameraOffset(&state, deltaX, deltaY); }
  virtual void setCameraCentre(JML_BOOL fixed, JML_FLOAT height) {
    SetCameraCentre(fixed, height);
    SetCameraOffset(&state, 0.0f, 0.0f);
  }

  virtual void setScalingMethod(JML_INT32 scalingMethod) {}

  virtual void startJuggle(void);
  virtual void stopJuggle(void);
  virtual void togglePause(void);
  virtual void setPause(JML_BOOL pauseOn = true);
  virtual JML_INT32  getStatus(void);

  virtual JML_INT32 doJuggle(void);
  virtual void setFixedFrameRate(float fps);

  virtual JML_BOOL setWindowSize(JML_INT32 width, JML_INT32 height);
  virtual void     setWindowSizeDefault() { setWindowSize(480, 400); }
  virtual void setMirror(JML_BOOL mir = true) {}

  virtual const JML_CHAR* getSite(void);
  virtual const JML_CHAR* getPattName(void) { return pattname; }
  virtual const JML_CHAR* getStyle(void) { return "Normal"; }

  virtual JML_INT32 getImageWidth();
  virtual JML_INT32 getImageHeight();

  virtual void speedUp(void);
  virtual void speedDown(void);
  virtual void speedReset(void);
  virtual void setSpeed(float s);
  virtual float speed(void);

  virtual JML_INT32 getSiteposStart(void);
  virtual JML_INT32 getSiteposStop(void);
  virtual JML_INT32 getSiteposLen(void);
  virtual JML_INT32 numSiteRows(void);
  virtual const JML_CHAR* getRowSite(JML_INT32 row);
  virtual JML_INT32 getRowSiteposStart(JML_INT32 row);
  virtual JML_INT32 getRowSiteposStop(JML_INT32 row);
  virtual JML_INT32 getiterations(void) { return 0; } // fixme
  virtual JML_BOOL getDiagram(Diagram* diagram);
  virtual JML_FLOAT getDiagramTime(void);
  virtual JML_INT32 getDiagramObjects(DiagramObject* objects, JML_INT32 max);
  virtual JML_INT32 getShownThrows(JML_FLOAT* beats, JML_INT32* jugglers, JML_INT32* hands, JML_INT32 max);
  virtual JML_INT32 getBallRadius(void);
	virtual JML_BOOL isValidPattern(const char* patt);

	// camera placement functionality
	virtual void trackballStart(JML_INT32 x, JML_INT32 y);
	virtual void trackballTrack(JML_INT32 x, JML_INT32 y);
	virtual void trackballMousewheel(JML_INT32 percent, JML_BOOL horizontal = false);
	virtual void resetCamera();
	virtual void orbitCamera(JML_FLOAT deltaNormX, JML_FLOAT deltaNormY);
	virtual void zoom(float zoom);
	virtual void resetZoom();
	virtual float getZoom();
	virtual void move(float deltaX, float deltaY);
  virtual void toggleAutoRotate();
  virtual void setAutoRotate(JML_BOOL on);
  virtual void setAutoRotate(JML_BOOL on, JML_FLOAT spinSpeed, JML_FLOAT translateSpeed);

  virtual void setRenderingMode(rendering_t mode) {}
  virtual rendering_t getRenderingMode() { return RENDERING_OPENGL_3D; }

  RENDER_STATE* getState() { return &state; }

  void setSmoothChanges(JML_BOOL on) { smoothChanges = on; }
  // The patterns set until the next settleChange may be juggled into from the one playing
  void armChange() { changeArmed = smoothChanges; }
  JML_BOOL isChangeArmed() { return changeArmed && state.pPattern != NULL; }
  // Juggles into the pattern set since the last call (Show: JuggleSaver is the engine shown), or
  // cuts to it
  void settleChange(JML_BOOL show);
  // A transition into the pattern set is playing
  JML_BOOL changing() { return changeTo != NULL; }
  // The time in the pattern set that the one playing is at: during a transition, once it juggles that
  // pattern's throws; false before
  JML_BOOL targetTime(float* pTime) {
    if (changeTo != NULL && state.Time < changeStarted) return FALSE;
    *pTime = changeTo != NULL ? changeToTime + (state.Time - changeDone) : state.Time;
    return TRUE;
  }
};

#endif // JMLIB_JSAVER
