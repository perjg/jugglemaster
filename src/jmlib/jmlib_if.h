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

#ifndef JMLIB_IF_H
#define JMLIB_IF_H

// Juggling engine
enum engine_t {
  JUGGLING_ENGINE_JUGGLEMASTER = 0,
  JUGGLING_ENGINE_JUGGLESAVER
};

// Rendering engine
enum rendering_t {
  RENDERING_NONE = 0,  // no internal rendering done
  RENDERING_OPENGL_2D, // OpenGL 2D rendering
  RENDERING_OPENGL_3D, // OpenGL rendering using the JuggleSaver rendering engine
};

// Object types
enum object_type_t {
  OBJECT_TYPE_DEFAULT = 0,  // Balls for JuggleMaster, pattern default for JuggleSaver
  OBJECT_TYPE_BALL,
  OBJECT_TYPE_CLUB,
  OBJECT_TYPE_RING,
  OBJECT_TYPE_MIXED,
  OBJECT_TYPE_RANDOM,
  OBJECT_TYPE_FISH,  // clubs drawn as fish, whatever the clubs' style
};

// A kind's style (setObjectStyle) that is picked again for each pattern, the same for every object of the kind
#define OBJECT_STYLE_RANDOM 0

class JuggleMaster;
class JuggleSaver;
class JMLibWrapper;
struct Diagram;
struct DiagramObject;

// The JMLib base class / interface
class JMLib {
public:
  // Create an instance of JMLib that can switch automatically
  // between the JuggleMaster and JuggleSaver engine
  static JMLib* alloc();
  // Create an instance of JMLib that supports JuggleMaster only
  static JMLib* alloc_JuggleMaster();
  // Create an instance of JMLib that supports JuggleSaver only
  static JMLib* alloc_JuggleSaver();

  // Publicly accessible attributes.
  // These logically belong in the JuggleMaster class, but are added here for
  // backward compatibility
  struct arm ap;
  struct ball rhand,lhand;
  struct hand handpoly;
  struct ball b[BMAX];

  JML_INT32 dpm;
  JML_INT32 gx_max, gx_min, gy_max, gy_min;
  JML_INT32 imageWidth, imageHeight;
  // read-write
  JML_INT32 status;
  //--------------

  // error callback support
  void (*mCallback)(void *, JML_CHAR *);
  void *mUData;
  ERROR_CALLBACK* cb;
  JML_BOOL use_cpp_callback;

  virtual void setErrorCallback(ERROR_CALLBACK* _cb) {
    cb = _cb;
  }

  virtual void setErrorCallback(void *aUData, void (*aCallback)(void *, JML_CHAR *)) {
    mUData = aUData;
    use_cpp_callback = 1;
    mCallback = aCallback;
  }

  virtual void error(JML_CHAR* msg) {
    if(use_cpp_callback) {
      if(mCallback != NULL) {
        mCallback(mUData, msg);
      }
    }
    else if(cb != NULL) {
      cb(msg);
    }
  }
  // END error callback support

  virtual ~JMLib() {}

  /** Initialize the rendering engine.
   * For JuggleMaster class instances, this has no effect.
   * Should be called after an OpenGL rendering surface has been initialized
   */
  virtual void initialize() = 0;

  /** Shutdown */
  virtual void shutdown() = 0;

  /* Get the currently active juggling engine */
  virtual engine_t getType() = 0;

  /** For JMLibWrapper: juggle the current pattern with the given engine, keeping the style.
   * Returns whether that engine is juggling it now; it is unchanged if the engine can't juggle it. */
  virtual JML_BOOL setEngine(engine_t engine) { return getType() == engine; }

  /** For JMLibWrapper: whether both engines juggle the current pattern */
  virtual JML_BOOL canSwitchEngine() { return false; }

  /** For JMLibWrapper: the engine setPattern picked for the current pattern */
  virtual engine_t getPatternEngine() { return getType(); }

  /** Render the current frame.
   * For JuggleMaster class instances, this has no effect.
   */
  virtual void render() {}

  /** Set the current pattern to be juggled.
   * @param name  Name of the pattern. Can be any valid string
   * @param site  The siteswap to juggle.
   *   For JuggleMaster class instances, this must be be a valid siteswap.
   *   For JuggleSaver class instances, this must be a valid jugglesaver pattern or vanilla siteswap
   *   For JMLibWrapper class instances, any valid siteswap or jugglesaver pattern is accepted
   * @param hr Height ratio, ignored for JuggleSaver
   * @param dr Dwell ratio, ignored for JuggleSaver
   *
   * For JMLibWrapper instances:
   * Any valid siteswap is rendered using the JuggleMaster engine. If site is not a valid siteswap
   * but a valid JuggleSaver pattern, it will be rendered using the JuggleSaver engine.
   *
   * To juggle a pattern both engines take with JuggleSaver, call setEngine after setPattern
   */
  virtual JML_BOOL setPattern(const JML_CHAR* name, const JML_CHAR* site, JML_FLOAT hr = HR_DEF, JML_FLOAT dr = DR_DEF) = 0;
  virtual JML_BOOL setPattern(const JML_CHAR* site) = 0;

  /** Set the style of the currently juggled pattern.
   * @param name   Name of the style
   * @param length Length of the style
   * @param data   Data of the style
   * @param offset offset into the data array
   *
   * A JuggleMaster style contains of a set of quadruplets. length is the amount
   * of such quadruplets
   * For instance, the normal style is: { 13, 0, 4, 0 }. To set this style, length = 1
   *
   * JuggleSaver ignores styles; JMLibWrapper gives the style to both engines.
   */
  virtual JML_BOOL setStyle(const JML_CHAR* name, JML_UINT8 length, const JML_INT8* data, JML_INT32 offset = 0) = 0;

  /** Set a built-in style for the currently juggled pattern.
   * Supported styles are: Normal, Reverse, Shower, Mills Mess, Center, Windmill, Random
   * and JuggleSaver.
   *
   * JuggleSaver ignores styles.
   *
   * For JMLibWrapper: the style applies to both engines; JuggleSaver juggles Normal its own
   * way. The name "JuggleSaver" is not a style but setEngine(JUGGLING_ENGINE_JUGGLESAVER), as
   * older links and saved patterns use it.
   */
  virtual JML_BOOL setStyle(const JML_CHAR* name) = 0;

  /** Get an array containing all built-in styles */
  virtual JML_CHAR **getStyles(void) = 0;
  /** Get the number of available built-in styles */
  virtual JML_INT32 numStyles() = 0;
  /** Set the default pattern */
  virtual void setPatternDefault(void) = 0;
  /** Set the default style */
  virtual void setStyleDefault(void) = 0;

  /** Set height ratio. Ignored for JuggleSaver */
  virtual void setHR(JML_FLOAT HR) = 0;
  /** Get the current height ratio */
  virtual JML_FLOAT getHR() = 0;
  /** Set dwell ratio. Ignored for JuggleSaver */
  virtual void setDR(JML_FLOAT DR) = 0;
  /** Get the current dwell ratio */
  virtual JML_FLOAT getDR() = 0;

  /** Get the amount of items in the current pattern */
  virtual JML_INT32 numBalls(void) = 0;

  /** Get the number of jugglers passing the current pattern (JuggleSaver only) */
  virtual JML_INT32 numJugglers(void) { return 1; }

  /** Whether the current pattern is a feed, and how far apart the jugglers being fed stand (JuggleSaver only) */
  virtual JML_BOOL isFeed(void) { return FALSE; }
  virtual void setFeedWidth(JML_INT32 width) {}

  /** Set the scaling method to use. JuggleMaster only.
   * SCALING_METHOD_CLASSIC - The default scaling in JuggleMaster. Gives good results in general, but
   *   works poorly for small screen resolutions (below aprox. 320x320). When resizing the screen,
   *   the current pattern will be reset.
   * SCALING_METHOD_DYNAMIC - More intelligent scaling that makes sure all objects stay inside the screen
   *   for most patterns. Supports resizing the screen without resetting the current pattern.
   *
   * Most platforms should use SCALING_METHOD_DYNAMIC.
   * SCALING_METHOD_CLASSIC is for slow platforms (especially platforms with slow floating point performance)
   * or for platforms that implement their own scaling.
   *
   * Only valid for instances of JuggleMaster. No effect for JuggleSaver and JMLibWrapper
   */
  virtual void setScalingMethod(JML_INT32 scalingMethod) {}

  /** Start juggling */
  virtual void startJuggle(void) = 0;
  /** Stop juggling. Call this before changing pattern or style */
  virtual void stopJuggle(void) = 0;
  virtual void togglePause(void) = 0;
  virtual void setPause(JML_BOOL pauseOn = true) = 0;
  virtual JML_INT32  getStatus(void) = 0;

  /** Perform a juggling step.
   * This is the core juggling function that should be called regularily
   * on a timer.
   *
   * JuggleMaster:
   * The juggling animation proceeds one step each time doJuggle is called.
   * It is the responsibility of the calling application to adjust the timing
   * to acheive the desired frame rate.
   *
   * JuggleSaver and JMLibWrapper:
   * Timing is controlled internally. The calling application can call doJuggle
   * at a fixed rate (typically the maximum desired frame rate). Timing is controlled
   * through the set/getSpeed functions only.
   *
   * By turning on the define JUGGLEMASTER_NEW_TIMING, instances of JuggleMaster will
   * also use internal timing. This define has no effect for instances of JuggleSaver
   * or JMLibWrapper
   */
  virtual JML_INT32 doJuggle(void) = 0;

  /** Pins the animation clock so each doJuggle advances a deterministic amount
   * (for reproducible test frames). 0 restores wall-clock timing. */
  virtual void setFixedFrameRate(float fps) {}

  /** Sets the window size. This should be called every time the window used for rendering
   * changes size. */
  virtual JML_BOOL setWindowSize(JML_INT32 width, JML_INT32 height) = 0;

  /** Sets the window size to (480,400) which is the default JuggleMaster window size. */
  virtual void     setWindowSizeDefault() { setWindowSize(480, 400); }

  /** Set mirroring on/off. With mirroring on, the entire pattern is mirrored.
   * JuggleSaver ignores mirroring */
  virtual void setMirror(JML_BOOL mir = true) = 0;

  /** Returns the current siteswap (or pattern) */
  virtual const JML_CHAR* getSite(void) = 0;
  /** Returns the name of the current pattern */
  virtual const JML_CHAR* getPattName(void) = 0;
  /** Returns the name of the current style */
  virtual const JML_CHAR* getStyle(void) = 0;

  /** Gets the current window width */
  virtual JML_INT32 getImageWidth() = 0;
  /** Gets the current window height */
  virtual JML_INT32 getImageHeight() = 0;

  /** Speed adjustment */
  virtual void speedUp(void) = 0;
  virtual void speedDown(void) = 0;
  virtual void speedReset(void) = 0;
  virtual void setSpeed(float s) = 0;
  virtual float speed(void) = 0;

  /** Gets the position of the active throw.
   * Use these functions to implement highlighting of the current throw */
  virtual JML_INT32 getSiteposStart(void) = 0;
  virtual JML_INT32 getSiteposStop(void) = 0;
  virtual JML_INT32 getSiteposLen(void) = 0;

  /** A passing pattern written per juggler ("4.5p 3 3") shows one row per
   * juggler, each with its own active throw; anything else is one row, the site. */
  virtual JML_INT32 numSiteRows(void) { return 1; }
  virtual const JML_CHAR* getRowSite(JML_INT32 row) { return getSite(); }
  virtual JML_INT32 getRowSiteposStart(JML_INT32 row) { return getSiteposStart(); }
  virtual JML_INT32 getRowSiteposStop(JML_INT32 row) { return getSiteposStop(); }

  /** While a routine plays: the part of its text being juggled, and in it each juggler's throw (empty
   * where there is none, as in a transition); the active throw is the first juggler's, or the part
   * when there is none. Empty for anything else. */
  virtual JML_INT32 getPartStart(void) { return 0; }
  virtual JML_INT32 getPartStop(void) { return 0; }
  virtual JML_INT32 getPartThrowStart(JML_INT32 juggler) { return 0; }
  virtual JML_INT32 getPartThrowStop(JML_INT32 juggler) { return 0; }

  /** The current pattern as a ladder/causal diagram (diagram.h), and where the
   * animation is on its clock: beats into the period. */
  virtual JML_BOOL getDiagram(Diagram* diagram) { return FALSE; }
  virtual JML_FLOAT getDiagramTime(void) { return 0.0f; }
  /** The objects as they are juggled now (up to max); returns how many. Colours are left to the caller. */
  virtual JML_INT32 getDiagramObjects(DiagramObject* objects, JML_INT32 max) { return 0; }
  /** The throw each object shows now (up to max objects, by the engine's object number): the one it is on,
   * or once caught the one it makes next; its beats, and the juggler and hand (0 right, 1 left) that make it.
   * Returns how many. */
  virtual JML_INT32 getShownThrows(JML_FLOAT* beats, JML_INT32* jugglers, JML_INT32* hands, JML_INT32 max) { return 0; }

  /** Gets ball radius */
  virtual JML_INT32 getBallRadius(void) = 0;

  /** Checks if patt is a valid pattern
   * JuggleMaster: Any valid siteswap is ok
   * JuggleSaver: Any valid JuggleSaver pattern that contains a valid vanilla siteswap
   * JMLibWrapper: Any valid JuggleMaster or JuggleSaver pattern
   */
	virtual JML_BOOL isValidPattern(const char* patt) = 0;

  /** Rendering functions
   * Currently valid for OpenGL rendering when using JMLibWrapper and JuggleSaver
   * For JuggleMaster, these functions have no effect.
   */

	/** Camera placement functionality */
	virtual void trackballStart(JML_INT32 x, JML_INT32 y) {}
	virtual void trackballTrack(JML_INT32 x, JML_INT32 y) {}
	virtual void trackballMousewheel(JML_INT32 percent, JML_BOOL horizontal = false) {}
	virtual void resetCamera() {}
	virtual void setCameraAngle(JML_FLOAT spinAngle, JML_FLOAT translateAngle = 0.0f, JML_FLOAT elevation = 0.0f) {}
	/** Pans the camera to a fixed offset (as move() does relatively) */
	virtual void setCameraOffset(JML_FLOAT deltaX, JML_FLOAT deltaY) {}
	// The camera looks at the given height when fixed, else at the middle of what it frames
	virtual void setCameraCentre(JML_BOOL fixed, JML_FLOAT height) {}
	virtual void orbitCamera(JML_FLOAT deltaNormX, JML_FLOAT deltaNormY) {}
	virtual void zoom(float zoom) {}
	virtual void resetZoom() {}
	virtual float getZoom() { return 0.0f; }
	virtual void move(float deltaX, float deltaY) {}
  virtual void toggleAutoRotate() {}
  virtual void setAutoRotate(JML_BOOL on) {}
  virtual void setAutoRotate(JML_BOOL on, JML_FLOAT spinSpeed, JML_FLOAT translateSpeed) {}
  virtual JML_BOOL getAutoRotate() { return true; }
  /** Whether a new pattern is juggled into from the one playing (JuggleSaver), not cut to */
  virtual void setSmoothChanges(JML_BOOL on) {}
  virtual JML_BOOL getSmoothChanges() { return false; }

  /** Camera save and load support
   * Reserved future functionality: Not implemented yet
   */
  virtual camera* getCamera() { return NULL; }
  virtual void setCamera(camera* cam) {}
  virtual JML_BOOL setPattern(JML_CHAR* name, JML_CHAR* site, camera* cam, JML_FLOAT hr = HR_DEF, JML_FLOAT dr = DR_DEF) { return FALSE; }

  /** Set the rendering mode. Only valid for JMLibWrapper.
   * Use to toggle between 3D and classic 2D rendering
   */
  virtual void setRenderingMode(rendering_t mode) {}

  /** Get the current rendering mode. Only valid for JMLibWrapper. */
  virtual rendering_t getRenderingMode() { return RENDERING_NONE; }

  /** Toggle render mode between 2D and 3D. No effect if rendering mode is RENDERING_NONE. Only valid for JMLibWrapper. */
  virtual void toggleRenderingMode() {}

  /** Set the objects to juggle.
   * OBJECT_TYPE_DEFAULT: JuggleMaster, select object type by random
   *                      JuggleSaver, use whatever is specified in the pattern
   * OBJECT_TYPE_BALL: Balls
   * OBJECT_TYPE_CLUB: Clubs
   * OBJECT_TYPE_RING: Rings
   * OBJECT_TYPE_MIXED: Mixed objects
   *
   * This function switches the objects used immediately, even in the middle of a pattern
   */
  virtual void setObjectType(object_type_t type) {}

  virtual object_type_t getObjectType() { return OBJECT_TYPE_DEFAULT; }

  /*
   * How the objects of a kind (OBJECT_BALL, OBJECT_CLUB or OBJECT_RING in jugglesaver.h) look, whatever
   * chose them: OBJECT_STYLE_RANDOM or one of the kind's styles from 1 (jm_set_object_style)
   */
  virtual void setObjectStyle(int kind, int style) {}

  virtual int getObjectStyle(int kind) { return OBJECT_STYLE_RANDOM; }

  /*
   * Before a new pattern is set: it has no object style of its own, and random styles and decorations are
   * picked again
   */
  virtual void newPattern() {}

  /*
   * The style a library pattern gives its objects of the style's kind while that kind's style is random
   * (its objectStyle, jm_set_pattern_object_style); NULL for none
   */
  virtual void setPatternObjectStyle(const JML_CHAR* style) {}

  // The kinds of object juggled now, as bits 1 << OBJECT_BALL, OBJECT_CLUB and OBJECT_RING
  virtual int getObjectKinds() { return 0; }

  /*
   * How clubs and fish are decorated, whatever chose them: DECORATION_XX (jugglesaver.h), or
   * DECORATIONS for a random decoration, the same for every club
   */
  virtual void setClubDecoration(int decoration) {}

  virtual int getClubDecoration() { return 0; }
};

#endif
