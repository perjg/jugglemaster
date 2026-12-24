/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#include "include/jm_core.h"

#include "core.h"
#include "query.h"

#include <math.h>
#include <vector>
#include <stdlib.h>
#include <string.h>

namespace jmcore {
namespace {

// A setting with a few values: the value in the state, in the link ("" for none: the first choice, the
// default, is never written) and for the engine (-1 when the engine has no setter for it)
struct Choice {
  const char* value;
  const char* param;
  int engine;
};

struct ChoiceSetting {
  const char* key;
  const char* param;
  std::vector<Choice> choices;
  bool nullDefault;  // the default is null in the state, not its value
};

// Values mirror jm_capi.h (JM_RENDER_*, JM_OBJECT_*, JM_MOTION_*, JM_FOLLOW_*, jm_set_floor, ...); follow
// names the jugglers A to H
const std::vector<ChoiceSetting>& ChoiceSettings() {
  static const std::vector<ChoiceSetting> settings = {
      {"engine", "engine", {{"", "", -1}, {"jm", "jm", -1}, {"js", "js", -1}}, false},
      {"fixedEngine", "fixengine", {{"", "", -1}, {"jm", "jm", -1}, {"js", "js", -1}}, false},
      {"mode", "mode", {{"3d", "", 2}, {"2d", "2d", 1}}, false},
      {"object",
       "object",
       {{"", "", 0},
        {"ball", "ball", 1},
        {"club", "club", 2},
        {"ring", "ring", 3}},
       false},
      {"ballStyle",
       "balls",
       {{"random", "", 0}, {"solid", "solid", 1}, {"beanbag", "beanbag", 2}, {"stage", "stage", 3},
        {"silicone", "silicone", 4}},
       false},
      {"clubStyle", "clubs", {{"random", "", 0}, {"standard", "standard", 1}, {"slim", "slim", 2}, {"fish", "fish", 3}},
       false},
      {"ringStyle", "rings", {{"random", "", 0}, {"standard", "standard", 1}, {"two-tone", "two-tone", 2}}, false},
      {"decoration",
       "decoration",
       {{"standard", "", 0},
        {"white-handle", "white-handle", 1},
        {"stripes", "stripes", 2},
        {"bands", "bands", 3},
        {"single", "single", 4},
        {"spiral", "spiral", 5},
        {"glitter", "glitter", 6},
        {"random", "random", 7}},
       false},
      {"camera",
       "camera",
       {{"still", "", 0},
        {"rotate", "rotate", 1},
        {"glide", "glide", 2},
        {"sweep", "sweep", 3},
        {"zoom", "zoom", 4},
        {"random", "random", 5}},
       false},
      {"follow",
       "follow",
       {{"off", "", 0},
        {"all", "all", 1},
        {"a", "a", 2},
        {"b", "b", 3},
        {"c", "c", 4},
        {"d", "d", 5},
        {"e", "e", 6},
        {"f", "f", 7},
        {"g", "g", 8},
        {"h", "h", 9}},
       false},
      {"floor", "floor", {{"auto", "", 2}, {"on", "1", 1}, {"off", "0", 0}}, false},
      {"shadows", "shadows", {{"auto", "", 2}, {"on", "1", 1}, {"off", "0", 0}}, false},
      {"body", "body", {{"auto", "", 2}, {"torso", "torso", 0}, {"full", "full", 1}}, false},
      {"objectColoring", "ocolor", {{"object", "", 0}, {"throw", "throw", 1}, {"thrower", "thrower", 2}}, false},
      {"stage",
       "stage",
       {{"plain", "", 0},
        {"studio", "studio", 1},
        {"night", "night", 2},
        {"hall", "hall", 3},
        {"theatre", "theatre", 4},
        {"park", "park", 5}},
       false},
      {"trails", "trails", {{"off", "", 0}, {"air", "air", 1}, {"full", "full", 2}}, false},
      {"diagram", "diagram", {{"", "", -1}, {"ladder", "ladder", -1}, {"causal", "causal", -1}}, true},
      {"diagramColoring", "dcolor", {{"plain", "", -1}, {"throw", "throw", -1}, {"object", "object", -1}}, false},
      {"diagramSide", "dside", {{"bottom", "", -1}, {"left", "left", -1}, {"right", "right", -1}}, false},
  };
  return settings;
}

// On or off: written as `on` when it differs from the default
struct FlagSetting {
  const char* key;
  const char* param;
  bool fallback;
};

const FlagSetting kFlags[] = {
    {"smooth", "smooth", false},       {"showSiteswap", "siteswap", false}, {"fromLibrary", "lib", false},
    {"colorJugglers", "jcolors", true}, {"hands", "hands", false}, {"randomize", "random", false},
};

struct NumberSetting {
  const char* key;
  const char* param;
  double min, max, fallback;
  bool integer;
};

// hr and dr are JMLib's #HR and #DR limits (jmlib.h); interval is Randomize's seconds per pattern
const NumberSetting kNumbers[] = {
    {"hr", "hr", 0.04, 1.0, 0.17, false},
    {"dr", "dr", 0.1, 0.9, 0.5, false},
    {"speed", "speed", 0.1, 10, 3, false},
    {"feedWidth", "feed", 0, 5, 3, true},
    {"randomizeInterval", "interval", 10, 60, 20, true},
};
const double kIntervalStep = 5;

const char* kDefaultPattern = "3";
const char* kDefaultName = "3 Cascade";
const char* kDefaultStyle = "Normal";

// The settings a browser remembers between visits: a link's value replaces the remembered one, and one the
// link leaves out is put back (autorotate as older visits remembered it, read as camera=rotate)
const char* kRemembered[] = {"siteswap", "autorotate", "feed",  "speed", "interval", "diagram",
                             "dcolor",   "dside",      "mode",  "fixengine", "smooth", "body", "hands",
                             "floor",    "shadows",    "ocolor", "stage", "trails", "balls",
                             "clubs",    "rings",      "decoration", "camera"};

bool IsRemembered(const std::string& param) {
  for (const char* p : kRemembered)
    if (param == p) return true;
  return false;
}

bool ValidNumber(const NumberSetting& s, double v) {
  return isfinite(v) && v >= s.min && v <= s.max && (!s.integer || v == floor(v));
}

const Choice* FindChoice(const ChoiceSetting& s, const std::string& value, bool byParam) {
  for (const Choice& c : s.choices)
    if (value == (byParam ? c.param : c.value)) return &c;
  return nullptr;
}

Json ChoiceValue(const ChoiceSetting& s, const Choice& c) {
  return s.nullDefault && &c == &s.choices[0] ? Json() : Json(c.value);
}

// The order the web app has always written its links in
const char* kOrder[] = {"pattern", "name",  "style", "engine", "fixedEngine", "smooth", "hr", "dr", "mode",
                        "showSiteswap", "camera", "follow", "fromLibrary", "categoryId", "object",
                        "ballStyle", "clubStyle", "ringStyle", "decoration", "speed",
                        "colorJugglers", "hands", "floor", "shadows", "body", "objectColoring", "stage", "trails",
                        "feedWidth", "randomize", "randomizeInterval", "diagram", "diagramColoring",
                        "diagramSide"};

const ChoiceSetting* ChoiceFor(const std::string& key) {
  for (const ChoiceSetting& s : ChoiceSettings())
    if (key == s.key) return &s;
  return nullptr;
}
const FlagSetting* FlagFor(const std::string& key) {
  for (const FlagSetting& s : kFlags)
    if (key == s.key) return &s;
  return nullptr;
}
const NumberSetting* NumberFor(const std::string& key) {
  for (const NumberSetting& s : kNumbers)
    if (key == s.key) return &s;
  return nullptr;
}

Json Defaults() {
  Json state = Json::MakeObject();
  for (const char* key : kOrder) {
    if (const ChoiceSetting* s = ChoiceFor(key)) state.set(key, ChoiceValue(*s, s->choices[0]));
    else if (const FlagSetting* s = FlagFor(key)) state.set(key, s->fallback);
    else if (const NumberSetting* s = NumberFor(key)) state.set(key, s->fallback);
  }
  state.set("pattern", kDefaultPattern).set("name", kDefaultName).set("style", kDefaultStyle).set("categoryId", "");
  return state;
}

Json FromQuery(const Query& q) {
  Json state = Defaults();
  const std::string* pattern = q.Get("pattern");
  const std::string* name = q.Get("name");
  if (pattern) state.set("pattern", *pattern);
  if (name) state.set("name", *name);
  else if (pattern && *pattern != kDefaultPattern) state.set("name", *pattern);
  if (const std::string* style = q.Get("style")) state.set("style", *style);
  if (const std::string* cat = q.Get("cat")) state.set("categoryId", *cat);
  for (const ChoiceSetting& s : ChoiceSettings()) {
    const std::string* v = q.Get(s.param);
    const Choice* c = v && !v->empty() ? FindChoice(s, *v, true) : nullptr;
    if (c) state.set(s.key, ChoiceValue(s, *c));
  }
  // older links chose fish as an object of their own: clubs, in the fish style
  const std::string* object = q.Get("object");
  if (object && *object == "fish") {
    state.set("object", "club");
    if (!q.Get("clubs")) state.set("clubStyle", "fish");
  }
  for (const FlagSetting& s : kFlags) {
    const std::string* v = q.Get(s.param);
    state.set(s.key, s.fallback ? !(v && *v == "0") : (v && *v == "1"));
  }
  for (const NumberSetting& s : kNumbers) {
    const std::string* v = q.Get(s.param);
    double n = v ? JsNumber(*v) : s.fallback;
    if (ValidNumber(s, n)) state.set(s.key, n);
  }
  // older links turned the camera round with autorotate=1
  const std::string* autorotate = q.Get("autorotate");
  if (!q.Get("camera") && autorotate && *autorotate == "1") state.set("camera", "rotate");
  return state;
}

// A state from the apps; what is missing or not valid takes the default
Json FromJson(const Json& given) {
  Json state = Defaults();
  if (given.kind != Json::Object) return state;
  for (const char* key : {"pattern", "name", "style", "categoryId"}) {
    const Json* v = given.get(key);
    if (v && v->kind == Json::String) state.set(key, v->s);
  }
  for (const ChoiceSetting& s : ChoiceSettings()) {
    const Json* v = given.get(s.key);
    const Choice* c = v && v->kind == Json::String ? FindChoice(s, v->s, false) : nullptr;
    if (c) state.set(s.key, ChoiceValue(s, *c));
  }
  for (const FlagSetting& s : kFlags) {
    const Json* v = given.get(s.key);
    if (v && v->kind == Json::Bool) state.set(s.key, v->b);
  }
  for (const NumberSetting& s : kNumbers) {
    const Json* v = given.get(s.key);
    if (v && v->kind == Json::Number && ValidNumber(s, v->n)) state.set(s.key, v->n);
  }
  // older states turned the camera round with autoRotate
  const Json* autoRotate = given.get("autoRotate");
  if (!given.get("camera") && autoRotate && autoRotate->kind == Json::Bool && autoRotate->b)
    state.set("camera", "rotate");
  return state;
}

Query ToQuery(const Json& state) {
  Query q;
  std::string pattern = state.str("pattern"), name = state.str("name");
  for (const char* key : kOrder) {
    if (!strcmp(key, "pattern")) {
      if (pattern != kDefaultPattern) q.Add("pattern", pattern);
    } else if (!strcmp(key, "name")) {
      if (name != pattern && name != kDefaultName) q.Add("name", name);
    } else if (!strcmp(key, "style")) {
      if (state.str("style") != kDefaultStyle) q.Add("style", state.str("style"));
    } else if (!strcmp(key, "categoryId")) {
      if (!state.str("categoryId").empty()) q.Add("cat", state.str("categoryId"));
    } else if (const ChoiceSetting* s = ChoiceFor(key)) {
      const Json* v = state.get(key);
      const Choice* c = v && v->kind == Json::String ? FindChoice(*s, v->s, false) : nullptr;
      if (c && c != &s->choices[0]) q.Add(s->param, c->param);
    } else if (const FlagSetting* s = FlagFor(key)) {
      if (state.flag(key, s->fallback) != s->fallback) q.Add(s->param, s->fallback ? "0" : "1");
    } else if (const NumberSetting* s = NumberFor(key)) {
      double n = state.num(key, s->fallback);
      if (n != s->fallback) q.Add(s->param, FormatNumber(n));
    }
  }
  // the web app opens a random pattern for a link that says nothing
  if (q.pairs.empty()) q.Add("pattern", pattern);
  return q;
}

Json Schema() {
  Json ranges = Json::MakeObject();
  for (const NumberSetting& s : kNumbers) {
    Json range = Json::MakeObject();
    range.set("min", s.min).set("max", s.max);
    if (!strcmp(s.key, "randomizeInterval")) range.set("step", kIntervalStep);
    ranges.set(s.key, range);
  }
  Json choices = Json::MakeObject();
  for (const ChoiceSetting& s : ChoiceSettings()) {
    Json list = Json::MakeArray();
    for (const Choice& c : s.choices) {
      Json choice = Json::MakeObject();
      choice.set("value", ChoiceValue(s, c));
      if (c.engine >= 0) choice.set("engine", c.engine);
      list.push(choice);
    }
    choices.set(s.key, list);
  }
  Json schema = Json::MakeObject();
  schema.set("defaults", Defaults()).set("ranges", ranges).set("choices", choices);
  return schema;
}

}  // namespace
}  // namespace jmcore

using namespace jmcore;

extern "C" {

const char* jm_state_from_query(const char* query) {
  return Returned(FromQuery(Query::Parse(query ? query : "")));
}

const char* jm_state_to_query(const char* state) {
  return Returned(ToQuery(FromJson(ReadArgument(state))).Serialize());
}

const char* jm_state_merge_remembered(const char* query, const char* remembered) {
  Query q = Query::Parse(query ? query : "");
  Json saved = ReadArgument(remembered);
  for (const auto& f : saved.fields)
    if (f.second.kind == Json::String && IsRemembered(f.first) && !q.Get(f.first)) q.Add(f.first, f.second.s);
  return Returned(q.Serialize());
}

const char* jm_state_remembered(const char* query) {
  Query q = Query::Parse(query ? query : "");
  Json saved = Json::MakeObject();
  for (const char* p : kRemembered)
    if (const std::string* v = q.Get(p)) saved.set(p, *v);
  return Returned(saved);
}

const char* jm_state_schema(void) {
  return Returned(Schema());
}

}  // extern "C"
