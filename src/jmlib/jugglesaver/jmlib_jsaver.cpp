/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2000-2008, 2025-2026, Gary Briggs 2003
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

#ifdef JUGGLESAVER_SUPPORT

// fixme: port dofps

#include "jmlib_jsaver.h"
#include <time.h>
#include "gltrackball.h"
#include "render_common.h"
#include "routine.h"

const JML_CHAR *JuggleSaver::possible_styles[] = {
	"JuggleSaver",
};

// Constructor / Destructor
JuggleSaver::JuggleSaver()  : initialized(false), is_juggling(false), width_(480), height_(400),
  trackball(NULL), SpinSpeed(0.0f), TranslateSpeed(0.0f), SavedSpinSpeed(20.0f),
  SavedTranslateSpeed(0.0f), spin(FALSE), JuggleSpeed(JS_SPEED_DEF), pattern(NULL), siteswap(NULL),
  pattname(NULL), passing(NULL), sharedSite(NULL), smoothChanges(FALSE), changeArmed(FALSE), changeFrom(NULL),
  changeFromTime(0.0f), changeTo(NULL), changeDone(0.0f), changeToTime(0.0f), changeStarted(0.0f) {
  memset(rowText, 0, sizeof(rowText));
  // NOTE:
  // initialize cannot be called from the constructor, because it requires an OpenGL
  // context. It must be called manually after creating the OpenGL context.

  fixedFrameRate = 0.0f;
  lastFrameTime = 0;
  haveLastFrameTime = FALSE;
}

JuggleSaver::~JuggleSaver() {
  dropChange();
  if (changeFrom != NULL) {
    ReleasePatternInfo(changeFrom);
    free(changeFrom);
  }
  shutdown();
  if (pattname != NULL) { delete pattname; }
  if (pattern != NULL) { delete pattern; }
  if (siteswap != NULL) { delete siteswap; }
  clearPassing();
}

void JuggleSaver::clearPassing() {
  free(sharedSite);
  sharedSite = NULL;
  for (int j = 0; j < JS_MAX_JUGGLERS; j++) {
    free(rowText[j]);
    rowText[j] = NULL;
  }
  free(passing);
  passing = NULL;
}

void JuggleSaver::initialize() {
  if (initialized) return;

  setWindowSize(width_, height_);
  InitGLSettings(&state, FALSE);
	state.trackball = gltrackball_init();
	trackball = state.trackball;
  applyPattern();
  ResizeGL(&state, width_, height_);
  initialized = true;
}

void JuggleSaver::reInitialize() {
	trackball_state* trackball = state.trackball;

  setWindowSize(width_, height_);
  InitGLSettings(&state, FALSE);
	state.trackball = trackball;
  applyPattern();
  ResizeGL(&state, width_, height_);
  initialized = true;
}

void JuggleSaver::shutdown() {
  free(trackball);
  trackball = NULL;
  state.trackball = NULL;
}

// The style rows SetJugglingStyle set
static std::vector<signed char> CurrentStyle() {
  std::vector<signed char> rows(JS_STYLE_MAX_ROWS * 4);
  rows.resize(GetJugglingStyle(rows.data(), JS_STYLE_MAX_ROWS) * 4);
  return rows;
}

JML_BOOL JuggleSaver::applyPattern() {
  if (siteswap == NULL) setPatternDefault();
  // Use full JuggleSaver pattern (with object types) when available
  dropChange();
  SetPattern(&state, pattern ? pattern : siteswap);
  playingSite = pattern ? pattern : siteswap;
  playingStyle = CurrentStyle();
	return 1;
}

JML_BOOL JuggleSaver::setPattern(const JML_CHAR* name, const JML_CHAR* site, JML_FLOAT hr, JML_FLOAT dr) {
  if (name == NULL || site == NULL) return false;

  if (!JSValidator::validateJSPattern(const_cast<JML_CHAR*>(site))) {
    error(const_cast<JML_CHAR*>("Invalid pattern"));
    return false;
  }

  if (pattname != NULL) { delete[] pattname; }
  pattname = new JML_CHAR[strlen(name)+1];
  strcpy(pattname, name);

  if (pattern != NULL) { delete[] pattern; }
  pattern = new JML_CHAR[strlen(site)+1];
  strcpy(pattern, site);

	// get the site
	char* s = GetCurrentSite();
  if (siteswap != NULL) { delete[] siteswap; }
  siteswap = new JML_CHAR[strlen(s)+1];
  strcpy(siteswap, s);
	free(s);

  clearPassing();
  BuildJSDiagram(site, &diagram);
  int jugglers = JSValidator::jugglerCount(site);
  if (jugglers > 1) {
    size_t size = strlen(siteswap) + 8;
    sharedSite = (JML_CHAR*) malloc(size);
    snprintf(sharedSite, size, "J%d:%s", jugglers, siteswap);
  }
  passing = (PASSING_PATTERN*) malloc(sizeof(PASSING_PATTERN));
  if (ParsePassing(site, passing) && passing->Jugglers > 0) {
    for (int j = 0; j < passing->Jugglers; j++) {
      const PASSING_ROW* row = &passing->Rows[j];
      rowText[j] = strndup(site + row->TextStart, row->TextStop - row->TextStart);
    }
  }
  else {
    free(passing);
    passing = NULL;
  }

	if (initialized) {
		if (isChangeArmed() && changeFrom == NULL) {
			// kept to juggle into the new pattern from, at the next frame
			changeFrom = state.pPattern;
			changeFromTime = state.Time;
			changeFromSite = playingSite;
			changeFromStyle = playingStyle;
			state.pPattern = NULL;
		}
		dropChange();
		if (changeFrom == NULL) {
			// Recenter for the new pattern but keep the auto-rotate preference
			// (resetCamera forces it on)
			JML_BOOL prevSpin = spin;
			resetCamera();
			setAutoRotate(prevSpin);
		}
		float elev = state.CameraElev, translate = state.TranslateAngle, spinAngle = state.SpinAngle;
		SetPattern(&state, const_cast<JML_CHAR*>(site));
		playingSite = site;
		playingStyle = CurrentStyle();
		if (changeFrom != NULL) {
			state.CameraElev = elev;
			state.TranslateAngle = translate;
			state.SpinAngle = spinAngle;
		}
	}

	return true;
}

// Whether two patterns have the same objects, by type
static bool SameObjects(const PATTERN_INFO* a, const PATTERN_INFO* b) {
  if (a->Objects != b->Objects) return false;
  int counts[8] = {0};
  for (int i = 0; i < a->Objects; i++) counts[a->pObjectInfo[i].ObjectType & 7]++;
  for (int i = 0; i < b->Objects; i++) counts[b->pObjectInfo[i].ObjectType & 7]--;
  for (int c : counts) {
    if (c != 0) return false;
  }
  return true;
}

// The objects and hands take a beat and a half to move onto the new pattern's paths
#define CHANGE_BLEND_BEATS 1.5f

void JuggleSaver::settleChange(JML_BOOL show) {
  changeArmed = FALSE;
  if (changeFrom == NULL) return;
  PATTERN_INFO* from = changeFrom;
  changeFrom = NULL;
  if (!show || !is_juggling || !beginChange(from)) {
    // a cut: the new pattern from its start, the camera framing it at once
    SetCamera(&state);
  }
  ReleasePatternInfo(from);
  free(from);
}

JML_BOOL JuggleSaver::beginChange(PATTERN_INFO* from) {
  PATTERN_INFO* to = state.pPattern;
  if (to == NULL || pattern == NULL || from->Jugglers != to->Jugglers || from->Tempo != 1.0f ||
      to->Tempo != 1.0f || !SameObjects(from, to))
    return FALSE;
  int J = to->Jugglers;
  // the transition starts on an even beat (the right hands) a beat or two ahead
  int now = (int) floorf(changeFromTime / J);
  int start = now + 2 + (now & 1);
  Routine change;
  if (!ExpandChange(changeFromSite.c_str(), start, pattern, &change))
    return FALSE;

  // The new pattern takes over once the routine has juggled it long enough, at its own beat there
  // and on the same hands
  float toStart = PatternStartTime(to);
  int beat = change.SettledBeat;
  while (beat * J < toStart || (beat - change.Settled) % 2 != 0) beat += change.SettledPeriod;

  // The routine's first part is the old pattern up to the start
  int fromBeats = change.Parts[0].Beats;
  std::vector<signed char> style;
  if ((!changeFromStyle.empty() || !playingStyle.empty()) &&
      !ChangeStyle(change, changeFromStyle, start - fromBeats, playingStyle, beat - change.Settled, &style))
    return FALSE;

  int len;
  PASSING_LAYOUT layout;
  EXT_SITE_INFO* ext = ParsePatternEx(change.Site.c_str(), &len, &layout);
  if (ext == NULL) return FALSE;
  PATTERN_INFO* through = (PATTERN_INFO*) malloc(sizeof(PATTERN_INFO));
  SetJugglingStyle(style.data(), (int) style.size() / 4);
  InitPatternInfoEx(through, NULL, ext, len, &layout);
  SetJugglingStyle(playingStyle.data(), (int) playingStyle.size() / 4);
  free(ext);

  // Its time now, a whole number of double periods on (the hands stay) so every object has been
  // thrown
  float period = 2.0f * change.Beats * J;
  float t = (fromBeats - start) * J + changeFromTime;
  float shift = 0.0f;
  while (t + shift < PatternStartTime(through)) shift += period;
  t += shift;
  changeDone = change.Settled * J + shift;
  changeToTime = (float) beat * J;
  changeStarted = change.Started * J + shift;

  BlendFrom(through, t, from, changeFromTime, CHANGE_BLEND_BEATS * J);
  state.pPattern = through;
  state.Time = t;
  playingSite = change.Site;
  changeToStyle = playingStyle;
  playingStyle = style;
  changeTo = to;
  StartFramingEase();
  SetCamera(&state);
  return TRUE;
}

void JuggleSaver::finishChange() {
  PATTERN_INFO* through = state.pPattern;
  float t = changeToTime + (state.Time - changeDone);
  BlendFrom(changeTo, t, through, state.Time, CHANGE_BLEND_BEATS * changeTo->Jugglers);
  state.pPattern = changeTo;
  state.Time = t;
  changeTo = NULL;
  playingSite = pattern != NULL ? pattern : "";
  playingStyle = changeToStyle;
  ReleasePatternInfo(through);
  free(through);
  StartFramingEase();
  SetCamera(&state);
}

void JuggleSaver::dropChange() {
  if (changeTo == NULL) return;
  ReleasePatternInfo(changeTo);
  free(changeTo);
  changeTo = NULL;
}

void JuggleSaver::setPatternDefault(void) {
  setPattern("3 Cascade", "3");
}

JML_INT32 JuggleSaver::numBalls(void) {
  PATTERN_INFO* pPattern = state.pPattern;
  if (pPattern) return pPattern->Objects;
  return 0;
}

JML_BOOL JuggleSaver::isFeed(void) {
  return state.pPattern != NULL && state.pPattern->Formation == FORMATION_FEED;
}

// Sets the current feed up again so it stands at the new spacing
void JuggleSaver::setFeedWidth(JML_INT32 width) {
  if (GetFeedWidth() == width) return;
  SetFeedWidth(width);
  if (initialized && isFeed() && pattern != NULL) {
    dropChange();
    SetPattern(&state, pattern);
    playingSite = pattern;
    playingStyle = CurrentStyle();
  }
}

JML_INT32 JuggleSaver::numJugglers(void) {
  return state.pPattern != NULL ? state.pPattern->Jugglers : 1;
}

void JuggleSaver::startJuggle(void) {
  is_juggling = true;
}

void JuggleSaver::stopJuggle(void) {
  is_juggling = false;
}

void JuggleSaver::togglePause(void) {
  is_juggling = !is_juggling;
}

void JuggleSaver::setPause(JML_BOOL pauseOn) {
  is_juggling = !pauseOn;
}

JML_INT32 JuggleSaver::getStatus(void) {
  if (!initialized) return ST_NONE;
  if (is_juggling) return ST_JUGGLE;
  return ST_PAUSE;
}

void JuggleSaver::render() {
  DrawGLScene(&state);
}

JML_INT32 JuggleSaver::doJuggle(void) {
  if (!initialized) return 0;

  if (!is_juggling) {
    // Restart timing on resume so the paused span is not stepped over
    haveLastFrameTime = FALSE;
    return 0;
  }

  float dt;
  if (fixedFrameRate > 0) {
    // Pinned clock: each frame advances exactly 1/fps (deterministic tests)
    dt = 1.0f / fixedFrameRate;
  }
  else {
    struct timeval tvnow;
    unsigned now;

    # ifdef GETTIMEOFDAY_TWO_ARGS
      struct timezone tzp;
      gettimeofday(&tvnow, &tzp);
    # else
            gettimeofday(&tvnow);
    # endif

    now = (unsigned) (tvnow.tv_sec * 1000000 + tvnow.tv_usec);

    if (!haveLastFrameTime) {
      dt = 0.0f;
      haveLastFrameTime = TRUE;
    }
    else {
      dt = (now - lastFrameTime) * 1.0e-6f;
      // Clamp so stalls (background tab, debugger) don't cause catch-up bursts
      if (dt > 0.1f) dt = 0.1f;
    }
    lastFrameTime = now;
  }

  // Time is in slots, J to a juggler's beat, so each juggler keeps the solo tempo
  state.Time += JuggleSpeed * dt * (state.pPattern != NULL ? state.pPattern->Jugglers * state.pPattern->Tempo : 1);
  state.SpinAngle += SpinSpeed * dt;
  state.TranslateAngle += TranslateSpeed * dt;
  if (changeTo != NULL && state.Time >= changeDone) finishChange();

	return 1;
}

void JuggleSaver::setFixedFrameRate(float fps) {
  fixedFrameRate = fps;
  // Wall-clock stepping restarts cleanly when unpinned
  haveLastFrameTime = FALSE;
}

JML_BOOL JuggleSaver::setWindowSize(JML_INT32 width, JML_INT32 height) {
  width_ = width;
  height_ = height;
  if (initialized) ResizeGL(&state, width_, height_);
  return TRUE;
}

JML_INT32 JuggleSaver::getImageWidth() {
  return width_;
}

JML_INT32 JuggleSaver::getImageHeight() {
  return height_;
}

void JuggleSaver::speedUp(void) {
  if (JuggleSpeed <= 10.0f) JuggleSpeed++;
}

void JuggleSaver::speedDown(void) {
  if (JuggleSpeed >= 0.1f) JuggleSpeed--;
}

void JuggleSaver::speedReset(void) {
  JuggleSpeed = JS_SPEED_DEF;
}

void JuggleSaver::setSpeed(float s) {
  if (s < 0.1) s= 0.1f;
  if (s > 10.0) s = 10.0f;
  JuggleSpeed = s;
}

float JuggleSaver::speed(void) {
  return JuggleSpeed;
}

// Patterns in a passing or sync notation show as written; a four-handed site
// keeps its J<n>: prefix (without object letters), so it reads back the same
const JML_CHAR* JuggleSaver::getSite(void) {
  if (passing != NULL) return pattern;
  if (sharedSite != NULL) return sharedSite;
  return siteswap;
}

// A beat of the stripped siteswap is one character, or a multiplex "[...]"
static size_t BeatStop(const char* site, size_t start) {
  if (site[start] != '[') return start + 1;
  const char* close = strchr(site + start, ']');
  return close != NULL ? (size_t)(close - site) + 1 : start + 1;
}

// The throw at beat i leaves the hand at Time == i; Stop is set to where that beat ends
static size_t BeatStart(const char* site, int beat, size_t* stop) {
  size_t beats = 0, i;
  for (i = 0; site[i] != '\0'; i = BeatStop(site, i)) beats++;
  size_t start = 0;
  for (size_t b = 0; beats > 0 && b < (size_t)beat % beats; b++) start = BeatStop(site, start);
  *stop = BeatStop(site, start);
  return start;
}

JML_INT32 JuggleSaver::getSiteposStart(void) {
  // nothing of the new pattern is juggled yet while the transition into it plays
  if (changeTo != NULL) return 0;
  if (passing != NULL) return passing->Rows[0].TextStart + getRowSiteposStart(0);
  if (siteswap == NULL || state.pPattern == NULL) return 0;
  size_t len = strlen(siteswap);
  if (len == 0) return 0;
  size_t prefix = sharedSite != NULL ? strlen(sharedSite) - len : 0;
  size_t stop;
  return (JML_INT32)(prefix + BeatStart(siteswap, (int)state.Time, &stop));
}

JML_INT32 JuggleSaver::getSiteposStop(void) {
  if (changeTo != NULL) return 0;
  if (passing != NULL) return passing->Rows[0].TextStart + getRowSiteposStop(0);
  if (siteswap == NULL || state.pPattern == NULL || siteswap[0] == '\0') return 0;
  size_t prefix = sharedSite != NULL ? strlen(sharedSite) - strlen(siteswap) : 0;
  size_t stop;
  BeatStart(siteswap, (int)state.Time, &stop);
  return (JML_INT32)(prefix + stop);
}

JML_INT32 JuggleSaver::getSiteposLen(void) {
  return getSiteposStop() - getSiteposStart();
}

JML_INT32 JuggleSaver::numSiteRows(void) {
  return passing != NULL && passing->Jugglers > 1 ? passing->Jugglers : 1;
}

const JML_CHAR* JuggleSaver::getRowSite(JML_INT32 row) {
  if (passing == NULL || row < 0 || row >= passing->Jugglers) return getSite();
  return rowText[row];
}

// The throw row's juggler made most recently: its k-th throw is made at time
// k * J + Offset (in slots)
const PASSING_TOKEN* JuggleSaver::currentToken(int row) {
  const PASSING_ROW* r = &passing->Rows[row];
  int J = passing->Jugglers;
  int t = (int)state.Time - passing->Offset[row];
  int k = t >= 0 ? t / J : -((-t + J - 1) / J);
  return &r->Tokens[((k % r->Count) + r->Count) % r->Count];
}

JML_INT32 JuggleSaver::getRowSiteposStart(JML_INT32 row) {
  if (changeTo != NULL) return 0;
  if (passing == NULL) return getSiteposStart();
  if (state.pPattern == NULL || row < 0 || row >= passing->Jugglers) return 0;
  return currentToken(row)->Start;
}

JML_INT32 JuggleSaver::getRowSiteposStop(JML_INT32 row) {
  if (changeTo != NULL) return 0;
  if (passing == NULL) return getSiteposStop();
  if (state.pPattern == NULL || row < 0 || row >= passing->Jugglers) return 0;
  return currentToken(row)->Stop;
}

JML_BOOL JuggleSaver::getDiagram(Diagram* d) {
  *d = diagram;
  const PATTERN_INFO* playing = changeTo ? changeTo : state.pPattern;
  if (playing && playing->Bounces) ApplyBounceLabels(*playing, *d);
  return !diagram.throws.empty();
}

// Time is in slots; the throw from slot s leaves the hand at s + its hand's shift
JML_FLOAT JuggleSaver::getDiagramTime(void) {
  if (state.pPattern == NULL || diagram.period <= 0) return 0.0f;
  JML_FLOAT t = fmodf(state.Time / state.pPattern->Jugglers, diagram.period);
  return t < 0 ? t + diagram.period : t;
}

JML_INT32 JuggleSaver::getDiagramObjects(DiagramObject* objects, JML_INT32 max) {
  if (state.pPattern == NULL || diagram.period <= 0 || changeTo != NULL) return 0;
  return JSDiagramObjects(state.pPattern, state.Time, diagram.period, objects, max);
}

JML_INT32 JuggleSaver::getShownThrows(JML_FLOAT* beats, JML_INT32* jugglers, JML_INT32* hands, JML_INT32 max) {
  if (state.pPattern == NULL) return 0;
  return ShownThrows(state.pPattern, state.Time, beats, jugglers, hands, max);
}

// Returns dummy valiue
// BallRad is used internally for ball radius. This is a float value
JML_INT32 JuggleSaver::getBallRadius(void) {
  return 1;
}

JML_CHAR **JuggleSaver::getStyles(void) {
  return const_cast<JML_CHAR**>(possible_styles);
}

JML_INT32 JuggleSaver::numStyles(void) {
  return (int)(sizeof(possible_styles)/sizeof(possible_styles[0]));

}

JML_BOOL JuggleSaver::isValidPattern(const char* patt) {
	return JSValidator::validateJSPattern((char*)patt);
}

void JuggleSaver::trackballStart(JML_INT32 x, JML_INT32 y) {
	gltrackball_start(trackball, x, y, width_, height_);
}

void JuggleSaver::trackballTrack(JML_INT32 x, JML_INT32 y) {
	gltrackball_track(trackball, x, y, width_, height_);
}

void JuggleSaver::trackballMousewheel(JML_INT32 percent, JML_BOOL horizontal) {
	gltrackball_mousewheel(trackball, 4, percent, horizontal);
}

void JuggleSaver::orbitCamera(JML_FLOAT deltaNormX, JML_FLOAT deltaNormY) {
    const float sensitivity = 180.0f;
    state.SpinAngle += deltaNormX * sensitivity;
    state.orbitElevation += deltaNormY * sensitivity;
    if (state.orbitElevation > 89.0f)  state.orbitElevation = 89.0f;
    if (state.orbitElevation < -89.0f) state.orbitElevation = -89.0f;
}

void JuggleSaver::resetCamera() {
	gltrackball_reset(trackball);
	ResetZoom(&state);
  // Reset rotation angles to initial state (0.0f)
  state.SpinAngle = 0.0f;
  state.TranslateAngle = 0.0f;
  state.orbitElevation = 0.0f;
  // Restore auto-rotate to initial ON state
  spin = TRUE;
  SpinSpeed = SavedSpinSpeed;
  TranslateSpeed = SavedTranslateSpeed;
}

void JuggleSaver::zoom(float zoom) {
	Zoom(&state, zoom);
}

void JuggleSaver::resetZoom() {
	ResetZoom(&state);
}

float JuggleSaver::getZoom() {
	return GetCameraExtraZoom();
}

void JuggleSaver::move(float deltaX, float deltaY) {
	MoveCamera(&state, deltaX, deltaY);
}

void JuggleSaver::toggleAutoRotate() {
  spin = !spin;
  setAutoRotate(spin);
}

void JuggleSaver::setAutoRotate(JML_BOOL on) {
  spin = on;

  if (on) {
    SpinSpeed = SavedSpinSpeed;
    TranslateSpeed = SavedTranslateSpeed;
  }
  else {
    SpinSpeed = 0.0f;
    TranslateSpeed = 0.0f;
  }
}

void JuggleSaver::setAutoRotate(JML_BOOL on, JML_FLOAT spinSpeed, JML_FLOAT translateSpeed) {
  spin = on;

  if (spinSpeed < 0) spinSpeed = 0.0f;
  if (translateSpeed < 0) translateSpeed = 0.0f;

  SavedSpinSpeed = spinSpeed;
  SavedTranslateSpeed = translateSpeed;

  if (on) {
    SpinSpeed = SavedSpinSpeed;
    TranslateSpeed = SavedTranslateSpeed;
  }
  else {
    SpinSpeed = 0.0f;
    TranslateSpeed = 0.0f;
  }
}

#endif // JUGGLESAVER_SUPPORT
