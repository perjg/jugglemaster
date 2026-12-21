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

/*
 * Flat C API over the JMLib facade, shared by the WebAssembly build and the
 * native Apple apps.
 *
 * There is a single engine instance per process (the shader renderer keeps
 * its state in file-level statics). Every function must be called on the
 * thread that owns the GL context, with that context current: setters may
 * create or delete GL objects. Strings returned are owned by the engine and
 * valid until the next call that changes the pattern or style.
 */

#ifndef JM_CAPI_H
#define JM_CAPI_H

#include "core/include/jm_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Values mirror rendering_t, engine_t and object_type_t in jmlib_if.h */
enum {
  JM_RENDER_NONE = 0,
  JM_RENDER_2D = 1,
  JM_RENDER_3D = 2
};

enum {
  JM_ENGINE_JUGGLEMASTER = 0,
  JM_ENGINE_JUGGLESAVER = 1
};

enum {
  JM_OBJECT_DEFAULT = 0,
  JM_OBJECT_BALL = 1,
  JM_OBJECT_CLUB = 2,
  JM_OBJECT_RING = 3,
  JM_OBJECT_FISH = 6  /* clubs drawn as fish, whatever the clubs' style */
};

enum {
  JM_CAMERA_FRONT = 0,
  JM_CAMERA_LEFT = 1,
  JM_CAMERA_BACK = 2,
  JM_CAMERA_RIGHT = 3,
  JM_CAMERA_HIGH = 4,
  JM_CAMERA_TOP = 5  /* straight down; for passing patterns */
};

/* jm_capi_init allocates the engine on the first call (3 Cascade, Normal
   style, 2D) and only resizes on later calls. Returns 1 on success. The
   renderer caches GL objects for the process lifetime, so hosts keep one GL
   context (or a share group) alive for as long as the engine is used. */
JM_API int jm_capi_init(int width, int height);
JM_API void jm_resize(int width, int height);

/* Frame driving. jm_frame advances and draws unless paused; jm_draw redraws
   the current state without advancing; jm_render always advances. */
JM_API void jm_frame(void);
JM_API void jm_draw(void);
JM_API void jm_render(void);
JM_API void jm_set_paused(int paused);
JM_API int jm_get_paused(void);
JM_API void jm_step_frames(int n);
/* Pauses, then has jm_frame play on at the speed set until the pattern's next throw has been made, and stops
 * there (still paused); jm_set_paused ends it sooner. jm_get_stepping is 1 until it stops. */
JM_API void jm_play_to_next_throw(void);
JM_API int jm_get_stepping(void);
/* A tap while moving pauses immediately. While paused, a hit plays up to the
 * selected node's diagram time (which can be negative), and a miss resumes. */
JM_API void jm_tap_diagram(int hit, float time);
/* The destination on the diagram clock, or -1 when no throw is selected. */
JM_API float jm_get_diagram_target(void);
/* Pauses and moves the pattern on by one frame at 60 a second (at the speed set), and draws it */
JM_API void jm_next_frame(void);
JM_API void jm_set_fixed_framerate(float fps);

/* Pattern and style. Setting a pattern picks the engine: JuggleMaster for a
   siteswap it juggles, otherwise JuggleSaver. jm_set_pattern returns 0 and
   keeps the current pattern if no engine takes the site. jm_get_pattern_name
   returns the name of the current pattern.
   A style applies to both engines (JuggleSaver juggles Normal its own way).
   jm_set_style takes a style by name: one given to jm_define_style (a pattern
   file's, as rows of {catch x, catch y}{throw x, throw y}, 4 values a row, at
   most 255 rows), else a built-in one. Defining the current style applies it.
   Style "JuggleSaver" is jm_set_engine(JM_ENGINE_JUGGLESAVER), as older links
   use it.
   jm_set_engine juggles the current pattern with the other engine if it can
   (returns 1 if that engine is juggling it), keeping the style;
   jm_can_switch_engine says whether both engines take the pattern, and
   jm_get_pattern_engine which one jm_set_pattern picked for it. */
JM_API int jm_set_pattern(const char* name, const char* site);
/* jm_set_pattern with a pattern file's height and dwell ratios (#HR, #DR; 0.17
   and 0.5 by default): JuggleMaster uses both, JuggleSaver throws higher or
   lower by the height ratio over its default */
JM_API int jm_set_pattern_ex(const char* name, const char* site, float height, float dwell);
JM_API void jm_set_style(const char* style);
JM_API void jm_define_style(const char* name, const signed char* data, int rows);
JM_API const char* jm_get_pattern_name(void);
JM_API const char* jm_get_style(void);
JM_API int jm_get_engine(void);
JM_API int jm_set_engine(int engine);
JM_API int jm_can_switch_engine(void);
JM_API int jm_get_pattern_engine(void);
JM_API void jm_set_speed(float speed);
JM_API float jm_get_speed(void);

/* Validation: juggleable by an engine (what jm_set_pattern accepts), what
   JuggleMaster juggles, and JuggleSaver syntax */
JM_API int jm_is_valid_pattern(const char* patt);
JM_API int jm_is_valid_jm_pattern(const char* patt);
JM_API int jm_is_valid_js_pattern(const char* patt);
/* How many objects, and how many jugglers, a pattern has (0 if no engine
 * juggles it); does not change what is being juggled */
JM_API int jm_get_object_count(const char* patt);
JM_API int jm_get_pattern_juggler_count(const char* patt);

/* Siteswap display: the current throw is site[start, stop) */
JM_API const char* jm_get_site(void);
JM_API int jm_get_sitepos_start(void);
JM_API int jm_get_sitepos_stop(void);
JM_API void jm_set_show_siteswap(int show);
JM_API int jm_get_show_siteswap(void);

/* Passing: jugglers sharing the current pattern (1 for solo patterns), and
 * whether several jugglers get different body colours (on by default) */
JM_API int jm_get_juggler_count(void);
/* Feeds (one juggler passing to several): how far apart the jugglers being
 * fed stand, width 0 (narrowest) to jm_get_feed_width_count() - 1 (widest;
 * 3, about 1.6 m, by default), and that distance in metres */
JM_API int jm_get_is_feed(void);
JM_API void jm_set_feed_width(int width);
JM_API int jm_get_feed_width(void);
JM_API int jm_get_feed_width_count(void);
JM_API float jm_get_feed_width_metres(int width);
JM_API void jm_set_juggler_colors(int on);
JM_API int jm_get_juggler_colors(void);
/* The floor under the jugglers, the shadows on it and the jugglers' legs: each
 * off (0), on (1) or on for patterns that bounce on the floor (2, the default).
 * The view frames down to the floor while it or the legs show. */
JM_API void jm_set_floor(int mode);
JM_API int jm_get_floor(void);
JM_API void jm_set_shadows(int mode);
JM_API int jm_get_shadows(void);
JM_API void jm_set_legs(int mode);
JM_API int jm_get_legs(void);
/* Draw palms at the wrists in 3D (off by default). */
JM_API void jm_set_hands(int on);
JM_API int jm_get_hands(void);
/* What the scene stands in: black (0, the default), a studio backdrop with a pool
 * of light on the floor and rim lighting (1), a night stage with glowing objects
 * that leave trails (2), or a place with its own ground, where the floor, shadows
 * and legs left on auto show: a sports hall (3), a theatre (4) or a park (5).  The
 * shader renderer only. */
JM_API void jm_set_stage(int stage);
JM_API int jm_get_stage(void);
/* A dotted line along each object's path, the part done in its own colour: none (0, the
 * default), its flight while in the air (1), or its whole throw, on through the hand to
 * its next one (2) */
JM_API void jm_set_trails(int mode);
JM_API int jm_get_trails(void);
/* What colours the objects: each its own (0, the default), the value of its throw
 * (1, the diagrams' colours) or the juggler who throws it (2; for one juggler, the hand).
 * An object takes a throw's colour when it is caught for it. */
JM_API void jm_set_object_coloring(int mode);
JM_API int jm_get_object_coloring(void);
/* Body colour of a juggler as 0xRRGGBB */
JM_API int jm_get_juggler_color(int juggler);

/* Siteswap display rows: one per juggler for passing patterns written per
 * juggler ("4.5p 3 3"), otherwise one row equal to jm_get_site */
JM_API int jm_get_site_rows(void);
JM_API const char* jm_get_row_site(int row);
JM_API int jm_get_row_sitepos_start(int row);
JM_API int jm_get_row_sitepos_stop(int row);

/* Routines: the part of the site being juggled is site[start, stop), and in it each juggler's throw
 * (empty where there is none, as in a transition); jm_get_sitepos_* is the first juggler's throw, or
 * the part when there is none. Empty for anything else. */
JM_API int jm_get_part_start(void);
JM_API int jm_get_part_stop(void);
JM_API int jm_get_part_throw_start(int juggler);
JM_API int jm_get_part_throw_stop(int juggler);

/* A JuggleSaver site as the siteswap display shows it: the throws without what styles them (object
 * letters, positions, snatches, spins and the formation); unchanged for JuggleMaster.
 * jm_shown_site_pos is where the site's position pos (a throw's start or stop) falls in it. */
JM_API const char* jm_shown_site(const char* site);
JM_API int jm_shown_site_pos(const char* site, int pos);

/* Ladder/causal diagram of the current pattern: one period of throws as JSON
 * (see diagram.h; "{}" when there is none), and where the animation is on its
 * clock, in beats into the period */
JM_API const char* jm_get_diagram(void);
JM_API float jm_get_diagram_time(void);
/* The objects as juggled now, for colouring the diagram by object: JSON
 * [{"j":0,"h":1,"t":-1,"c":2,"rgb":16711680},...], the throw each is on (times
 * on the diagram clock, relative to the current period) and its colour */
JM_API const char* jm_get_diagram_objects(void);
/* The current pattern as a sheet: start, throws and passing names per juggler
 * (PatternSheetToJson in diagram.h; "{}" when there is none) */
JM_API const char* jm_get_pattern_sheet(void);

/* A site's throws as text (DiagramKey in diagram.h): two sites juggle the same pattern, in any notation,
 * exactly when their keys are equal. "" when the site is not valid. Leaves the current pattern alone. */
JM_API const char* jm_get_pattern_key(const char* patt);

/* Valid patterns for a number of objects, up to a period and a highest throw (generator.h: GEN_ASYNC, GEN_SYNC or
 * GEN_PASSING; multiplex 1 or 2; GEN_BOUNCE_*; GEN_GROUND | GEN_PRIME | GEN_NO0 | GEN_NO2), shorter periods first
 * and highest throws first, each pattern once, at most limit of them, as JSON:
 * {"patterns":[{"site":"744","ground":1},...],"more":0}. "more" is 1 when the list stops short: the limit was
 * reached or the search ran out of time. Leaves the current pattern alone. */
JM_API const char* jm_generate(int kind, int objects, int maxPeriod, int maxThrow, int multiplex, int bounce,
                               int flags, int limit);

/* A passing pattern in the bars notation ("<3p 3 3|3p 3 3>") as a grid of throws with where each lands, and the
 * problems that keep it from being juggled, as JSON (PassingCheckToJson in passing_check.h). A pattern the checks
 * pass but no engine juggles has the one problem "engine". Leaves the current pattern alone. */
JM_API const char* jm_check_passing(const char* site);

/* The passing editor's edits (passing_grid.h): each takes the site and gives
   it edited, rewriting only the throws it changes; the site unchanged when the
   edit does not apply. Juggler j's beat k thrown as given (a 0 neither passes
   nor crosses; in a "J<n>:" site the value alone says who catches); a copy of
   beat k after it; beat k taken out; another juggler throwing 3s; juggler j
   left out.
   The jm_passing_* functions share one buffer: a string one returns is valid
   until the next jm_passing_* call, so copy it at once. Like the rest of this
   API they run on the engine's thread (they share its checks' state), and
   jm_passing_fixes takes up to its budget there. */
JM_API const char* jm_passing_set_throw(const char* site, int juggler, int beat, int value, int to, int cross);
JM_API const char* jm_passing_insert_beat(const char* site, int beat);
JM_API const char* jm_passing_remove_beat(const char* site, int beat);
JM_API const char* jm_passing_add_juggler(const char* site);
JM_API const char* jm_passing_remove_juggler(const char* site, int juggler);
/* In a "J<n>:" site, the value nearest `value` that juggler j throws to `to` */
JM_API int jm_passing_value_to(const char* site, int juggler, int value, int to);
/* {"canChangeJugglers":true,"maxJugglers":8,"maxValue":35,"editable":[[true,
   ...],...]}: whether jugglers can be added and removed, the limits, and which
   juggler's beats the editor edits itself (single throws in rows not sync) */
JM_API const char* jm_passing_editor(const char* site);
/* Up to max patterns one or two throw changes away that the checks pass, those
   changing the throws the problems are about first, looking for budgetMs at
   most: [{"site":"...","changes":[{"j":0,"k":2,"text":"4p"}]},...] */
JM_API const char* jm_passing_fixes(const char* site, int max, double budgetMs);
/* Juggler j's pass at beat k made straight (diagonal 0: to the partner's hand
   opposite the thrower's) or diagonal by the smallest change that lands it in
   a hand that catches then, one that keeps the pattern working if there is
   one; "" when none does */
JM_API const char* jm_passing_make_pass_type(const char* site, int juggler, int beat, int diagonal);

/* Rendering */
JM_API void jm_set_render_mode(int mode);
JM_API void jm_set_object_type(int type);
JM_API int jm_get_object_type(void);
/* How the objects of a kind (JM_OBJECT_BALL, JM_OBJECT_CLUB or JM_OBJECT_RING) look, whatever chose them:
 * JM_STYLE_RANDOM (the default: picked again for each pattern, the same for every object of the kind) or one
 * of the kind's styles: balls 1 solid, 2 beanbag, 3 stage ball, 4 silicone; clubs 1 standard, 2 slim, 3 fish;
 * rings 1 standard, 2 two-tone */
#define JM_STYLE_RANDOM 0
JM_API void jm_set_object_style(int kind, int style);
JM_API int jm_get_object_style(int kind);
/* The style a library pattern gives its objects of the style's kind while that kind's style is random (its
 * objectStyle: "beanbag", "stage-ball", "silicone-ball", "slim-club", "fish" or "two-tone-ring"); NULL or ""
 * for none. Setting a pattern clears it. */
JM_API void jm_set_pattern_object_style(const char* style);
/* The kinds of object juggled now, as bits: 1 << JM_OBJECT_BALL, JM_OBJECT_CLUB and JM_OBJECT_RING */
JM_API int jm_get_object_kinds(void);
/* How clubs and fish are decorated, whatever chose them: 0 standard, 1 white handle, 2 stripes, 3 bands,
 * 4 single colour, 5 spiral, 6 glitter (DECORATION_XX in jugglesaver.h), or JM_DECORATION_RANDOM for a
 * random one, picked again for each pattern and the same for every club */
#define JM_DECORATION_RANDOM 7
JM_API void jm_set_club_decoration(int decoration);
JM_API int jm_get_club_decoration(void);
JM_API void jm_set_render_debug(int noSpec, int solid);
/* How the night stage's light-up props look: which is 0 trail length (seconds),
 * 1 trail opacity, 2 trail width, 3 halo size, 4 halo opacity */
JM_API void jm_set_night_tuning(int which, float value);
JM_API float jm_get_night_tuning(int which);

/* Whether a new pattern (or style) is juggled into from the one playing, where JuggleSaver juggles
 * both and a transition is found, rather than cut to */
JM_API void jm_set_smooth_changes(int enabled);
JM_API int jm_get_smooth_changes(void);

/* Camera */
JM_API void jm_trackball_start(int x, int y);
JM_API void jm_trackball_move(int x, int y);
JM_API void jm_trackball_wheel(int percent, int horizontal);
JM_API void jm_orbit_camera(float deltaNormX, float deltaNormY);
/* Slides the scene by a drag delta normalized to the view height (positive: right and down), keeping the
 * camera's angle; a preset, a camera or zoom reset and a new pattern centre it again */
JM_API void jm_pan_camera(float deltaNormX, float deltaNormY);
JM_API void jm_toggle_autorotate(void);
JM_API void jm_set_autorotate(int enabled);
JM_API int jm_get_autorotate(void);
JM_API void jm_reset_camera(void);
JM_API void jm_set_camera_angle(float angle);
JM_API void jm_set_camera_preset(int preset);
JM_API void jm_zoom(float delta);
JM_API void jm_reset_zoom(void);
JM_API float jm_get_zoom(void);
/* A preset, a camera or zoom reset, a follow and a tour starting ease the camera there from where it is;
 * jm_get_camera_moving is 1 while it does, for a host that draws only on a change while paused */
JM_API int jm_get_camera_moving(void);

/* How the camera moves on its own while the pattern plays: not at all (JM_MOTION_STILL), turning steadily
 * round (JM_MOTION_ROTATE, auto-rotate: jm_set_autorotate), or on a tour, on through new patterns: slowly
 * round, rising and falling (JM_MOTION_GLIDE), up over the top and back (JM_MOTION_SWEEP), round, in close
 * at the front and out wide at the back (JM_MOTION_ZOOM), or those three one after another in a random order
 * (JM_MOTION_RANDOM). A preset, a camera reset and turning the camera by hand stop it; a camera
 * reset then turns it round again. The zoom and the pan stay the viewer's. */
enum {
  JM_MOTION_STILL = 0,
  JM_MOTION_ROTATE = 1,
  JM_MOTION_GLIDE = 2,
  JM_MOTION_SWEEP = 3,
  JM_MOTION_ZOOM = 4,
  JM_MOTION_RANDOM = 5
};
JM_API void jm_set_camera_motion(int motion);
JM_API int jm_get_camera_motion(void);

/* Whom the camera follows in a pattern with more than one juggler (3D, JuggleSaver): nobody, framing
 * every place the jugglers take (JM_FOLLOW_OFF); the middle of the jugglers, framing them where they
 * are (JM_FOLLOW_ALL); or one juggler, JM_FOLLOW_JUGGLER + the juggler (0 for A), framed as a solo
 * juggler and turning with them, so a preset is that juggler's front, left, ... A pattern without that
 * juggler is framed as with nobody followed. */
enum {
  JM_FOLLOW_OFF = 0,
  JM_FOLLOW_ALL = 1,
  JM_FOLLOW_JUGGLER = 2
};
JM_API void jm_set_follow(int follow);
JM_API int jm_get_follow(void);

#ifdef __cplusplus
}
#endif

#endif /* JM_CAPI_H */
