/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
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

/*
 * The JNI face of jm_capi.h (the engine) and jm_core.h (the apps' shared
 * logic) for net.jugglemaster.engine.Native. The engine's functions run on
 * the thread that owns the GL context; the core's on any thread.
 */

#include <jni.h>

#include <string>

#include "jm_capi.h"
#include "jm_core.h"

namespace {

/* Java strings are UTF-16 and JNI's own UTF-8 is a modified one, so text
   crosses as UTF-16 and is converted here */
std::string utf8(JNIEnv* env, jstring text) {
  std::string out;
  if (!text) return out;
  const jsize length = env->GetStringLength(text);
  const jchar* chars = env->GetStringChars(text, nullptr);
  if (!chars) return out;
  out.reserve(length);
  for (jsize i = 0; i < length; i++) {
    unsigned int c = chars[i];
    if (c >= 0xD800 && c <= 0xDBFF && i + 1 < length && chars[i + 1] >= 0xDC00 && chars[i + 1] <= 0xDFFF) {
      c = 0x10000 + ((c - 0xD800) << 10) + (chars[++i] - 0xDC00);
    } else if (c >= 0xD800 && c <= 0xDFFF) {
      c = 0xFFFD;
    }
    if (c < 0x80) {
      out += static_cast<char>(c);
    } else if (c < 0x800) {
      out += static_cast<char>(0xC0 | (c >> 6));
      out += static_cast<char>(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
      out += static_cast<char>(0xE0 | (c >> 12));
      out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
      out += static_cast<char>(0x80 | (c & 0x3F));
    } else {
      out += static_cast<char>(0xF0 | (c >> 18));
      out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
      out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
      out += static_cast<char>(0x80 | (c & 0x3F));
    }
  }
  env->ReleaseStringChars(text, chars);
  return out;
}

/* A C string as a Java string, null for NULL; bytes that are not UTF-8 become U+FFFD */
jstring javaString(JNIEnv* env, const char* text) {
  if (!text) return nullptr;
  std::u16string out;
  const unsigned char* s = reinterpret_cast<const unsigned char*>(text);
  while (*s) {
    unsigned int c = *s++;
    int more = 0;
    if (c >= 0xF0 && c <= 0xF4) {
      c &= 0x07;
      more = 3;
    } else if (c >= 0xE0 && c < 0xF0) {
      c &= 0x0F;
      more = 2;
    } else if (c >= 0xC2 && c < 0xE0) {
      c &= 0x1F;
      more = 1;
    } else if (c >= 0x80) {
      c = 0xFFFD;
    }
    for (; more > 0; more--) {
      if ((*s & 0xC0) != 0x80) {
        c = 0xFFFD;
        break;
      }
      c = (c << 6) | (*s++ & 0x3F);
    }
    // a code point UTF-16 has no place for
    if ((c >= 0xD800 && c <= 0xDFFF) || c > 0x10FFFF) c = 0xFFFD;
    if (c >= 0x10000) {
      c -= 0x10000;
      out += static_cast<char16_t>(0xD800 + (c >> 10));
      out += static_cast<char16_t>(0xDC00 + (c & 0x3FF));
    } else {
      out += static_cast<char16_t>(c);
    }
  }
  return env->NewString(reinterpret_cast<const jchar*>(out.data()), static_cast<jsize>(out.size()));
}

jm_library* library(jlong handle) { return reinterpret_cast<jm_library*>(handle); }
jm_shuffler* shuffler(jlong handle) { return reinterpret_cast<jm_shuffler*>(handle); }

}  // namespace

#define JNI(type, name) extern "C" JNIEXPORT type JNICALL Java_net_jugglemaster_engine_Native_##name

/* The common shapes: no arguments, one int, one float or one string, giving nothing, an int, a float or a string */
#define VOID_0(name, fn) \
  JNI(void, name)(JNIEnv*, jclass) { fn(); }
#define VOID_I(name, fn) \
  JNI(void, name)(JNIEnv*, jclass, jint a) { fn(a); }
#define VOID_F(name, fn) \
  JNI(void, name)(JNIEnv*, jclass, jfloat a) { fn(a); }
#define VOID_FF(name, fn) \
  JNI(void, name)(JNIEnv*, jclass, jfloat a, jfloat b) { fn(a, b); }
#define VOID_S(name, fn) \
  JNI(void, name)(JNIEnv* env, jclass, jstring a) { fn(utf8(env, a).c_str()); }
#define INT_0(name, fn) \
  JNI(jint, name)(JNIEnv*, jclass) { return fn(); }
#define INT_I(name, fn) \
  JNI(jint, name)(JNIEnv*, jclass, jint a) { return fn(a); }
#define INT_S(name, fn) \
  JNI(jint, name)(JNIEnv* env, jclass, jstring a) { return fn(utf8(env, a).c_str()); }
#define FLOAT_0(name, fn) \
  JNI(jfloat, name)(JNIEnv*, jclass) { return fn(); }
#define STRING_0(name, fn) \
  JNI(jstring, name)(JNIEnv* env, jclass) { return javaString(env, fn()); }
#define STRING_I(name, fn) \
  JNI(jstring, name)(JNIEnv* env, jclass, jint a) { return javaString(env, fn(a)); }
#define STRING_S(name, fn) \
  JNI(jstring, name)(JNIEnv* env, jclass, jstring a) { return javaString(env, fn(utf8(env, a).c_str())); }
#define STRING_L(name, fn) \
  JNI(jstring, name)(JNIEnv* env, jclass, jlong a) { return javaString(env, fn(library(a))); }

/* jm_capi.h */

JNI(jint, capiInit)(JNIEnv*, jclass, jint width, jint height) { return jm_capi_init(width, height); }
JNI(void, resize)(JNIEnv*, jclass, jint width, jint height) { jm_resize(width, height); }
VOID_0(frame, jm_frame)
VOID_0(draw, jm_draw)
VOID_I(setPaused, jm_set_paused)
INT_0(getPaused, jm_get_paused)
VOID_0(playToNextThrow, jm_play_to_next_throw)
INT_0(getStepping, jm_get_stepping)
JNI(void, tapDiagram)(JNIEnv*, jclass, jboolean hit, jfloat time) { jm_tap_diagram(hit, time); }
FLOAT_0(getDiagramTarget, jm_get_diagram_target)
VOID_0(nextFrame, jm_next_frame)

JNI(jint, setPattern)(JNIEnv* env, jclass, jstring name, jstring site, jfloat height, jfloat dwell) {
  return jm_set_pattern_ex(utf8(env, name).c_str(), utf8(env, site).c_str(), height, dwell);
}
VOID_S(setStyle, jm_set_style)
JNI(void, defineStyle)(JNIEnv* env, jclass, jstring name, jbyteArray rows) {
  const jsize count = env->GetArrayLength(rows);
  jbyte* data = env->GetByteArrayElements(rows, nullptr);
  if (!data) return;
  jm_define_style(utf8(env, name).c_str(), reinterpret_cast<const signed char*>(data), count / 4);
  env->ReleaseByteArrayElements(rows, data, JNI_ABORT);
}
STRING_0(getPatternName, jm_get_pattern_name)
STRING_0(getStyle, jm_get_style)
INT_0(getEngine, jm_get_engine)
INT_I(setEngine, jm_set_engine)
INT_0(canSwitchEngine, jm_can_switch_engine)
INT_0(getPatternEngine, jm_get_pattern_engine)
VOID_F(setSpeed, jm_set_speed)
FLOAT_0(getSpeed, jm_get_speed)

INT_S(isValidPattern, jm_is_valid_pattern)
INT_S(isValidJmPattern, jm_is_valid_jm_pattern)
INT_S(isValidJsPattern, jm_is_valid_js_pattern)
INT_S(getObjectCount, jm_get_object_count)
INT_S(getPatternJugglerCount, jm_get_pattern_juggler_count)

STRING_0(getSite, jm_get_site)
INT_0(getSiteposStart, jm_get_sitepos_start)
INT_0(getSiteposStop, jm_get_sitepos_stop)

INT_0(getJugglerCount, jm_get_juggler_count)
INT_0(getIsFeed, jm_get_is_feed)
VOID_I(setFeedWidth, jm_set_feed_width)
INT_0(getFeedWidth, jm_get_feed_width)
INT_0(getFeedWidthCount, jm_get_feed_width_count)
JNI(jfloat, getFeedWidthMetres)(JNIEnv*, jclass, jint width) { return jm_get_feed_width_metres(width); }
VOID_I(setJugglerColors, jm_set_juggler_colors)
INT_0(getJugglerColors, jm_get_juggler_colors)
VOID_I(setHands, jm_set_hands)
INT_0(getHands, jm_get_hands)
VOID_I(setFloor, jm_set_floor)
INT_0(getFloor, jm_get_floor)
VOID_I(setShadows, jm_set_shadows)
INT_0(getShadows, jm_get_shadows)
VOID_I(setLegs, jm_set_legs)
INT_0(getLegs, jm_get_legs)
VOID_I(setStage, jm_set_stage)
INT_0(getStage, jm_get_stage)
VOID_I(setTrails, jm_set_trails)
INT_0(getTrails, jm_get_trails)
VOID_I(setObjectColoring, jm_set_object_coloring)
INT_0(getObjectColoring, jm_get_object_coloring)
INT_I(getJugglerColor, jm_get_juggler_color)

INT_0(getSiteRows, jm_get_site_rows)
STRING_I(getRowSite, jm_get_row_site)
INT_I(getRowSiteposStart, jm_get_row_sitepos_start)
INT_I(getRowSiteposStop, jm_get_row_sitepos_stop)
INT_0(getPartStart, jm_get_part_start)
INT_0(getPartStop, jm_get_part_stop)
INT_I(getPartThrowStart, jm_get_part_throw_start)
INT_I(getPartThrowStop, jm_get_part_throw_stop)
STRING_S(shownSite, jm_shown_site)
JNI(jint, shownSitePos)(JNIEnv* env, jclass, jstring site, jint pos) {
  return jm_shown_site_pos(utf8(env, site).c_str(), pos);
}

STRING_0(getDiagram, jm_get_diagram)
FLOAT_0(getDiagramTime, jm_get_diagram_time)
STRING_0(getDiagramObjects, jm_get_diagram_objects)
STRING_0(getPatternSheet, jm_get_pattern_sheet)
STRING_S(getPatternKey, jm_get_pattern_key)
JNI(jstring, generate)(JNIEnv* env, jclass, jint kind, jint objects, jint maxPeriod, jint maxThrow, jint multiplex,
                       jint bounce, jint flags, jint limit) {
  return javaString(env, jm_generate(kind, objects, maxPeriod, maxThrow, multiplex, bounce, flags, limit));
}

VOID_I(setRenderMode, jm_set_render_mode)
VOID_I(setObjectType, jm_set_object_type)
INT_0(getObjectType, jm_get_object_type)
JNI(void, setObjectStyle)(JNIEnv*, jclass, jint kind, jint style) { jm_set_object_style(kind, style); }
INT_I(getObjectStyle, jm_get_object_style)
VOID_S(setPatternObjectStyle, jm_set_pattern_object_style)
INT_0(getObjectKinds, jm_get_object_kinds)
VOID_I(setClubDecoration, jm_set_club_decoration)
INT_0(getClubDecoration, jm_get_club_decoration)
VOID_I(setSmoothChanges, jm_set_smooth_changes)
INT_0(getSmoothChanges, jm_get_smooth_changes)

VOID_FF(orbitCamera, jm_orbit_camera)
VOID_FF(panCamera, jm_pan_camera)
VOID_I(setCameraMotion, jm_set_camera_motion)
INT_0(getCameraMotion, jm_get_camera_motion)
VOID_I(setFollow, jm_set_follow)
INT_0(getFollow, jm_get_follow)
VOID_0(resetCamera, jm_reset_camera)
VOID_I(setCameraPreset, jm_set_camera_preset)
VOID_F(zoom, jm_zoom)
VOID_0(resetZoom, jm_reset_zoom)
FLOAT_0(getZoom, jm_get_zoom)

/* jm_core.h */

STRING_S(stateFromQuery, jm_state_from_query)
STRING_S(stateToQuery, jm_state_to_query)
STRING_0(stateSchema, jm_state_schema)

JNI(jlong, libraryNew)(JNIEnv* env, jclass, jstring index) {
  return reinterpret_cast<jlong>(jm_library_new(utf8(env, index).c_str()));
}
JNI(jint, libraryAddFile)(JNIEnv* env, jclass, jlong lib, jstring file) {
  return jm_library_add_file(library(lib), utf8(env, file).c_str());
}
JNI(void, libraryFree)(JNIEnv*, jclass, jlong lib) { jm_library_free(library(lib)); }
STRING_L(libraryJson, jm_library_json)
STRING_L(libraryErrors, jm_library_errors)
JNI(jstring, libraryFind)(JNIEnv* env, jclass, jlong lib, jstring site, jstring name, jstring categoryId,
                          jstring style) {
  return javaString(env, jm_library_find(library(lib), utf8(env, site).c_str(), utf8(env, name).c_str(),
                                         utf8(env, categoryId).c_str(), utf8(env, style).c_str()));
}
JNI(jstring, libraryFindCurrent)(JNIEnv* env, jclass, jlong lib, jstring current) {
  return javaString(env, jm_library_find_current(library(lib), utf8(env, current).c_str()));
}
JNI(jstring, libraryCurrentCategory)(JNIEnv* env, jclass, jlong lib, jstring patternId, jstring current) {
  return javaString(
      env, jm_library_current_category(library(lib), utf8(env, patternId).c_str(), utf8(env, current).c_str()));
}
JNI(jstring, libraryPatternsIn)(JNIEnv* env, jclass, jlong lib, jstring categoryId) {
  return javaString(env, jm_library_patterns_in(library(lib), utf8(env, categoryId).c_str()));
}
STRING_L(libraryCategoryGroups, jm_library_category_groups)
JNI(jstring, libraryAdjacentPattern)(JNIEnv* env, jclass, jlong lib, jstring current, jint step) {
  return javaString(env, jm_library_adjacent_pattern(library(lib), utf8(env, current).c_str(), step));
}
JNI(jstring, libraryAdjacentCategory)(JNIEnv* env, jclass, jlong lib, jstring current, jint step) {
  return javaString(env, jm_library_adjacent_category(library(lib), utf8(env, current).c_str(), step));
}
JNI(jstring, librarySearch)(JNIEnv* env, jclass, jlong lib, jstring text, jstring key, jstring keys) {
  return javaString(env, jm_library_search(library(lib), utf8(env, text).c_str(), utf8(env, key).c_str(),
                                           utf8(env, keys).c_str()));
}
STRING_L(libraryExportJm, jm_library_export_jm)
STRING_L(libraryExportJs, jm_library_export_js)
JNI(jstring, libraryStyleRows)(JNIEnv* env, jclass, jlong lib, jstring name) {
  return javaString(env, jm_library_style_rows(library(lib), utf8(env, name).c_str()));
}
JNI(jstring, styleBlock)(JNIEnv* env, jclass, jstring name, jstring rows) {
  return javaString(env, jm_style_block(utf8(env, name).c_str(), utf8(env, rows).c_str()));
}
STRING_S(patternDerive, jm_pattern_derive)
JNI(jstring, patternTitle)(JNIEnv* env, jclass, jstring name, jstring site) {
  return javaString(env, jm_pattern_title(utf8(env, name).c_str(), utf8(env, site).c_str()));
}

JNI(jlong, shufflerNew)(JNIEnv*, jclass, jlong lib) { return reinterpret_cast<jlong>(jm_shuffler_new(library(lib))); }
JNI(void, shufflerFree)(JNIEnv*, jclass, jlong handle) { jm_shuffler_free(shuffler(handle)); }
JNI(jint, shufflerCandidates)(JNIEnv*, jclass, jlong handle) { return jm_shuffler_candidates(shuffler(handle)); }
JNI(jstring, shufflerNext)(JNIEnv* env, jclass, jlong handle, jint seed) {
  return javaString(env, jm_shuffler_next(shuffler(handle), static_cast<unsigned int>(seed)));
}
STRING_0(shufflerSettings, jm_shuffler_settings)

STRING_S(generatorOptions, jm_generator_options)
STRING_0(generatorSchema, jm_generator_schema)
STRING_S(generatorArgs, jm_generator_args)
STRING_0(commands, jm_commands)

JNI(jstring, layoutDiagram)(JNIEnv* env, jclass, jstring mode, jstring diagram, jstring objects, jdouble now,
                            jdouble width, jdouble height) {
  const std::string objectsText = utf8(env, objects);
  return javaString(env, jm_layout_diagram(utf8(env, mode).c_str(), utf8(env, diagram).c_str(),
                                           objects ? objectsText.c_str() : nullptr, now, width, height));
}
JNI(jdouble, layoutStripHeight)(JNIEnv* env, jclass, jstring mode, jstring diagram) {
  return jm_layout_strip_height(utf8(env, mode).c_str(), utf8(env, diagram).c_str());
}
JNI(jstring, layoutTimeline)(JNIEnv* env, jclass, jdouble period, jdouble width) {
  return javaString(env, jm_layout_timeline(period, width));
}
JNI(jint, layoutValueColor)(JNIEnv*, jclass, jdouble beats) { return jm_layout_value_color(beats); }
