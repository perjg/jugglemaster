/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2025-2026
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

#include "jm_capi.h"

#include "jmlib.h"
#include "validator.h"
#include "diagram.h"
#include "generator.h"
#include "passing_check.h"
#include "passing_grid.h"
#include "jugglesaver/js_validator.h"
#ifdef JUGGLESAVER_SUPPORT
#include "jugglesaver/render_common.h"
#include "jugglesaver/routine.h"
#endif

#include <ctype.h>
#include <math.h>
#include <algorithm>
#include <chrono>
#include <stdio.h>
#include <string.h>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

static JMLib* jmlib = nullptr;

// The height the top view looks at: the middle of the floor, a little above it so the formation sits clear of
// the bottom of the screen
static const float kTopViewCentre = 1.0f;
static bool top_view = false;
static bool paused = false;
// Step destinations use the diagram clock and can span several periods.
enum StepKind { STEP_NONE, STEP_NEXT_THROW, STEP_DIAGRAM };
static StepKind stepping = STEP_NONE;
static float step_target = 0.0f;
static float step_time = 0.0f;
// The frame rate the clock is pinned to (jm_set_fixed_framerate), 0 for the wall clock; a frame stepped while
// paused is one at kStepFps
static float fixed_fps = 0.0f;
static const float kStepFps = 60.0f;

// The camera tour on (JM_MOTION_GLIDE, _SWEEP, _ZOOM or _RANDOM; JM_MOTION_STILL for none), the seconds it has
// played, and the wall clock at the frame before (unset after a pause)
static int tour = JM_MOTION_STILL;
static float tour_time = 0.0f;
static std::chrono::steady_clock::time_point tour_last;
static bool tour_clock = false;
// The random tour's round of the three tours, the one before, and the one playing
static int tour_round[3] = {JM_MOTION_GLIDE, JM_MOTION_SWEEP, JM_MOTION_ZOOM};
static int tour_round_before[3] = {0, 0, 0};
static int tour_part = 0;
// How long a change of camera takes to ease in: a preset or a reset, a follow, a tour starting, and the random
// tour going on to the next
static const float kCameraEase = 0.5f;
static const float kFollowEase = 0.8f;
static const float kTourEase = 1.5f;
static const float kTourPartEase = 3.0f;
// How much faster the tours play than the times in tour_pose
static const float kTourSpeed = 1.1f;

// The engines time a frame from the one before: after a pause, the next frame starts the clock again
static void restart_clock() {
  if (jmlib) jmlib->setFixedFrameRate(fixed_fps);
  tour_clock = false;
}

#ifdef JUGGLESAVER_SUPPORT
static void ease_camera(float seconds) { StartCameraEase(seconds); }
#else
static void ease_camera(float) {}
#endif

// Where a tour has the camera t seconds in: its spin and elevation (degrees) and what it adds to the zoom.
// Each starts from the front, so the camera eases into it from a preset
static void tour_pose(int which, float t, float* spin, float* elev, float* zoom) {
  const float kTwoPi = 6.2831853f;
  switch (which) {
    case JM_MOTION_GLIDE:
      // once round in 40 seconds, rising and falling
      *spin = 9.0f * t;
      *elev = 16.0f - 14.0f * cosf(kTwoPi * t / 26.0f);
      *zoom = 0.0f;
      break;
    case JM_MOTION_SWEEP: {
      // up from the front to nearly overhead and back down, swaying from side to side
      float up = 0.5f - 0.5f * cosf(kTwoPi * t / 32.0f);
      *spin = 30.0f * sinf(kTwoPi * t / 48.0f);
      *elev = 70.0f * up;
      *zoom = -0.1f * up;
      break;
    }
    default: {
      // once round in 40 seconds, slowly past the front, close in on the hands, and quickly round the back,
      // out wide and a little higher
      float round = kTwoPi * t / 40.0f;
      *spin = (round - 0.45f * sinf(round)) * 360.0f / kTwoPi;
      float c = cosf(*spin * kTwoPi / 360.0f);
      *zoom = 0.0625f + 0.325f * c + 0.0625f * (2.0f * c * c - 1.0f);
      *elev = 14.0f - 8.0f * c;
      break;
    }
  }
}

// How long the random tour plays a tour: each ends about where it started
static float tour_part_length(int which) {
  return which == JM_MOTION_SWEEP ? 32.0f : 40.0f;
}

// A new round of the three tours for the random tour, in an order unlike the round before, and starting with
// another tour than the one that ended it
static void shuffle_tours() {
  static std::minstd_rand random(
      static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));
  int last = tour_round[2];
  for (int i = 0; i < 3; i++) tour_round_before[i] = tour_round[i];
  for (;;) {
    std::shuffle(tour_round, tour_round + 3, random);
    if (tour_round[0] != last && !std::equal(tour_round, tour_round + 3, tour_round_before)) break;
  }
  tour_part = 0;
}

// Puts the camera where the tour has it, moving the tour on when Advance (the pattern playing)
static void tour_frame(bool advance) {
  if (!jmlib || tour == JM_MOTION_STILL) return;
  if (advance) {
    auto now = std::chrono::steady_clock::now();
    float dt = fixed_fps > 0.0f ? 1.0f / fixed_fps
               : tour_clock     ? std::chrono::duration<float>(now - tour_last).count()
                                : 0.0f;
    tour_time += kTourSpeed * fminf(fmaxf(dt, 0.0f), 0.1f);
    tour_last = now;
    tour_clock = true;
  }
  int which = tour;
  if (tour == JM_MOTION_RANDOM) {
    if (tour_time >= tour_part_length(tour_round[tour_part])) {
      tour_time = 0.0f;
      if (++tour_part == 3) shuffle_tours();
      ease_camera(kTourPartEase);
    }
    which = tour_round[tour_part];
  }
  float spin, elev, zoom;
  tour_pose(which, tour_time, &spin, &elev, &zoom);
  jmlib->setCameraAngle(spin, 0.0f, elev);
#ifdef JUGGLESAVER_SUPPORT
  SetCameraZoomShift(zoom);
#endif
}

// Ends the tour on, the camera easing out of it from where it is
static void end_tour() {
  if (tour == JM_MOTION_STILL) return;
  tour = JM_MOTION_STILL;
  ease_camera(kCameraEase);
#ifdef JUGGLESAVER_SUPPORT
  SetCameraZoomShift(0.0f);
#endif
}

// Stops the camera moving on its own, as turning it by hand does
static void stop_camera() {
  end_tour();
  jmlib->setAutoRotate(false);
}
static bool show_siteswap = true;

// The wrapper hands JuggleSaver the pattern text as its name, so the given name is kept here
static std::string pattern_name;

// Styles from pattern files, by name: jm_set_style looks here before the built-in styles
static std::map<std::string, std::vector<JML_INT8>> defined_styles;
// The style last asked for, which a pattern file may define later
static std::string wanted_style;

static void ApplyCameraOffset(void) {
  jmlib->setCameraCentre(top_view, kTopViewCentre);
}

// Defined in jugglesaver/render_shader.cpp
extern "C" void js_render_set_debug(int noSpec, int solid);
extern "C" void js_render_set_night_tuning(int which, float value);
extern "C" float js_render_get_night_tuning(int which);

extern "C" {

int jm_capi_init(int width, int height) {
  if (jmlib) {
    jm_resize(width, height);
    return 1;
  }

  jmlib = JMLib::alloc();
  jmlib->setWindowSize(width, height);
  jmlib->initialize();
  jmlib->setRenderingMode(RENDERING_OPENGL_2D);
  jmlib->setPattern("3 Cascade", "3");
  pattern_name = "3 Cascade";
  jmlib->setStyle("Normal");
  jmlib->startJuggle();
  // First render() only resets the engine to JuggleMaster; consume it before hosts set a pattern
  jmlib->render();
  return 1;
}

void jm_resize(int width, int height) {
  if (!jmlib) return;
  jmlib->setWindowSize(width, height);
}

void jm_render(void) {
  if (!jmlib) return;
  jmlib->doJuggle();
  tour_frame(!paused);
  jmlib->render();
}

void jm_draw(void) {
  if (!jmlib) return;
  tour_frame(false);
  jmlib->render();
}

void jm_frame(void) {
  if (paused && !stepping) {
    jm_draw();
    return;
  }
  jm_render();
  if (!stepping || !jmlib) return;
  // the time goes round once a period: a step back is the clock coming round
  const float time = jmlib->getDiagramTime();
  if (time < step_time) {
    Diagram diagram;
    if (!jmlib->getDiagram(&diagram)) {
      stepping = STEP_NONE;
      return;
    }
    step_target -= diagram.period;
  }
  step_time = time;
  if (time >= step_target) stepping = STEP_NONE;
}

void jm_set_paused(int p) {
  if (paused && p == 0) restart_clock();
  paused = (p != 0);
  stepping = STEP_NONE;
}

void jm_next_frame(void) {
  if (!jmlib) return;
  paused = true;
  stepping = STEP_NONE;
  if (fixed_fps <= 0.0f) jmlib->setFixedFrameRate(kStepFps);
  jm_render();
  restart_clock();
}

void jm_play_to_next_throw(void) {
  if (!jmlib) return;
  paused = true;
  Diagram diagram;
  if (!jmlib->getDiagram(&diagram) || diagram.period <= 0.0f || diagram.throws.empty()) {
    stepping = STEP_NONE;
    return;
  }
  // the first throw after now, a throw just made counting as the next period's
  const float now = jmlib->getDiagramTime();
  float next = diagram.period;
  for (const DiagramThrow& t : diagram.throws) {
    float ahead = fmodf(t.time - now, diagram.period);
    if (ahead < 0.0f) ahead += diagram.period;
    if (ahead < 0.001f) ahead += diagram.period;
    if (ahead < next) next = ahead;
  }
  if (!stepping) restart_clock();
  step_target = now + next;
  step_time = now;
  stepping = STEP_NEXT_THROW;
}

void jm_tap_diagram(int hit, float time) {
  if (!jmlib) return;
  if (!paused || stepping) {
    jm_set_paused(1);
    return;
  }
  if (!hit) {
    jm_set_paused(0);
    return;
  }
  Diagram diagram;
  if (!isfinite(time) || !jmlib->getDiagram(&diagram) || diagram.period <= 0.0f) return;
  step_time = jmlib->getDiagramTime();
  // Preserve the selected occurrence ahead of now. Past throws recur in the next cycle.
  if (time <= step_time) time += (floorf((step_time - time) / diagram.period) + 1.0f) * diagram.period;
  step_target = time;
  restart_clock();
  stepping = STEP_DIAGRAM;
}

float jm_get_diagram_target(void) {
  return stepping == STEP_DIAGRAM ? step_target : -1.0f;
}

int jm_get_stepping(void) {
  return stepping ? 1 : 0;
}

int jm_get_paused(void) {
  return paused ? 1 : 0;
}

void jm_step_frames(int n) {
  for (int i = 0; i < n; i++) {
    jm_render();
  }
}

void jm_set_fixed_framerate(float fps) {
  fixed_fps = fps;
  if (jmlib) jmlib->setFixedFrameRate(fps);
}

int jm_set_pattern(const char* name, const char* site) {
  return jm_set_pattern_ex(name, site, HR_DEF, DR_DEF);
}

int jm_set_pattern_ex(const char* name, const char* site, float height, float dwell) {
  if (!jmlib || !name || !site || !jm_is_valid_pattern(site)) return 0;
  // JuggleMaster rejects longer names (and with them the pattern)
  std::string engineName = std::string(name).substr(0, JML_MAX_NAMELEN);
  jmlib->stopJuggle();
  jmlib->newPattern();
  JML_BOOL ok = jmlib->setPattern(engineName.c_str(), site, height, dwell);
  jmlib->startJuggle();
  if (ok) {
    stepping = STEP_NONE;
    pattern_name = name;
    top_view = false;
    ApplyCameraOffset();
#ifdef JUGGLESAVER_SUPPORT
    if (!jmlib->getSmoothChanges()) CutCamera();
#endif
  }
  return ok ? 1 : 0;
}

void jm_set_style(const char* style) {
  if (!jmlib || !style) return;
  if (strcmp(style, "JuggleSaver") != 0) wanted_style = style;
  auto defined = defined_styles.find(style);
  if (defined != defined_styles.end())
    jmlib->setStyle(style, (JML_UINT8) (defined->second.size() / 4), defined->second.data());
  else
    jmlib->setStyle(style);
  ApplyCameraOffset();
}

#ifdef JUGGLESAVER_SUPPORT
// The routine expanded() last expanded, and its site
static std::string routine_text, routine_site;
#endif

void jm_define_style(const char* name, const signed char* data, int rows) {
  if (!name || !*name || !data || rows <= 0 || rows > 255) return;
  defined_styles[name] = std::vector<JML_INT8>(data, data + rows * 4);
#ifdef JUGGLESAVER_SUPPORT
  SetRoutineStyle(name, data, rows);
  routine_text.clear();
#endif
  if (jmlib && wanted_style == name) jm_set_style(name);
}

int jm_set_engine(int engine) {
  if (!jmlib) return 0;
  engine_t type = engine == JM_ENGINE_JUGGLESAVER ? JUGGLING_ENGINE_JUGGLESAVER : JUGGLING_ENGINE_JUGGLEMASTER;
  JML_BOOL ok = jmlib->setEngine(type);
  if (ok) stepping = STEP_NONE;
  ApplyCameraOffset();
  return ok ? 1 : 0;
}

int jm_can_switch_engine(void) {
  return jmlib && jmlib->canSwitchEngine() ? 1 : 0;
}

int jm_get_pattern_engine(void) {
  if (!jmlib) return -1;
  return jmlib->getPatternEngine() == JUGGLING_ENGINE_JUGGLESAVER ? JM_ENGINE_JUGGLESAVER : JM_ENGINE_JUGGLEMASTER;
}

const char* jm_get_pattern_name(void) {
  return pattern_name.c_str();
}

const char* jm_get_style(void) {
  if (!jmlib) return "";
  const char* style = jmlib->getStyle();
  return style ? style : "";
}

int jm_get_engine(void) {
  if (!jmlib) return -1;
  return (jmlib->getType() == JUGGLING_ENGINE_JUGGLESAVER) ? JM_ENGINE_JUGGLESAVER : JM_ENGINE_JUGGLEMASTER;
}

void jm_set_speed(float speed) {
  if (jmlib) jmlib->setSpeed(speed);
}

float jm_get_speed(void) {
  if (!jmlib) return 0.0f;
  return jmlib->speed();
}

// The site with any shorthand ("(6x,4)*", "<3p|3p><3|3>") written out, as the wrapper juggles it; a
// routine's expanded site ("" when it is not a valid one)
static std::string expanded(const char* patt) {
#ifdef JUGGLESAVER_SUPPORT
  if (IsRoutine(patt)) {
    // the menu asks about the same text several times a keystroke; a new style may change the answer
    if (routine_text != patt) {
      JMLibWrapper::registerRoutineStyles();
      Routine routine;
      routine_site = ExpandRoutine(patt, &routine) ? routine.Site : std::string();
      routine_text = patt;
    }
    return routine_site;
  }
#endif
  JML_CHAR* long_form = JMSiteValidator::expandShorthand(patt);
  if (long_form == NULL) return patt;
  std::string site(long_form);
  delete[] long_form;
  return site;
}

static int is_valid_js(const std::string& patt);

// A site JuggleSaver juggles with object letters is its own, though JuggleMaster may read the letters as
// throws, and so is one with bounces ("4B")
static int is_valid_jm(const std::string& patt) {
  if (patt.empty()) return 0;
  if (JSValidator::hasObjectLetters(patt.c_str()) && is_valid_js(patt)) return 0;
  if (JSValidator::hasBounce(patt.c_str())) return 0;
  static JMLib* probe = JMLib::alloc_JuggleMaster();
  return probe->setPattern("", patt.c_str()) ? 1 : 0;
}

static int is_valid_js(const std::string& patt) {
  if (patt.empty()) return 0;
  return JSValidator::validateJSPattern(const_cast<char*>(patt.c_str())) ? 1 : 0;
}

// Solo siteswaps over JML_MAX_SITELEN are refused; other sites use JuggleMaster, then JuggleSaver
static int is_valid(const std::string& patt) {
  if (patt.empty()) return 0;
  if (is_valid_jm(patt)) return 1;
  char* site = const_cast<char*>(patt.c_str());
  // a long sync passing site can read as a sync siteswap
  bool siteswap = (JMSiteValidator::validateVSS(site) || JMSiteValidator::isMSS(site) ||
                   JMSiteValidator::isSSS(site)) && JSValidator::jugglerCount(site) <= 1;
  if (siteswap && patt.size() > JML_MAX_SITELEN) return 0;
  return is_valid_js(patt);
}

int jm_is_valid_pattern(const char* patt) {
  if (!patt || !*patt) return 0;
  return is_valid(expanded(patt));
}

// Asks a scratch JuggleMaster: it rejects more than the site validator (length, zero throws
// inside a multiplex, ...), and the wrapper ignores its verdict once it has switched engines
int jm_is_valid_jm_pattern(const char* patt) {
  if (!patt || !*patt) return 0;
#ifdef JUGGLESAVER_SUPPORT
  if (IsRoutine(patt)) return 0;
#endif
  return is_valid_jm(expanded(patt));
}

int jm_is_valid_js_pattern(const char* patt) {
  if (!patt || !*patt) return 0;
  return is_valid_js(expanded(patt));
}

int jm_get_object_count(const char* patt) {
  if (!patt || !*patt) return 0;
  std::string site = expanded(patt);
  if (!is_valid(site)) return 0;
  if (is_valid_jm(site)) {
    // the validator skips the count for a one-throw site
    if (site.size() == 1) return (int)JMSiteValidator::siteDigit(site[0]);
    JMSiteValidator::validateSite(&site[0]);
    return (int)JMSiteValidator::getBallCount();
  }
#ifdef JUGGLESAVER_SUPPORT
  // the average throw of the interleaved site, over all jugglers
  int len = 0;
  PASSING_LAYOUT layout;
  EXT_SITE_INFO* ext = ParsePatternEx(site.c_str(), &len, &layout);
  if (ext == NULL || len == 0) {
    free(ext);
    return 0;
  }
  int total = 0;
  for (int i = 0; i < len; i++) {
    for (int m = i; m >= 0; m = ext[m].NextMember) total += ext[m].Weight;
  }
  free(ext);
  return total / len;
#else
  return 0;
#endif
}

int jm_get_pattern_juggler_count(const char* patt) {
  if (!patt || !*patt) return 0;
  std::string site = expanded(patt);
  if (!is_valid(site)) return 0;
  if (is_valid_jm(site)) return 1;
  int jugglers = JSValidator::jugglerCount(site.c_str());
  return jugglers > 0 ? jugglers : 1;
}

const char* jm_get_site(void) {
  if (!jmlib) return "";
  const char* site = jmlib->getSite();
  return site ? site : "";
}

int jm_get_sitepos_start(void) {
  if (!jmlib) return 0;
  return (int)jmlib->getSiteposStart();
}

int jm_get_sitepos_stop(void) {
  if (!jmlib) return 0;
  return (int)jmlib->getSiteposStop();
}

void jm_set_show_siteswap(int show) {
  show_siteswap = (show != 0);
}

int jm_get_show_siteswap(void) {
  return show_siteswap ? 1 : 0;
}

int jm_get_juggler_count(void) {
  if (!jmlib) return 1;
  return (int)jmlib->numJugglers();
}

int jm_get_is_feed(void) {
  if (!jmlib) return 0;
  return jmlib->isFeed() ? 1 : 0;
}

void jm_set_feed_width(int width) {
  if (jmlib) {
    jmlib->setFeedWidth(width);
    ApplyCameraOffset();
  }
#ifdef JUGGLESAVER_SUPPORT
  else SetFeedWidth(width);
#endif
}

int jm_get_feed_width(void) {
#ifdef JUGGLESAVER_SUPPORT
  return GetFeedWidth();
#else
  return 0;
#endif
}

int jm_get_feed_width_count(void) {
#ifdef JUGGLESAVER_SUPPORT
  return FEED_WIDTHS;
#else
  return 1;
#endif
}

float jm_get_feed_width_metres(int width) {
#ifdef JUGGLESAVER_SUPPORT
  return FeedWidthMetres(width);
#else
  return 0.0f;
#endif
}

void jm_set_juggler_colors(int on) {
#ifdef JUGGLESAVER_SUPPORT
  SetColourJugglers(on);
#endif
}

int jm_get_juggler_colors(void) {
#ifdef JUGGLESAVER_SUPPORT
  return GetColourJugglers();
#else
  return 0;
#endif
}

void jm_set_floor(int mode) {
#ifdef JUGGLESAVER_SUPPORT
  SetFloor(mode);
#endif
}

int jm_get_floor(void) {
#ifdef JUGGLESAVER_SUPPORT
  return GetFloor();
#else
  return 0;
#endif
}

void jm_set_stage(int stage) {
#ifdef JUGGLESAVER_SUPPORT
  SetStage(stage);
#endif
}

int jm_get_stage(void) {
#ifdef JUGGLESAVER_SUPPORT
  return GetStage();
#else
  return 0;
#endif
}

void jm_set_trails(int mode) {
#ifdef JUGGLESAVER_SUPPORT
  SetTrails(mode);
#endif
}

int jm_get_trails(void) {
#ifdef JUGGLESAVER_SUPPORT
  return GetTrails();
#else
  return 0;
#endif
}

void jm_set_object_coloring(int mode) {
#ifdef JUGGLESAVER_SUPPORT
  SetObjectColouring(mode);
#endif
}

int jm_get_object_coloring(void) {
#ifdef JUGGLESAVER_SUPPORT
  return GetObjectColouring();
#else
  return 0;
#endif
}

void jm_set_shadows(int mode) {
#ifdef JUGGLESAVER_SUPPORT
  SetShadows(mode);
#endif
}

int jm_get_shadows(void) {
#ifdef JUGGLESAVER_SUPPORT
  return GetShadows();
#else
  return 0;
#endif
}

void jm_set_legs(int mode) {
#ifdef JUGGLESAVER_SUPPORT
  SetLegs(mode);
#endif
}

int jm_get_legs(void) {
#ifdef JUGGLESAVER_SUPPORT
  return GetLegs();
#else
  return 0;
#endif
}

void jm_set_hands(int on) {
#ifdef JUGGLESAVER_SUPPORT
  SetHands(on);
#endif
}

int jm_get_hands(void) {
#ifdef JUGGLESAVER_SUPPORT
  return ShowsHands();
#else
  return 0;
#endif
}

int jm_get_juggler_color(int juggler) {
#ifdef JUGGLESAVER_SUPPORT
  const float* c = JugglerBodyColour(jm_get_juggler_count(), juggler);
  int rgb = 0;
  for (int i = 0; i < 3; i++) rgb = (rgb << 8) | (int)(c[i] * 255.0f + 0.5f);
  return rgb;
#else
  return 0x999973;
#endif
}

int jm_get_site_rows(void) {
  if (!jmlib) return 1;
  return (int)jmlib->numSiteRows();
}

const char* jm_get_row_site(int row) {
  if (!jmlib) return "";
  const char* site = jmlib->getRowSite(row);
  return site ? site : "";
}

int jm_get_row_sitepos_start(int row) {
  if (!jmlib) return 0;
  return (int)jmlib->getRowSiteposStart(row);
}

int jm_get_row_sitepos_stop(int row) {
  if (!jmlib) return 0;
  return (int)jmlib->getRowSiteposStop(row);
}

int jm_get_part_start(void) {
  if (!jmlib) return 0;
  return (int)jmlib->getPartStart();
}

int jm_get_part_stop(void) {
  if (!jmlib) return 0;
  return (int)jmlib->getPartStop();
}

int jm_get_part_throw_start(int juggler) {
  if (!jmlib) return 0;
  return (int)jmlib->getPartThrowStart(juggler);
}

int jm_get_part_throw_stop(int juggler) {
  if (!jmlib) return 0;
  return (int)jmlib->getPartThrowStop(juggler);
}

// The shown site and, for each position of the site (and its end), where it falls in the shown one
static std::string ShownSite(const char* site, std::vector<int>* pAt) {
  std::string out;
  size_t len = strlen(site);
  pAt->assign(len + 1, 0);
  bool juggleSaver = jmlib && jmlib->getType() == JUGGLING_ENGINE_JUGGLESAVER;
  int braces = 0;
  size_t i = 0;
  auto keep = [&](size_t stop) {
    for (; i < stop; i++) {
      (*pAt)[i] = (int)out.size();
      out += site[i];
    }
  };
  auto drop = [&](size_t stop) {
    for (; i < stop && i < len; i++) (*pAt)[i] = (int)out.size();
  };
  if (!juggleSaver) keep(len);
  while (i < len) {
    char c = site[i];
    if (c == '{') braces++;
    if (c == '}' && braces > 0) braces--;
    if (braces > 0 || c == '{' || c == '}') {
      keep(i + 1);
      continue;
    }
    if ((c == '@' || c == '>' || c == '/') && site[i + 1] == '(') {
      // a position, as in 5c@(1,0)>(-1,0), or a snatch
      const char* close = strchr(site + i, ')');
      drop(close != NULL ? (size_t)(close - site) + 1 : len);
      continue;
    }
    if (c == '@' && isalpha((unsigned char)site[i + 1])) {
      // the formation, to the end of the site
      while (!out.empty() && out.back() == ' ') out.pop_back();
      drop(len);
      continue;
    }
    if (c == '*' && (isdigit((unsigned char)site[i + 1]) ||
                     (site[i + 1] == '-' && isdigit((unsigned char)site[i + 2])))) {
      size_t stop = i + 2;
      while (isdigit((unsigned char)site[stop])) stop++;
      drop(stop);
      continue;
    }
    // an object letter after the throw it is for: 5c, 3p2c, 4xc, [4c4c]
    char before = out.empty() ? ' ' : out.back();
    if (strchr("bcdr", c) && (isdigit((unsigned char)before) || before == 'x' || before == 'p' ||
                              isupper((unsigned char)before))) {
      drop(i + 1);
      continue;
    }
    keep(i + 1);
  }
  (*pAt)[len] = (int)out.size();
  return out;
}

const char* jm_shown_site(const char* site) {
  static std::string shown;
  std::vector<int> at;
  shown = site != NULL ? ShownSite(site, &at) : std::string();
  return shown.c_str();
}

int jm_shown_site_pos(const char* site, int pos) {
  if (site == NULL) return 0;
  std::vector<int> at;
  ShownSite(site, &at);
  if (pos < 0) return 0;
  return at[(size_t)pos < at.size() ? (size_t)pos : at.size() - 1];
}

const char* jm_get_diagram(void) {
  static std::string json;
  Diagram diagram;
  json = jmlib && jmlib->getDiagram(&diagram) ? DiagramToJson(diagram) : "{}";
  return json.c_str();
}

const char* jm_get_pattern_sheet(void) {
  static std::string json;
  Diagram diagram;
  json = jmlib && jmlib->getDiagram(&diagram) ? PatternSheetToJson(diagram) : "{}";
  return json.c_str();
}

// The key of a site with shorthand written out; "" when it is not valid
static std::string site_key(const std::string& site) {
  if (!is_valid(site)) return "";
  Diagram diagram;
  if (is_valid_jm(site)) {
    static JMLib* probe = NULL;
    if (probe == NULL) {
      probe = JMLib::alloc_JuggleMaster();
      probe->initialize();
    }
    // the diagram comes from the parsed site: nothing is juggled
    if (!probe->setPattern("", site.c_str()) || !probe->getDiagram(&diagram)) return "";
  }
#ifdef JUGGLESAVER_SUPPORT
  else if (!BuildJSDiagram(site.c_str(), &diagram)) {
    return "";
  }
#else
  else {
    return "";
  }
#endif
  return DiagramKey(diagram);
}

const char* jm_get_pattern_key(const char* patt) {
  static std::string key;
  key = patt && *patt ? site_key(expanded(patt)) : std::string();
  return key.c_str();
}

// The generator stops after this long, and says there are more
static const double kGenerateBudgetMs = 200;

const char* jm_generate(int kind, int objects, int maxPeriod, int maxThrow, int multiplex, int bounce, int flags,
                        int limit) {
  static std::string json;
  GenOptions options;
  options.kind = kind;
  options.objects = objects;
  options.maxPeriod = maxPeriod;
  options.maxThrow = maxThrow;
  options.multiplex = multiplex;
  options.bounce = bounce;
  options.flags = flags;
  options.budgetMs = kGenerateBudgetMs;
  // the search lists a pattern mirrored, or with the jugglers swapped, again: the keys tell
  std::set<std::string> keys;
  std::string list;
  int count = 0;
  bool more = false;
  bool finished = Generate(options, [&](const GenPattern& pattern) {
    if (count >= limit) {
      more = true;
      return false;
    }
    std::string key = site_key(pattern.site);
    if (key.empty() || !keys.insert(key).second) return true;
    if (count++) list += ",";
    list += "{\"site\":\"" + pattern.site + "\",\"ground\":" + (pattern.ground ? "1" : "0") + "}";
    return true;
  });
  json = "{\"patterns\":[" + list + "],\"more\":" + (more || !finished ? "1" : "0") + "}";
  return json.c_str();
}

// The checks, and a pattern they pass but no engine juggles has the one problem "engine"
static PassingCheck CheckForEditor(const std::string& site) {
  PassingCheck check;
  if (CheckPassing(site.c_str(), &check) && check.problems.empty() && !jm_is_valid_pattern(site.c_str())) {
    PassingProblem problem;
    problem.kind = "engine";
    check.problems.push_back(problem);
  }
  return check;
}

const char* jm_check_passing(const char* site) {
  static std::string json;
  json = PassingCheckToJson(CheckForEditor(site ? site : ""));
  return json.c_str();
}

static std::string edited;

const char* jm_passing_set_throw(const char* site, int juggler, int beat, int value, int to, int cross) {
  std::string s = site ? site : "";
  edited = PassingSetThrow(s, CheckForEditor(s), juggler, beat, {value, to, cross != 0});
  return edited.c_str();
}

const char* jm_passing_insert_beat(const char* site, int beat) {
  std::string s = site ? site : "";
  edited = PassingInsertBeat(s, CheckForEditor(s), beat);
  return edited.c_str();
}

const char* jm_passing_remove_beat(const char* site, int beat) {
  std::string s = site ? site : "";
  edited = PassingRemoveBeat(s, CheckForEditor(s), beat);
  return edited.c_str();
}

const char* jm_passing_add_juggler(const char* site) {
  std::string s = site ? site : "";
  edited = PassingAddJuggler(s, CheckForEditor(s));
  return edited.c_str();
}

const char* jm_passing_remove_juggler(const char* site, int juggler) {
  std::string s = site ? site : "";
  edited = PassingRemoveJuggler(s, CheckForEditor(s), juggler);
  return edited.c_str();
}

int jm_passing_value_to(const char* site, int juggler, int value, int to) {
  return PassingValueTo(CheckForEditor(site ? site : ""), juggler, value, to);
}

const char* jm_passing_editor(const char* site) {
  std::string s = site ? site : "";
  PassingCheck grid = CheckForEditor(s);
  edited = "{\"canChangeJugglers\":" + std::string(PassingCanChangeJugglers(grid) ? "true" : "false") +
           ",\"maxJugglers\":" + std::to_string(PASSING_MAX_JUGGLERS) +
           ",\"maxValue\":" + std::to_string(PASSING_MAX_VALUE) + ",\"editable\":[";
  for (size_t j = 0; j < grid.rows.size(); j++) {
    edited += j ? ",[" : "[";
    for (size_t k = 0; k < grid.rows[j].beats.size(); k++)
      edited += std::string(k ? "," : "") + (PassingIsEditable(grid, s, (int)j, (int)k) ? "true" : "false");
    edited += "]";
  }
  edited += "]}";
  return edited.c_str();
}

static std::string JsonString(const std::string& text) {
  std::string out = "\"";
  for (char c : text) {
    if (c == '"' || c == '\\') out += '\\';
    if ((unsigned char)c < 0x20) {
      char buf[8];
      snprintf(buf, sizeof buf, "\\u%04x", c);
      out += buf;
    } else {
      out += c;
    }
  }
  return out + "\"";
}

const char* jm_passing_fixes(const char* site, int max, double budgetMs) {
  std::string s = site ? site : "";
  std::vector<PassingFix> fixes = PassingSuggestFixes(s, CheckForEditor(s), CheckForEditor, max, budgetMs);
  edited = "[";
  for (size_t i = 0; i < fixes.size(); i++) {
    edited += (i ? ",{\"site\":" : "{\"site\":") + JsonString(fixes[i].site) + ",\"changes\":[";
    for (size_t c = 0; c < fixes[i].changes.size(); c++) {
      const PassingFixChange& change = fixes[i].changes[c];
      edited += std::string(c ? "," : "") + "{\"j\":" + std::to_string(change.j) + ",\"k\":" +
                std::to_string(change.k) + ",\"text\":" + JsonString(change.text) + "}";
    }
    edited += "]}";
  }
  edited += "]";
  return edited.c_str();
}

const char* jm_passing_make_pass_type(const char* site, int juggler, int beat, int diagonal) {
  std::string s = site ? site : "";
  edited = PassingMakePassType(s, CheckForEditor(s), CheckForEditor, juggler, beat, diagonal != 0);
  return edited.c_str();
}

float jm_get_diagram_time(void) {
  if (!jmlib) return 0.0f;
  return jmlib->getDiagramTime();
}

// How each renderer colours object i: the 2D balls (JMFlatOpenGL::setBallColor) or the 3D palette
static unsigned ObjectRgb(int index, bool flat) {
  static const unsigned flatColors[] = {0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF};
  if (flat && !HasShownColours()) return flatColors[index % 6];
  const float* c = ObjectColour(index);
  return ((unsigned)lroundf(c[0] * 255) << 16) | ((unsigned)lroundf(c[1] * 255) << 8) | (unsigned)lroundf(c[2] * 255);
}

const char* jm_get_diagram_objects(void) {
  static std::string json;
  static DiagramObject objects[BMAX];
  int count = jmlib ? jmlib->getDiagramObjects(objects, BMAX) : 0;
  bool flat = count > 0 && jmlib->getRenderingMode() == RENDERING_OPENGL_2D;
  for (int i = 0; i < count; i++) objects[i].rgb = ObjectRgb(objects[i].index, flat);
  json = DiagramObjectsToJson(objects, count);
  return json.c_str();
}

void jm_set_render_mode(int mode) {
  if (jmlib) jmlib->setRenderingMode((rendering_t)mode);
}

void jm_set_object_type(int type) {
  if (jmlib) jmlib->setObjectType((object_type_t)type);
}

int jm_get_object_type(void) {
  if (!jmlib) return OBJECT_TYPE_DEFAULT;
  return (int)jmlib->getObjectType();
}

void jm_set_object_style(int kind, int style) {
  if (jmlib) jmlib->setObjectStyle(kind, style);
}

int jm_get_object_style(int kind) {
  return jmlib ? jmlib->getObjectStyle(kind) : JM_STYLE_RANDOM;
}

void jm_set_pattern_object_style(const char* style) {
  if (jmlib) jmlib->setPatternObjectStyle(style);
}

int jm_get_object_kinds(void) {
  return jmlib ? jmlib->getObjectKinds() : 0;
}

void jm_set_club_decoration(int decoration) {
  if (jmlib) jmlib->setClubDecoration(decoration);
}

int jm_get_club_decoration(void) {
  if (!jmlib) return DECORATION_STANDARD;
  return jmlib->getClubDecoration();
}

void jm_set_render_debug(int noSpec, int solid) {
  js_render_set_debug(noSpec, solid);
}

void jm_set_night_tuning(int which, float value) {
  js_render_set_night_tuning(which, value);
}

float jm_get_night_tuning(int which) {
  return js_render_get_night_tuning(which);
}

void jm_set_smooth_changes(int enabled) {
  if (jmlib) jmlib->setSmoothChanges(enabled != 0);
}

int jm_get_smooth_changes(void) {
  return jmlib && jmlib->getSmoothChanges() ? 1 : 0;
}

void jm_trackball_start(int x, int y) {
  if (!jmlib) return;
  stop_camera();
  jmlib->trackballStart(x, y);
}

void jm_trackball_move(int x, int y) {
  if (!jmlib) return;
  stop_camera();
  jmlib->trackballTrack(x, y);
}

void jm_trackball_wheel(int percent, int horizontal) {
  if (jmlib) jmlib->trackballMousewheel(percent, horizontal != 0);
}

void jm_orbit_camera(float deltaNormX, float deltaNormY) {
  if (!jmlib) return;
  stop_camera();
  jmlib->orbitCamera(deltaNormX, deltaNormY);
}

void jm_pan_camera(float deltaNormX, float deltaNormY) {
  if (!jmlib) return;
#ifdef JUGGLESAVER_SUPPORT
  float height = GetViewHeight();
#else
  float height = 10.0f;
#endif
  jmlib->move(-deltaNormX * height, deltaNormY * height);
}

void jm_toggle_autorotate(void) {
  if (jmlib) jm_set_autorotate(jmlib->getAutoRotate() ? 0 : 1);
}

void jm_set_autorotate(int enabled) {
  if (!jmlib) return;
  if (enabled) end_tour();
  jmlib->setAutoRotate(enabled != 0);
}

int jm_get_autorotate(void) {
  if (!jmlib) return 1;
  return jmlib->getAutoRotate() ? 1 : 0;
}

void jm_reset_camera(void) {
  if (!jmlib) return;
  ease_camera(kCameraEase);
  end_tour();
  jmlib->resetCamera();
  top_view = false;
  ApplyCameraOffset();
}

void jm_set_camera_angle(float angle) {
  if (!jmlib) return;
  stop_camera();
  jmlib->setCameraAngle(angle, 0.0f);
}

void jm_set_camera_preset(int preset) {
  if (!jmlib) return;
  ease_camera(kCameraEase);
  end_tour();

  top_view = preset == JM_CAMERA_TOP;
  ApplyCameraOffset();
  switch (preset) {
    case JM_CAMERA_LEFT:  jmlib->setCameraAngle(90.0f);  break;
    case JM_CAMERA_BACK:  jmlib->setCameraAngle(180.0f); break;
    case JM_CAMERA_RIGHT: jmlib->setCameraAngle(270.0f); break;
    case JM_CAMERA_HIGH:  jmlib->setCameraAngle(0.0f, 0.0f, 40.0f); break;
    case JM_CAMERA_TOP:   jmlib->setCameraAngle(0.0f, 0.0f, 90.0f); break;
    default:              jmlib->setCameraAngle(0.0f);   break;
  }
}

void jm_zoom(float delta) {
  if (jmlib) jmlib->zoom(delta);
}

void jm_reset_zoom(void) {
  if (!jmlib) return;
  ease_camera(kCameraEase);
  jmlib->resetZoom();
  ApplyCameraOffset();
}

float jm_get_zoom(void) {
  if (!jmlib) return 0.0f;
  return jmlib->getZoom();
}

void jm_set_camera_motion(int motion) {
  if (!jmlib) return;
  if (motion < JM_MOTION_GLIDE || motion > JM_MOTION_RANDOM) {
    end_tour();
    jmlib->setAutoRotate(motion == JM_MOTION_ROTATE);
    return;
  }
  if (motion == tour) return;
  ease_camera(kTourEase);
  tour = motion;
  tour_time = 0.0f;
  tour_clock = false;
  if (motion == JM_MOTION_RANDOM) shuffle_tours();
  jmlib->setAutoRotate(false);
  if (top_view) {
    top_view = false;
    ApplyCameraOffset();
  }
  tour_frame(false);
}

int jm_get_camera_motion(void) {
  if (tour != JM_MOTION_STILL) return tour;
  return jmlib && jmlib->getAutoRotate() ? JM_MOTION_ROTATE : JM_MOTION_STILL;
}

void jm_set_follow(int follow) {
#ifdef JUGGLESAVER_SUPPORT
  if (follow < JM_FOLLOW_OFF || follow >= JM_FOLLOW_JUGGLER + JS_MAX_JUGGLERS) follow = JM_FOLLOW_OFF;
  if (follow == GetCameraFollow()) return;
  ease_camera(kFollowEase);
  SetCameraFollow(follow);
#else
  (void) follow;
#endif
}

int jm_get_follow(void) {
#ifdef JUGGLESAVER_SUPPORT
  return GetCameraFollow();
#else
  return JM_FOLLOW_OFF;
#endif
}

int jm_get_camera_moving(void) {
#ifdef JUGGLESAVER_SUPPORT
  return CameraEasing();
#else
  return 0;
#endif
}

} // extern "C"
