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

#ifndef JMLIB_WRAPPER_H
#define JMLIB_WRAPPER_H

#include "jugglesaver/jugglesaver.h"
#include "jugglesaver/routine.h"

#include <string>
#include <vector>

#ifdef GLFONT_SUPPORT
#include "glfont/glfont.h"
#endif

class JMFlatOpenGL;

class JMLibWrapper : public JMLib {
  friend class JMLib;
private:
  JuggleMaster* jm;
  JuggleSaver* js;
  JMLib* active;
  JMFlatOpenGL* jm_flat;

  rendering_t render_mode;

  JMLibWrapper();

  // OpenGL coordinates for JuggleMaster
  JUGGLEMASTER_RENDER_STATE jmState;
  // Where jmState.paths points while the trails show
  std::vector<FLIGHT_PATH> flightPaths;
	trackball_state* trackball;

  float ballRadius;
  float zoomFactorX, zoomFactorY;
  float baseZoffset;

  int imageWidth, imageHeight;

  float fixedFrameRate;      // > 0 pins dt to 1/fps (deterministic test stepping)
  unsigned lastFrameTime;    // wall clock of previous frame, microseconds
  JML_BOOL haveLastFrameTime;
  float SpinSpeed;
  float TranslateSpeed;
  float SavedSpinSpeed;
  float SavedTranslateSpeed;
  JML_BOOL spin;
  float JuggleSpeed;
  JML_CHAR* currentPattern;
  JML_CHAR* currentName;
  // The current pattern's height and dwell ratios (JuggleMaster's #HR and #DR)
  JML_FLOAT currentHr, currentDr;

  // The style asked for: a built-in one by name, or one with its data
  std::string styleName;
  std::vector<JML_INT8> styleData;
  // While JuggleMaster juggles a JuggleSaver site: where the site places its throws, as the style
  // Normal plays, and the type of each of its objects, by JuggleMaster ball
  std::vector<JML_INT8> siteStyle;
  std::vector<int> siteObjectTypes;
  void matchSiteObjectTypes(const JML_CHAR* site);
  JML_BOOL userMirror;

  // While a routine plays: its text, as currentPattern keeps it, expanded into the site JuggleSaver juggles
  bool inRoutine;
  JML_BOOL smoothChanges;
  // A change JuggleSaver may juggle into from what it shows (see JuggleSaver::armChange)
  void armChange();
  Routine routine;
  const JML_CHAR* jugglerSite() const { return inRoutine ? routine.Site.c_str() : currentPattern; }
  // The part of the routine's text being juggled, and the routine's beat
  const RoutinePart* routinePart(int* pBeat = NULL);
  // Where juggler's throw is in the routine's text, when there is one
  bool routineThrow(int juggler, int* pStart, int* pStop);
  JML_BOOL setSite(const JML_CHAR* name, const JML_CHAR* site, JML_FLOAT hr, JML_FLOAT dr);

  // Sets the style asked for in JuggleMaster (or the site's own throws for Normal) and JuggleSaver
  void applyStyle();
  void reloadJuggleSaver();
  // JuggleMaster starts with the hand JuggleSaver starts with
  void matchStartHand();

  JML_CHAR getHighestThrow(JML_CHAR* site, bool is_sss);
  void doCoordTransform(bool flipY = true, bool centerOrigin = false);
  // The object colouring's colours for this frame (render_common.h)
  void updateShownColours();

  bool firstFrame;
  static const JML_CHAR *possible_styles[]; // Contains list of all possible styles

  int randomObjectType; // for default object type
  object_type_t objectType;
  // Pattern-parsed object types and looks, snapshotted before any override so that
  // OBJECT_TYPE_DEFAULT can restore them without re-setting the pattern
  std::vector<int> originalObjectTypes, originalObjectLooks;
  void captureOriginalObjectTypes();
  // Each kind's style (by OBJECT_BALL, OBJECT_CLUB and OBJECT_RING): OBJECT_STYLE_RANDOM or a style number
  int objectStyles[4];
  // The style a library pattern gives its objects of a kind while that kind's style is random; patternStyleKind
  // is OBJECT_DEFAULT for none
  int patternStyleKind, patternStyle;
  // The pick among each kind's styles for a random style, and among the decorations for a random decoration,
  // the same for every object and kept until the pattern changes
  int randomStyles[4], randomDecoration;
  int clubDecoration;
  // The decoration (DECORATION_XX) the objects take for the decoration chosen
  int getDecoration();
  // The type (OBJECT_XX) and look (LOOK_XX) object i takes for an object type chosen
  void getObjectTypeEx(object_type_t choice, int i, int* pType, int* pLook);
  // The type and look an object of a type takes in its kind's style
  void applyObjectStyle(int* pType, int* pLook);

#ifdef GLFONT_SUPPORT
  GLFONT glFont;
  void renderFont();
#endif

public:
  ~JMLibWrapper();
  // JuggleMaster's built-in styles, which a routine's segments may name
  static void registerRoutineStyles();
  virtual void initialize();
  virtual void shutdown();

  virtual engine_t getType();
  virtual JML_BOOL setEngine(engine_t engine);
  virtual JML_BOOL canSwitchEngine();
  virtual engine_t getPatternEngine();

  //virtual rendering_t getRenderingType() = 0;
  //virtual void setRenderingType(rendering_t r) = 0;

  virtual void render();

  virtual JML_BOOL setPattern(const JML_CHAR* name, const JML_CHAR* site, JML_FLOAT hr = HR_DEF, JML_FLOAT dr = DR_DEF);
  virtual JML_BOOL setPattern(const JML_CHAR* site) { return setPattern(site, site); }
  virtual JML_BOOL setStyle(const JML_CHAR* name, JML_UINT8 length, const JML_INT8* data, JML_INT32 offset = 0);
  virtual JML_BOOL setStyle(const JML_CHAR* name);
  virtual JML_CHAR **getStyles(void);
  virtual JML_INT32 numStyles();
  virtual void setPatternDefault(void);
  virtual void setStyleDefault(void);

  virtual void setHR(JML_FLOAT HR);
  virtual JML_FLOAT getHR();
  virtual void setDR(JML_FLOAT DR);
  virtual JML_FLOAT getDR();

  virtual JML_INT32 numBalls(void);
  virtual JML_INT32 numJugglers(void);
  virtual JML_BOOL isFeed(void);
  virtual void setFeedWidth(JML_INT32 width);

  virtual void startJuggle(void);
  virtual void stopJuggle(void);
  virtual void togglePause(void);
  virtual void setPause(JML_BOOL pauseOn = true);
  virtual JML_INT32  getStatus(void);

  virtual JML_INT32 doJuggle(void);
  virtual void setFixedFrameRate(float fps);

  virtual JML_BOOL setWindowSize(JML_INT32 width, JML_INT32 height);
  virtual void setMirror(JML_BOOL mir = true);

  virtual const JML_CHAR* getSite(void);
  virtual const JML_CHAR* getPattName(void);
  virtual const JML_CHAR* getStyle(void);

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
  virtual JML_INT32 numSiteRows(void) { return inRoutine ? 1 : active->numSiteRows(); }
  virtual const JML_CHAR* getRowSite(JML_INT32 row) { return inRoutine ? getSite() : active->getRowSite(row); }
  virtual JML_INT32 getRowSiteposStart(JML_INT32 row) {
    return inRoutine ? getSiteposStart() : active->getRowSiteposStart(row);
  }
  virtual JML_INT32 getRowSiteposStop(JML_INT32 row) {
    return inRoutine ? getSiteposStop() : active->getRowSiteposStop(row);
  }
  virtual JML_INT32 getPartStart(void);
  virtual JML_INT32 getPartStop(void);
  virtual JML_INT32 getPartThrowStart(JML_INT32 juggler);
  virtual JML_INT32 getPartThrowStop(JML_INT32 juggler);
  virtual JML_BOOL getDiagram(Diagram* diagram) { return active->getDiagram(diagram); }
  virtual JML_FLOAT getDiagramTime(void) { return active->getDiagramTime(); }
  virtual JML_INT32 getDiagramObjects(DiagramObject* objects, JML_INT32 max) {
    return active->getDiagramObjects(objects, max);
  }
  virtual JML_INT32 getShownThrows(JML_FLOAT* beats, JML_INT32* jugglers, JML_INT32* hands, JML_INT32 max) {
    return active->getShownThrows(beats, jugglers, hands, max);
  }
  virtual JML_INT32 getBallRadius(void);
	virtual JML_BOOL isValidPattern(const char* patt);

	// camera placement functionality
	virtual void trackballStart(JML_INT32 x, JML_INT32 y);
	virtual void trackballTrack(JML_INT32 x, JML_INT32 y);
	virtual void trackballMousewheel(JML_INT32 percent, JML_BOOL horizontal = false);
	virtual void resetCamera();
	virtual void setCameraAngle(JML_FLOAT spinAngle, JML_FLOAT translateAngle = 0.0f, JML_FLOAT elevation = 0.0f);
	virtual void setCameraOffset(JML_FLOAT deltaX, JML_FLOAT deltaY);
	virtual void setCameraCentre(JML_BOOL fixed, JML_FLOAT height);
	virtual void orbitCamera(JML_FLOAT deltaNormX, JML_FLOAT deltaNormY);
	virtual void zoom(float zoom);
	virtual void resetZoom();
	virtual float getZoom();
	virtual void move(float deltaX, float deltaY);
  virtual void toggleAutoRotate();
  virtual void setAutoRotate(JML_BOOL on);
  virtual void setAutoRotate(JML_BOOL on, JML_FLOAT spinSpeed, JML_FLOAT translateSpeed);
  virtual JML_BOOL getAutoRotate() { return spin; }
  virtual void setSmoothChanges(JML_BOOL on);
  virtual JML_BOOL getSmoothChanges() { return smoothChanges; }

  // misc rendering functionality
  virtual void setRenderingMode(rendering_t mode);
  virtual rendering_t getRenderingMode();
  virtual void toggleRenderingMode();

  virtual void setObjectType(object_type_t type);
  virtual object_type_t getObjectType();
  virtual void setObjectStyle(int kind, int style);
  virtual int getObjectStyle(int kind);
  virtual void newPattern();
  virtual void setPatternObjectStyle(const JML_CHAR* style);
  virtual int getObjectKinds();
  // How clubs are decorated: DECORATION_XX, or JM_DECORATION_RANDOM
  virtual void setClubDecoration(int decoration);
  virtual int getClubDecoration();
  void applyObjectTypeOverride();
};

#endif
