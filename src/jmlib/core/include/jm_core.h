/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

/*
 * The apps' shared logic: what every port does the same way around the
 * engine (links, the pattern library, Randomize, the diagrams' layout, the
 * command table).
 *
 * The core has no GL and no engine state, so any thread may call it. Values
 * cross as JSON text. A string returned is owned by the core and valid until
 * the next core call on the same thread.
 */

#ifndef JM_CORE_H
#define JM_CORE_H

#include "jm_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The core's version: the JSON it reads and writes changes only with it */
JM_API int jm_core_version(void);

/*
 * Links: the settings the apps keep in a link's query string, as an object
 * {"pattern":"3","name":"3 Cascade","style":"Normal","mode":"3d","speed":3,...}
 * (jm_state_schema lists every field with its default).
 */

/* The settings in a query string (with or without the "?"); what is missing
   or not valid takes the default */
JM_API const char* jm_state_from_query(const char* query);
/* The query string for settings, without the "?": only what differs from the
   defaults, in the order the web app has always written, or the pattern when
   nothing does */
JM_API const char* jm_state_to_query(const char* state);
/* The settings a browser remembers between visits, from a query string, as
   {"speed":"2",...}; and a query string with the remembered ones it leaves out
   put back */
JM_API const char* jm_state_remembered(const char* query);
JM_API const char* jm_state_merge_remembered(const char* query, const char* remembered);
/* {"defaults":{...},"ranges":{"speed":{"min":0.1,"max":10},...},
   "choices":{"floor":[{"value":"auto","engine":2},...],...}}: every setting's
   default, the numbers' ranges, and the values of the settings with a few,
   with the engine's value for each where the engine has a setter for it */
JM_API const char* jm_state_schema(void);

/*
 * The pattern library (data/library, data/library/schema.json). A library is
 * read once and not changed after, so several threads may query it. Queries
 * name patterns and categories by id.
 *
 * jm_library_json gives the whole library with every default filled in:
 * {"patterns":[...],"categories":[{"id","name","path","label","parentId",
 * "leaf"},...],"styles":{"Mills Mess":[catch x, catch y, throw x, throw y,
 * ...],...}}, each pattern with "derived" (jm_pattern_derive).
 *
 * "current" is the pattern playing as a link records it:
 * {"name","site","categoryId","style","fromLibrary"}.
 */
typedef struct jm_library jm_library;

/* A library from index.json (null if it does not read), then each file it
   lists (jm_library_files), in order; 0 if a file does not read */
JM_API jm_library* jm_library_new(const char* index);
JM_API int jm_library_add_file(jm_library* lib, const char* file);
JM_API void jm_library_free(jm_library* lib);
JM_API const char* jm_library_files(jm_library* lib);
JM_API const char* jm_library_json(jm_library* lib);
/* What did not read: ["tricks.json: line 12: unexpected character",...] */
JM_API const char* jm_library_errors(jm_library* lib);

/* The id of a pattern written with the site: one named `name` first, then
   one in categoryId, then one whose version with that site has the style
   ("JuggleSaver" for "Normal" in older links); "" when there is none */
JM_API const char* jm_library_find(jm_library* lib, const char* site, const char* name, const char* categoryId,
                                   const char* style);
/* The current pattern's id when it comes from the library, else "" */
JM_API const char* jm_library_find_current(jm_library* lib, const char* current);
/* The category a pattern is browsed in: the link's when it is in it, else
   its home (its first) */
JM_API const char* jm_library_current_category(jm_library* lib, const char* patternId, const char* current);
/* The ids of the patterns in a category, in the library's order */
JM_API const char* jm_library_patterns_in(jm_library* lib, const char* categoryId);
/* The categories with patterns grouped under their parent's path, as the
   menus list them: [{"title":"Passing › 2 jugglers","categories":[ids]},...] */
JM_API const char* jm_library_category_groups(jm_library* lib);
/* The pattern `step` places on in the current one's category, wrapping at
   either end; "" when the current pattern is not from the library */
JM_API const char* jm_library_adjacent_pattern(jm_library* lib, const char* current, int step);
/* The category `step` places on in the menus' order (those with patterns,
   wrapping) and its first pattern: {"categoryId","pattern"}; from a typed
   siteswap the first or last category; null for an empty library */
JM_API const char* jm_library_adjacent_category(jm_library* lib, const char* current, int step);
/* The ids of the patterns whose name or a site holds the text (ignoring
   case). With `key`, the engine's same-throws key of the text
   (jm_get_pattern_key), and `keys`, {pattern id: key of its first site},
   text with a digit also finds the same throws in another notation */
JM_API const char* jm_library_search(jm_library* lib, const char* text, const char* key, const char* keys);

/* The library in the classic file formats: JuggleMaster's patterns.jm and
   JuggleSaver's pattern list (moresites.txt) */
JM_API const char* jm_library_export_jm(jm_library* lib);
JM_API const char* jm_library_export_js(jm_library* lib);
/* A style's rows, Normal's built in (null when there is none), and the lines
   a classic file writes for a style */
JM_API const char* jm_library_style_rows(jm_library* lib, const char* name);
JM_API const char* jm_style_block(const char* name, const char* rows);

/* What the apps read off a pattern (JSON as a pattern file writes it):
   {"sites":[...],"open":{"":"js","jm":"jm","js":"js"},"plays":{"jm":{"site",
   "style","hr","dr"},"js":{...},"jsObjects":{"club":{...}}},"siteVersions":
   {site:"jm"|"js"},"toy":false,"shownSite":"531"}: every site, the version it
   opens in by the fixed engine, what each version plays (JuggleSaver's for
   each object it has a site for), each site's version (JuggleSaver's first),
   whether it is a toy, and the site to show after its name ("" when it is
   long, places its throws or is the name) */
JM_API const char* jm_pattern_derive(const char* pattern);
/* The name to show next to a site: the name, or null when it only repeats
   the site (ignoring white space and case) */
JM_API const char* jm_pattern_title(const char* name, const char* site);

/*
 * Randomize: library patterns picked at random. Tutorials, toys and extreme
 * patterns are left out, at least every fifth pick is a passing pattern, and
 * none of the last ten picks comes up again. Now and then a pick plays in the
 * other engine, or in 2D. The library must outlive the shuffler, and no file
 * may be added to it after.
 */
typedef struct jm_shuffler jm_shuffler;
JM_API jm_shuffler* jm_shuffler_new(jm_library* lib);
JM_API void jm_shuffler_free(jm_shuffler* shuffler);
/* How many patterns it picks from */
JM_API int jm_shuffler_candidates(jm_shuffler* shuffler);
/* The next pick, its random choices made from `seed` (the app's own random
   numbers): {"pattern":id,"version":"jm"|"js","switchEngine":bool,
   "object":null|"ball"|"club"|"ring","twoD":bool}, or null when the
   library has nothing to offer. switchEngine plays the version's site in the
   other engine; object null keeps the pattern's own objects. */
JM_API const char* jm_shuffler_next(jm_shuffler* shuffler, unsigned int seed);
/* {"objectsMin","objectsMax","passingEvery","recentLimit","twoDOneIn",
   "otherEngineOneIn"} */
JM_API const char* jm_shuffler_settings(void);

/*
 * The siteswap generator's choices, as the apps keep them on the device:
 * {"kind":"async"|"sync"|"passing","objects":3,"period":5,"maxThrow":7,
 * "multiplex":false,"bounce":"off"|"lift"|"force","prime":true,
 * "ground":false,"no0":true,"no2":true}.
 */
/* Choices from storage: a whole number out of range is clamped, anything
   else not valid takes the default */
JM_API const char* jm_generator_options(const char* options);
/* {"defaults":{...},"ranges":{"objects":{"min","max"},...},"limit":500} */
JM_API const char* jm_generator_schema(void);
/* jm_generate's arguments for the choices: {"kind","objects","maxPeriod",
   "maxThrow","multiplex","bounce","flags","limit"} */
JM_API const char* jm_generator_args(const char* options);

/*
 * The command table: what the quick bar, the keyboard and the help screen can
 * do, in the order they are shown. Titles are each port's strings, by id.
 *
 * {"groups":["patterns",...],
 *  "commands":[{"id":"patternBrowser","group":"patterns","keys":["p"]},...],
 *  "quickControls":[{"id":"category"},...],"defaultPinned":["category",...]}
 *
 * A command's keys are the characters that run it, the first the one shown;
 * a letter runs it in either case. The quick controls are what the quick bar
 * can show, and those pinned to it at first. A command or control with
 * "needs" is only where the platform has that: "fullScreenWindow", a window
 * that can go full screen. A port leaves out an id it does not have.
 */
JM_API const char* jm_commands(void);

/*
 * The ladder and causal diagrams' layout in a strip of width x height
 * points, time running along the width, from the engine's diagram
 * (jm_get_diagram) and, to colour each throw by its object, the engine's
 * objects (jm_get_diagram_objects; null for none). `now` is the engine's
 * diagram clock (jm_get_diagram_time).
 *
 * ladder: {"rails":[{"juggler","hand","y"}],"rungs":[x,...],"curves":[{"kind":
 * "self"|"cross"|"hold"|"pass","beats","from":{"x","y"},"control","to",
 * "object"?,"objectColor"?}],"nodes":[{"at","time","label","current",
 * "labelSide"}],"nowX"}; causal: {"rows":[{"juggler","hand"|null,"y"}],
 * "arrows":[{"beats","from","control","to","pass","current","objectColor"?}],
 * "nodes":[...],"nowX"}. A curve's object is where its object is now, if in
 * the air; colours are 0xRRGGBB. null when there is no diagram, or no size.
 */
JM_API const char* jm_layout_diagram(const char* mode, const char* diagram, const char* objects, double now,
                                     double width, double height);
/* The points a strip needs across: ladders two rails per juggler, causal
   diagrams a row per juggler and another for each whose hands throw
   together */
JM_API double jm_layout_strip_height(const char* mode, const char* diagram);
/* Where a strip of this width shows now, the points a beat takes and the
   beats shown before and after now: {"nowX","beatWidth","before","after"} */
JM_API const char* jm_layout_timeline(double period, double width);
/* The colour (0xRRGGBB) for a throw of this many beats */
JM_API int jm_layout_value_color(double beats);

#ifdef __cplusplus
}
#endif

#endif /* JM_CORE_H */
