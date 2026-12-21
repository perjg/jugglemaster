#include "model.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <locale>

#include <glibmm/main.h>

#include "jm_capi.h"
#include "jm_core.h"
#include "strings.h"

namespace {
// Recent keeps this many of each, as the apps do
constexpr size_t kRecentLimit = 10;
// The zoom keys' steps and the range they keep to, as the Apple apps' (JugglerModel)
constexpr float kZoomStep = 0.05f;
constexpr float kZoomOutStep = 0.2f;
constexpr float kZoomMin = -0.8f;
constexpr float kZoomMax = 0.9f;
// The style older links use for "juggle this with JuggleSaver"
const char* const kJuggleSaverStyle = "JuggleSaver";
const char* const kNormalStyle = "Normal";
// The styles the style picker offers, as the Apple apps' (JugglerModel.styles)
const char* const kStyles[] = {"Normal", "Reverse", "Shower", "Mills Mess", "Center", "Windmill"};
// The web app, which a share link opens (Apple: AppState.webURL)
const char* const kWebLink = "https://jugglemaster.net/";

// "jm" or "js" as an engine (JM_ENGINE_*); none for ""
std::optional<int> engine_id(const std::string& id) {
  if (id == "js") return JM_ENGINE_JUGGLESAVER;
  if (id == "jm") return JM_ENGINE_JUGGLEMASTER;
  return std::nullopt;
}

bool includes_value(const std::vector<std::string>& values, const std::string& value) {
  return std::find(values.begin(), values.end(), value) != values.end();
}

// The value after `value` in `values`, round to the first
std::string next_value(const std::vector<std::string>& values, const std::string& value) {
  const auto at = std::find(values.begin(), values.end(), value);
  return at == values.end() || at + 1 == values.end() ? values.front() : *(at + 1);
}

std::string version_id(int engine) { return engine == JM_ENGINE_JUGGLESAVER ? "js" : "jm"; }

std::string trimmed(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return "";
  return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

jmcore::Json parse(const char* text) {
  jmcore::Json value;
  jmcore::ParseJson(text ? text : "null", &value);
  return value;
}

int object_kind(const std::string& kind) {
  if (kind == "ball") return JM_OBJECT_BALL;
  if (kind == "club") return JM_OBJECT_CLUB;
  if (kind == "ring") return JM_OBJECT_RING;
  return JM_OBJECT_DEFAULT;
}

// The settings applied when the engine starts, in the Apple apps' order; the pattern goes after these
const char* const kEngineSettings[] = {
    "object", "ballStyle", "clubStyle", "ringStyle", "decoration", "colorJugglers", "hands", "smooth", "floor",
    "shadows", "body", "objectColoring", "stage", "trails", "feedWidth",
};
}  // namespace

Model::Model(const std::string& query)
    : state_(parse(jm_state_from_query(query.c_str()))),
      schema_(parse(jm_state_schema())),
      pattern_style_(selected_style()),
      generator_options_(parse(jm_generator_options("null"))),
      generator_schema_(parse(jm_generator_schema())) {}

Model::~Model() { randomizer_.disconnect(); }

bool Model::gl() const { return started_ && (!make_current_ || make_current_()); }

void Model::engine_did_start() {
  started_ = true;
  define_styles();
  apply_state();
}

void Model::apply_state() {
  camera_preset_ = JM_CAMERA_FRONT;
  for (const char* key : kEngineSettings) apply_setting(key);
  apply_pattern();
  for (const char* key : {"mode", "camera", "follow", "speed", "showSiteswap"}) apply_setting(key);
  keep_only_pattern_in_its_engine();
  zoom_ = jm_get_zoom();
  if (flag("randomize")) {
    set_state("randomize", jmcore::Json(false));
    set_randomizing(true);
  }
  notify();
}

void Model::load(const std::string& query) {
  set_randomizing(false);
  state_ = parse(jm_state_from_query(query.c_str()));
  pattern_style_ = selected_style();
  playing_generated_ = false;
  random_two_d_ = false;
  if (!gl()) {
    notify();
    return;
  }
  apply_state();
}

std::string Model::query() const { return jm_state_to_query(jmcore::WriteJson(state_).c_str()); }

std::string Model::share_link() const {
  jmcore::Json shared = state_;
  shared.set("randomize", jmcore::Json(false));
  // what Randomize shows in place of the choices: a pick in 2D, clubs as fish
  if (random_two_d_) shared.set("mode", jmcore::Json("2d"));
  if (random_fish_) shared.set("clubStyle", jmcore::Json("fish"));
  const std::string query = jm_state_to_query(jmcore::WriteJson(shared).c_str());
  return query.empty() ? kWebLink : std::string(kWebLink) + "?" + query;
}

// The library's styles, which jm_set_style then finds by name
void Model::define_styles() {
  if (!library_) return;
  for (const auto& [name, values] : library_->styles().fields) {
    std::vector<signed char> rows;
    for (const auto& value : values.items) rows.push_back(static_cast<signed char>(value.n));
    if (rows.size() >= 4) jm_define_style(name.c_str(), rows.data(), static_cast<int>(rows.size() / 4));
  }
}

// MARK: Settings

std::string Model::choice(const std::string& key) const { return state_.str(key); }

std::vector<std::string> Model::choices(const std::string& key) const {
  std::vector<std::string> values;
  const jmcore::Json* all = schema_.get("choices");
  const jmcore::Json* list = all ? all->get(key) : nullptr;
  if (!list) return values;
  for (const auto& item : list->items) values.push_back(item.str("value"));
  return values;
}

void Model::set_choice(const std::string& key, const std::string& value) {
  if (key == "fixedEngine") {
    set_fixed_engine(value);
    return;
  }
  // choosing a mode ends a 2D pick of Randomize, even the mode already chosen
  const bool leaves_two_d = key == "mode" && random_two_d_;
  if (leaves_two_d) random_two_d_ = false;
  // and choosing objects ends Randomize's fish, even clubs already chosen
  const bool leaves_fish = key == "object" && random_fish_;
  if (choice(key) == value && !leaves_two_d && !leaves_fish) return;
  set_state(key, jmcore::Json(value));
  if (gl()) apply_setting(key);
  notify();
}

bool Model::flag(const std::string& key) const { return state_.flag(key); }

void Model::set_flag(const std::string& key, bool on) {
  if (flag(key) == on) return;
  set_state(key, jmcore::Json(on));
  if (gl()) apply_setting(key);
  notify();
}

void Model::cycle(const std::string& key) {
  const auto values = choices(key);
  if (values.empty()) return;
  set_choice(key, next_value(values, choice(key)));
}

void Model::set_state(const std::string& key, jmcore::Json value) { state_.set(key, std::move(value)); }

Model::Range Model::range(const std::string& key) const {
  const jmcore::Json* ranges = schema_.get("ranges");
  const jmcore::Json* found = ranges ? ranges->get(key) : nullptr;
  if (!found) return {};
  return {found->num("min"), found->num("max"), found->num("step")};
}

void Model::set_number(const std::string& key, double value) {
  const Range limits = range(key);
  if (limits.step > 0) value = limits.min + std::round((value - limits.min) / limits.step) * limits.step;
  if (key == "feedWidth" || key == "randomizeInterval") value = std::round(value);
  if (limits.max > limits.min) value = std::clamp(value, limits.min, limits.max);
  if (value == number(key)) return;
  set_state(key, jmcore::Json(value));
  if (key == "randomizeInterval" && randomizing_) start_randomizer();
  else if (gl()) apply_setting(key);
  notify();
}

void Model::set_fixed_engine(const std::string& engine) {
  if (choice("fixedEngine") == engine) return;
  set_state("fixedEngine", jmcore::Json(engine));
  const auto fixed = engine_id(engine);
  if (gl()) {
    // a library pattern plays its own version for that engine, even when that engine is the one juggling it;
    // else the same site switches engine, keeping the camera as it is (Apple: setFixedEngine)
    const jmcore::Json* p = current_library_pattern();
    if (fixed && p && pattern::only(*p).empty() && pattern::has_version(*p, version_id(*fixed))) {
      play_version(*p, version_id(*fixed), choice("object"));
    } else {
      if (fixed && *fixed != jm_get_engine() && can_switch_engine()) {
        jm_set_engine(*fixed);
        ++pattern_starts_;
        zoom_ = jm_get_zoom();
      }
      set_state("engine", jmcore::Json(engine_param()));
    }
  }
  notify();
}

int Model::engine_value(const std::string& key, const std::string& value) const {
  const jmcore::Json* all = schema_.get("choices");
  const jmcore::Json* list = all ? all->get(key) : nullptr;
  if (list) {
    for (const auto& item : list->items) {
      if (item.str("value") == value) return static_cast<int>(item.num("engine"));
    }
  }
  return 0;
}

void Model::apply_setting(const std::string& key) {
  const auto value = [&] { return engine_value(key, choice(key)); };
  if (key == "object") {
    random_fish_ = false;
    jm_set_object_type(value());
  }
  else if (key == "ballStyle") jm_set_object_style(JM_OBJECT_BALL, value());
  else if (key == "clubStyle") jm_set_object_style(JM_OBJECT_CLUB, value());
  else if (key == "ringStyle") jm_set_object_style(JM_OBJECT_RING, value());
  else if (key == "decoration") jm_set_club_decoration(value());
  else if (key == "floor") jm_set_floor(value());
  else if (key == "shadows") jm_set_shadows(value());
  else if (key == "hands") jm_set_hands(flag(key) ? 1 : 0);
  else if (key == "body") jm_set_legs(value());
  else if (key == "objectColoring") jm_set_object_coloring(value());
  else if (key == "stage") jm_set_stage(value());
  else if (key == "trails") jm_set_trails(value());
  else if (key == "mode") jm_set_render_mode(value());
  else if (key == "colorJugglers") jm_set_juggler_colors(flag(key) ? 1 : 0);
  else if (key == "smooth") jm_set_smooth_changes(flag(key) ? 1 : 0);
  else if (key == "showSiteswap") jm_set_show_siteswap(flag(key) ? 1 : 0);
  else if (key == "camera") {
    jm_set_camera_motion(value());
    if (touring()) camera_preset_.reset();
  }
  else if (key == "follow") jm_set_follow(value());
  else if (key == "speed") jm_set_speed(static_cast<float>(speed()));
  else if (key == "feedWidth") jm_set_feed_width(static_cast<int>(state_.num(key)));
}

// MARK: Pattern and engine

void Model::apply_pattern() {
  const auto set = [this] {
    return set_engine_pattern(state_.str("name"), state_.str("pattern"), state_.str("style"), std::nullopt,
                              state_.num("hr"), state_.num("dr"), engine_id(state_.str("engine")));
  };
  if (!set()) {
    const jmcore::Json* defaults = schema_.get("defaults");
    for (const char* key : {"pattern", "name", "style", "engine", "hr", "dr", "fromLibrary", "categoryId"}) {
      if (const jmcore::Json* value = defaults ? defaults->get(key) : nullptr) set_state(key, *value);
    }
    set();
  }
  apply_object_style();
}

// Sets a pattern, its style and its engine: the one `linked` (a link's) asks for, else the fixed engine, else
// JuggleSaver for smooth changes, else `wanted` (a JuggleSaver library pattern's own), else the one the engine
// picks for the site. Style "JuggleSaver" is the older way to ask for JuggleSaver. The style shown, or none
// (nothing changes) when no engine juggles the site.
std::optional<std::string> Model::set_engine_pattern(const std::string& name, const std::string& site,
                                                     const std::string& style, std::optional<int> wanted,
                                                     double hr, double dr, std::optional<int> linked) {
  if (jm_set_pattern_ex(name.c_str(), site.c_str(), static_cast<float>(hr), static_cast<float>(dr)) != 1) {
    return std::nullopt;
  }
  ++pattern_starts_;
  const bool old_juggle_saver = style == kJuggleSaverStyle;
  const std::string shown = old_juggle_saver ? kNormalStyle : style;
  jm_set_style(shown.c_str());
  std::optional<int> target = linked ? linked : fixed_engine();
  if (!target && flag("smooth")) target = JM_ENGINE_JUGGLESAVER;
  if (!target) target = wanted;
  if (old_juggle_saver) target = JM_ENGINE_JUGGLESAVER;
  if (target) jm_set_engine(*target);
  return shown;
}

double Model::default_number(const std::string& key) const {
  const jmcore::Json* defaults = schema_.get("defaults");
  return defaults ? defaults->num(key) : 0;
}

std::optional<int> Model::fixed_engine() const { return engine_id(state_.str("fixedEngine")); }

std::string Model::engine_param() const {
  const int engine = jm_get_engine();
  const std::string fixed = state_.str("fixedEngine");
  const int fixed_engine = fixed.empty() ? engine : fixed == "js" ? JM_ENGINE_JUGGLESAVER : JM_ENGINE_JUGGLEMASTER;
  if (engine == jm_get_pattern_engine() && fixed_engine == engine) return "";
  return engine == JM_ENGINE_JUGGLESAVER ? "js" : "jm";
}

int Model::engine() const { return started_ ? jm_get_engine() : JM_ENGINE_JUGGLEMASTER; }

// A pattern that plays in one engine stays there; one with both versions switches between them
bool Model::can_switch_engine() const {
  if (!started_) return false;
  const jmcore::Json* p = current_library_pattern();
  if (!p) return jm_can_switch_engine() == 1;
  return pattern::only(*p).empty() &&
         (jm_can_switch_engine() == 1 || (pattern::has_version(*p, "jm") && pattern::has_version(*p, "js")));
}

// The library pattern's own version for that engine when it has one, else the same site in the other engine
void Model::set_engine(int engine) {
  if (!gl() || engine == jm_get_engine()) return;
  if (const jmcore::Json* p = current_library_pattern()) {
    const std::string version = version_id(engine);
    const std::string only = pattern::only(*p);
    if (pattern::has_version(*p, version) && (only.empty() || only == version)) {
      play_version(*p, version, choice("object"));
      return;
    }
  }
  jm_set_engine(engine);
  ++pattern_starts_;
  // A new engine starts from its own camera; keep the preset chosen
  if (camera_preset_ && !touring()) {
    jm_set_camera_preset(*camera_preset_);
    sync_camera();
  }
  zoom_ = jm_get_zoom();
  set_state("engine", jmcore::Json(engine_param()));
  notify();
}

// MARK: Speed

const std::vector<double>& Model::speed_steps() {
  static const std::vector<double> steps = {0.1, 0.25, 0.5, 0.75, 1, 1.25, 1.5, 2, 2.5, 3};
  return steps;
}

const std::vector<double>& Model::speed_choices() {
  static const std::vector<double> choices = {0.25, 0.5, 0.75, 1};
  return choices;
}

std::string Model::speed_label(double multiple) {
  char text[32];
  std::snprintf(text, sizeof text, "%g×", std::round(multiple * 100) / 100);
  return text;
}

double Model::speed() const { return state_.num("speed"); }

double Model::speed_multiple() const {
  const jmcore::Json* defaults = schema_.get("defaults");
  return speed() / (defaults ? defaults->num("speed", 3) : 3);
}

void Model::set_speed_multiple(double multiple) {
  const jmcore::Json* defaults = schema_.get("defaults");
  const jmcore::Json* ranges = schema_.get("ranges");
  const jmcore::Json* range = ranges ? ranges->get("speed") : nullptr;
  double value = std::round(multiple * (defaults ? defaults->num("speed", 3) : 3) * 100) / 100;
  if (range) value = std::clamp(value, range->num("min", value), range->num("max", value));
  if (value == speed()) return;
  set_state("speed", jmcore::Json(value));
  if (gl()) apply_setting("speed");
  notify();
}

void Model::step_speed(int direction) {
  const double epsilon = 0.001;
  const double now = speed_multiple();
  const auto& steps = speed_steps();
  double next = direction > 0 ? steps.back() : steps.front();
  if (direction > 0) {
    for (double step : steps) {
      if (step > now + epsilon) { next = step; break; }
    }
  } else {
    for (auto it = steps.rbegin(); it != steps.rend(); ++it) {
      if (*it < now - epsilon) { next = *it; break; }
    }
  }
  set_speed_multiple(next);
}

// MARK: Playback

bool Model::is_paused() const { return started_ && jm_get_paused() != 0; }

void Model::set_paused(bool paused) {
  if (!started_ || is_paused() == paused) return;
  jm_set_paused(paused ? 1 : 0);
  hold_randomizer();
  notify();
}

void Model::toggle_pause() { set_paused(!is_paused()); }

void Model::play_to_next_throw() {
  if (!started_) return;
  jm_play_to_next_throw();
  hold_randomizer();
  notify();
}

void Model::next_frame() {
  if (!started_) return;
  jm_next_frame();
  hold_randomizer();
  notify();
}

// MARK: Objects

namespace {
bool has_own_objects() {
  return jm_get_engine() == JM_ENGINE_JUGGLESAVER || jm_get_pattern_engine() == JM_ENGINE_JUGGLESAVER;
}
}  // namespace

std::string Model::displayed_object() const {
  const std::string object = choice("object");
  return object.empty() && started_ && !has_own_objects() ? "ball" : object;
}

std::vector<std::string> Model::objects_offered() const {
  auto values = choices("object");
  if (started_ && !has_own_objects()) values.erase(std::remove(values.begin(), values.end(), ""), values.end());
  return values;
}

void Model::next_object() {
  const auto offered = objects_offered();
  if (offered.empty()) return;
  const auto at = std::find(offered.begin(), offered.end(), displayed_object());
  choose_object(at == offered.end() || at + 1 == offered.end() ? offered.front() : *(at + 1));
}

void Model::choose_object(const std::string& object) {
  const jmcore::Json* p = current_library_pattern();
  if (p && gl() && pattern::has_object_sites(*p) && jm_get_engine() == JM_ENGINE_JUGGLESAVER) {
    const auto play = pattern::play(*p, "js", object_site_name(object));
    if (play && play->site != state_.str("pattern")) {
      play_version(*p, "js", object);
      return;
    }
  }
  set_choice("object", object);
}

void Model::set_object(const std::string& object) {
  set_state("object", jmcore::Json(object));
  if (gl()) apply_setting("object");
  notify();
}

std::string Model::object_site_name(const std::string& object) const {
  return object == "club" && choice("clubStyle") == "fish" ? "fish" : object;
}

std::vector<std::string> Model::look_kinds() const {
  const std::string shown = displayed_object();
  if (!shown.empty()) return {shown};
  std::vector<std::string> kinds;
  const int juggled = started_ ? jm_get_object_kinds() : 0;
  for (const char* kind : {"ball", "club", "ring"}) {
    if (juggled & (1 << object_kind(kind))) kinds.push_back(kind);
  }
  return kinds;
}

std::string Model::look_setting(const std::string& kind) { return kind + "Style"; }

// MARK: Camera

void Model::set_camera_preset(int preset) {
  camera_preset_ = preset;
  if (gl()) {
    jm_set_camera_preset(preset);
    zoom_ = jm_get_zoom();
    sync_camera();
  }
  notify();
}

void Model::orbit(float dx, float dy) {
  if (!gl()) return;
  const bool notice = camera_preset_.has_value() || choice("camera") != "still";
  camera_preset_.reset();
  jm_orbit_camera(dx, dy);
  sync_camera();
  if (notice) notify();
}

void Model::pan(float dx, float dy) {
  if (!gl()) return;
  const bool notice = camera_preset_.has_value();
  camera_preset_.reset();
  jm_pan_camera(dx, dy);
  if (notice) notify();
}

void Model::zoom_by(float delta) {
  if (!gl()) return;
  jm_zoom(delta);
  zoom_ = jm_get_zoom();
  notify();
}

// A step towards the framed view never passes it, so out then in comes back to it
void Model::zoom_in() { zoom_by(zoom_ < -0.005f ? std::min(kZoomOutStep, -zoom_) : kZoomStep); }
void Model::zoom_out() { zoom_by(-(zoom_ > 0.005f ? std::min(kZoomStep, zoom_) : kZoomOutStep)); }

void Model::reset_zoom() {
  if (!gl()) return;
  jm_reset_zoom();
  zoom_ = jm_get_zoom();
  notify();
}

bool Model::can_zoom_in() const { return zoom_ < kZoomMax - 0.005f; }
bool Model::can_zoom_out() const { return zoom_ > kZoomMin + 0.005f; }

void Model::toggle_rotate() { set_choice("camera", choice("camera") == "still" ? "rotate" : "still"); }

void Model::sync_camera() {
  const jmcore::Json* all = schema_.get("choices");
  const jmcore::Json* list = all ? all->get("camera") : nullptr;
  if (!list) return;
  const int motion = jm_get_camera_motion();
  for (const auto& item : list->items) {
    if (static_cast<int>(item.num("engine")) == motion) set_state("camera", jmcore::Json(item.str("value")));
  }
}

bool Model::touring() {
  const int motion = jm_get_camera_motion();
  return motion >= JM_MOTION_GLIDE && motion <= JM_MOTION_RANDOM;
}

std::vector<std::string> Model::follow_choices() const {
  const int jugglers = started_ ? jm_get_juggler_count() : 1;
  if (jugglers < 2) return {"off"};
  std::vector<std::string> values = choices("follow");
  values.resize(std::min(values.size(), static_cast<size_t>(2 + jugglers)));
  return values;
}

void Model::cycle_follow() {
  const auto values = follow_choices();
  if (values.size() > 1) set_choice("follow", next_value(values, choice("follow")));
}

// MARK: Library patterns

jmcore::Json Model::current() const {
  jmcore::Json current = jmcore::Json::MakeObject();
  current.set("name", state_.str("name"));
  current.set("site", state_.str("pattern"));
  current.set("categoryId", state_.str("categoryId"));
  current.set("style", state_.str("style"));
  current.set("fromLibrary", state_.flag("fromLibrary"));
  return current;
}

const jmcore::Json* Model::current_library_pattern() const {
  if (!library_ || !flag("fromLibrary")) return nullptr;
  const std::string key = jmcore::WriteJson(current());
  if (!current_cache_ || current_cache_->first != key) current_cache_.emplace(key, library_->find_current(current()));
  return library_->pattern(current_cache_->second);
}

std::string Model::current_category_id() const {
  const jmcore::Json* p = current_library_pattern();
  return p ? library_->current_category(pattern::id(*p), current()) : "";
}

std::string Model::selected_style() const {
  const std::string style = state_.str("style");
  return style.empty() || style == kJuggleSaverStyle ? kNormalStyle : style;
}

std::vector<std::string> Model::search(const std::string& text) const {
  if (!library_) return {};
  return library_->search(text, [this](const std::string& site) {
    const auto at = keys_.find(site);
    if (at != keys_.end()) return at->second;
    return keys_[site] = jm_get_pattern_key(site.c_str());
  });
}

bool Model::apply(const jmcore::Json& p, const std::string& category_id) {
  if (!gl()) return false;
  set_randomizing(false);
  const auto played = juggle(p, "", "", category_id);
  if (!played) return false;
  push_recent(p, *played);
  return true;
}

// A library pattern: `version` (by default the one it opens in, which follows the fixed engine) in its own
// engine and style, with JuggleSaver's site for `object` when it has one. A pattern that plays in one engine
// only stays in it whatever the fixed engine.
std::optional<Model::LibraryPlay> Model::juggle(const jmcore::Json& p, const std::string& version,
                                                const std::string& object, const std::string& category_id) {
  const auto fixed = fixed_engine();
  const std::string chosen = !version.empty() ? version : pattern::open_version(p, fixed ? version_id(*fixed) : "");
  auto play = pattern::play(p, chosen, object);
  if (!play) play = pattern::play(p, pattern::open_version(p, ""), object);
  if (!play) return std::nullopt;
  const std::string category = category_id.empty() ? pattern::home_category(p) : category_id;
  // a version asked for plays in its own engine, whatever the fixed engine
  const std::string only = pattern::only(p);
  const auto linked = engine_id(!only.empty() ? only : version);
  if (!apply_played(pattern::name(p), play->site, play->style, engine_id(chosen), category, play->hr, play->dr,
                    linked)) {
    return std::nullopt;
  }
  return LibraryPlay{chosen, *play, category};
}

bool Model::apply_played(const std::string& name, const std::string& site, const std::string& style,
                         std::optional<int> wanted, const std::string& category_id, double hr, double dr,
                         std::optional<int> linked) {
  const auto shown = set_engine_pattern(name, site, style, wanted, hr, dr, linked);
  if (!shown) return false;
  pattern_did_change(name, site, *shown, true, category_id);
  set_state("hr", jmcore::Json(hr));
  set_state("dr", jmcore::Json(dr));
  return true;
}

void Model::pattern_did_change(const std::string& name, const std::string& site, const std::string& style,
                               bool from_library, const std::string& category_id) {
  playing_generated_ = false;
  pattern_style_ = style;
  if (name != state_.str("name") || site != state_.str("pattern")) show_title(name, site);
  // Setting a pattern re-centers the camera, unless a tour turns it
  if (!touring()) camera_preset_ = JM_CAMERA_FRONT;
  zoom_ = jm_get_zoom();
  // JuggleSaver patterns carry their own objects
  if (jm_get_engine() == JM_ENGINE_JUGGLESAVER) {
    set_state("object", jmcore::Json(""));
    apply_setting("object");
  }
  set_state("name", jmcore::Json(name));
  set_state("pattern", jmcore::Json(site));
  set_state("style", jmcore::Json(style));
  set_state("engine", jmcore::Json(engine_param()));
  set_state("hr", jmcore::Json(default_number("hr")));
  set_state("dr", jmcore::Json(default_number("dr")));
  set_state("fromLibrary", jmcore::Json(from_library));
  set_state("categoryId", jmcore::Json(category_id));
  sync_camera();
  apply_object_style();
  notify();
}

// The library pattern's own look for its objects of that look's kind
void Model::apply_object_style() {
  const jmcore::Json* p = current_library_pattern();
  jm_set_pattern_object_style(p ? p->str("objectStyle").c_str() : "");
}

// Plays `version` of a library pattern (the engine switch, or a site made for the chosen object), keeping the
// objects chosen and every other setting
void Model::play_version(const jmcore::Json& p, const std::string& version, const std::string& object) {
  if (!juggle(p, version, object_site_name(object), current_category_id())) return;
  set_object(object);
}

// A pattern that plays in one engine only plays its own version there, whatever a link asked for; true if it
// had to be played again
bool Model::keep_only_pattern_in_its_engine() {
  const jmcore::Json* p = current_library_pattern();
  if (!p) return false;
  const std::string only = pattern::only(*p);
  if (only.empty() || version_id(jm_get_engine()) == only) return false;
  play_version(*p, only, choice("object"));
  return true;
}

bool Model::submit_siteswap(const std::string& text) {
  if (!gl()) return false;
  set_randomizing(false);
  const std::string site = trimmed(text);
  if (site.empty()) return false;
  const auto style = set_engine_pattern(site, site, selected_style(), std::nullopt, default_number("hr"),
                                        default_number("dr"), std::nullopt);
  if (!style) return false;
  pattern_did_change(site, site, *style, false, "");
  push_recent(RecentSiteswap{site, *style});
  return true;
}

bool Model::step_pattern(int step) {
  if (const auto index = generated_index()) {
    const auto& patterns = generated().patterns;
    const auto count = static_cast<long>(patterns.size());
    const long next = ((static_cast<long>(*index) + step) % count + count) % count;
    set_randomizing(false);
    return play_generated(patterns[static_cast<size_t>(next)].site, selected_style());
  }
  if (!library_ || !gl() || !current_library_pattern()) return false;
  const std::string category = current_category_id();
  const jmcore::Json* next = library_->pattern(library_->adjacent_pattern(current(), step));
  return next && play_stepped(*next, category);
}

bool Model::step_category(int step) {
  if (!library_ || !gl()) return false;
  const auto next = library_->adjacent_category(current(), step);
  const jmcore::Json* first = next ? library_->pattern(next->second) : nullptr;
  return first && play_stepped(*first, next->first);
}

// In the engine being used where the pattern has its version, keeping the objects chosen (with the site
// JuggleSaver has for them)
bool Model::play_stepped(const jmcore::Json& next, const std::string& category_id) {
  const int before = jm_get_engine();
  const std::string own = version_id(before);
  const bool free = pattern::only(next).empty();
  const std::string version = pattern::has_version(next, own) && free ? own : "";
  set_randomizing(false);
  const std::string object = choice("object");
  if (!juggle(next, version, object_site_name(object), category_id)) return false;
  set_object(object);
  if (jm_get_engine() != before && free && jm_can_switch_engine() == 1) set_engine(before);
  return true;
}

// MARK: Style

std::vector<std::string> Model::style_choices() const {
  std::vector<std::string> styles(std::begin(kStyles), std::end(kStyles));
  if (std::find(styles.begin(), styles.end(), pattern_style_) == styles.end()) styles.insert(styles.begin(), pattern_style_);
  return styles;
}

std::string Model::style_title(const std::string& style) const {
  const std::string site = state_.str("pattern");
  const bool own_throws = site.find("@(") != std::string::npos || site.find(">(") != std::string::npos;
  return style == kNormalStyle && engine() == JM_ENGINE_JUGGLESAVER && own_throws ? str::styleAsWritten() : style;
}

void Model::set_style(const std::string& style) {
  if (style == state_.str("style")) return;
  set_state("style", jmcore::Json(style));
  if (gl()) {
    jm_set_style(style.c_str());
    // JuggleSaver starts the pattern again in the new style, from its own camera; a diagram pause waiting is dropped
    ++pattern_starts_;
    zoom_ = jm_get_zoom();
    sync_camera();
  }
  notify();
}

// MARK: Siteswap

std::optional<SiteswapValidation> Model::validate(const std::string& text) {
  const std::string site = trimmed(text);
  if (site.empty()) return std::nullopt;
  return SiteswapValidation{jm_is_valid_jm_pattern(site.c_str()) == 1, jm_is_valid_js_pattern(site.c_str()) == 1,
                            jm_is_valid_pattern(site.c_str()) == 1};
}

// MARK: Generator

void Model::set_generator_options(const std::string& json) {
  jmcore::Json options = parse(jm_generator_options(json.c_str()));
  if (jmcore::WriteJson(options) == jmcore::WriteJson(generator_options_)) return;
  generator_options_ = std::move(options);
  notify();
}

Model::Range Model::generator_range(const std::string& key) const {
  const jmcore::Json* ranges = generator_schema_.get("ranges");
  const jmcore::Json* found = ranges ? ranges->get(key) : nullptr;
  if (!found) return {};
  return {found->num("min"), found->num("max"), 1};
}

const GeneratorResult& Model::generated() const {
  const std::string key = jmcore::WriteJson(generator_options_);
  if (generated_ && generated_->first == key) return generated_->second;
  const jmcore::Json args = parse(jm_generator_args(key.c_str()));
  const auto arg = [&args](const char* name) { return static_cast<int>(args.num(name)); };
  const jmcore::Json list = parse(jm_generate(arg("kind"), arg("objects"), arg("maxPeriod"), arg("maxThrow"),
                                              arg("multiplex"), arg("bounce"), arg("flags"), arg("limit")));
  GeneratorResult result;
  if (const jmcore::Json* patterns = list.get("patterns")) {
    for (const jmcore::Json& pattern : patterns->items) {
      result.patterns.push_back({pattern.str("site"), pattern.num("ground") == 1});
    }
  }
  result.more = list.num("more") == 1;
  generated_.emplace(key, std::move(result));
  return generated_->second;
}

std::optional<size_t> Model::generated_index() const {
  if (!playing_generated_ || flag("fromLibrary")) return std::nullopt;
  const auto& patterns = generated().patterns;
  const std::string site = state_.str("pattern");
  for (size_t i = 0; i < patterns.size(); ++i) {
    if (patterns[i].site == site) return i;
  }
  return std::nullopt;
}

bool Model::play_generated(const std::string& site, const std::string& style) {
  if (!gl()) return false;
  const auto shown = set_engine_pattern(site, site, style, std::nullopt, default_number("hr"), default_number("dr"),
                                        std::nullopt);
  if (!shown) return false;
  pattern_did_change(site, site, *shown, false, "");
  playing_generated_ = true;
  notify();
  return true;
}

bool Model::choose_generated(const std::string& site) {
  set_randomizing(false);
  if (!play_generated(site, selected_style())) return false;
  push_recent(RecentSiteswap{site, selected_style()});
  return true;
}

bool Model::is_favorite_siteswap(const std::string& site) const {
  return std::any_of(recent_siteswaps_.begin(), recent_siteswaps_.end(),
                     [&site](const RecentSiteswap& item) { return item.site == site && item.favorite; });
}

// MARK: Recent

namespace {
bool same_entry(const RecentPattern& a, const RecentPattern& b) { return a.site == b.site && a.style == b.style; }
bool same_entry(const RecentSiteswap& a, const RecentSiteswap& b) { return a.site == b.site; }

// What a favourite was saved with, which its entry keeps when it is played again
void keep_saved(RecentPattern& item, const RecentPattern& favorite) {
  if (!item.object) item.object = favorite.object;
}
void keep_saved(RecentSiteswap&, const RecentSiteswap&) {}

// Puts `item` first, favourites ahead of the rest; re-adding a favourite keeps it one
template <typename Item>
void push_item(std::vector<Item>& items, Item item) {
  for (const Item& entry : items) {
    if (!same_entry(entry, item) || !entry.favorite) continue;
    item.favorite = true;
    keep_saved(item, entry);
  }
  items.erase(std::remove_if(items.begin(), items.end(), [&](const Item& entry) { return same_entry(entry, item); }),
              items.end());
  items.insert(items.begin(), std::move(item));
  std::stable_partition(items.begin(), items.end(), [](const Item& entry) { return entry.favorite; });
  if (items.size() > kRecentLimit) items.resize(kRecentLimit);
}

template <typename Item>
bool remove_item(std::vector<Item>& items, const Item& item) {
  const auto size = items.size();
  items.erase(std::remove_if(items.begin(), items.end(), [&](const Item& entry) { return same_entry(entry, item); }),
              items.end());
  return items.size() != size;
}

// Toggles the entry's favourite and moves favourites ahead; `change` adjusts it as it becomes one (true) or not
template <typename Item>
bool toggle_item(std::vector<Item>& items, const Item& item, const std::function<void(Item&, bool)>& change) {
  bool found = false;
  for (Item& entry : items) {
    if (!same_entry(entry, item)) continue;
    entry.favorite = !entry.favorite;
    if (change) change(entry, entry.favorite);
    found = true;
  }
  std::stable_partition(items.begin(), items.end(), [](const Item& entry) { return entry.favorite; });
  return found;
}
}  // namespace

void Model::push_recent(const jmcore::Json& p, const LibraryPlay& played) {
  RecentPattern item;
  item.name = pattern::name(p);
  item.site = played.play.site;
  item.style = played.play.style;
  item.category_id = played.category_id;
  item.category_label = library_->category_label(played.category_id);
  item.engine = played.version == "js" ? "js" : "";
  item.hr = played.play.hr;
  item.dr = played.play.dr;
  push_recent(std::move(item));
}

void Model::push_recent(RecentPattern item) {
  push_item(recent_patterns_, std::move(item));
  notify();
}

void Model::push_recent(RecentSiteswap item) {
  push_item(recent_siteswaps_, std::move(item));
  notify();
}

void Model::toggle_favorite(const RecentPattern& item) {
  const jmcore::Json* current = current_library_pattern();
  const bool is_current =
      item.site == state_.str("pattern") ||
      (current && library_ && library_->find(item.site, item.name, item.category_id, "") == pattern::id(*current));
  const std::string object = choice("object");
  const bool changed = toggle_item<RecentPattern>(recent_patterns_, item, [&](RecentPattern& entry, bool favorite) {
    if (!favorite) entry.object.reset();
    else if (is_current) entry.object = object;
  });
  if (changed) notify();
}

void Model::toggle_favorite(const RecentSiteswap& item) {
  if (toggle_item<RecentSiteswap>(recent_siteswaps_, item, nullptr)) notify();
}

void Model::toggle_favorite_siteswap(const std::string& site) {
  for (const RecentSiteswap& item : recent_siteswaps_) {
    if (item.site == site) {
      toggle_favorite(RecentSiteswap(item));
      return;
    }
  }
  push_recent(RecentSiteswap{site, selected_style(), true});
}

std::string Model::category_label(const RecentPattern& item) const {
  const jmcore::Json* p = library_ ? library_->pattern(library_->find(item.site, item.name, item.category_id, ""))
                                   : nullptr;
  if (!p) return item.category_label;
  const std::string label =
      library_->category_label(pattern::in_category(*p, item.category_id) ? item.category_id : pattern::home_category(*p));
  return label.empty() ? item.category_label : label;
}

void Model::remove_recent(const RecentPattern& item) {
  if (remove_item(recent_patterns_, item)) notify();
}

void Model::remove_recent(const RecentSiteswap& item) {
  if (remove_item(recent_siteswaps_, item)) notify();
}

std::string Model::recent_patterns_json() const {
  jmcore::Json list = jmcore::Json::MakeArray();
  for (const RecentPattern& item : recent_patterns_) {
    jmcore::Json entry = jmcore::Json::MakeObject();
    entry.set("name", item.name);
    entry.set("data", item.site);
    entry.set("style", item.style);
    entry.set("categoryId", item.category_id);
    entry.set("categoryName", item.category_label);
    if (!item.engine.empty()) entry.set("engine", item.engine);
    entry.set("hr", item.hr);
    entry.set("dr", item.dr);
    entry.set("favorite", item.favorite);
    if (item.object) entry.set("object", *item.object);
    list.push(std::move(entry));
  }
  return jmcore::WriteJson(list);
}

std::string Model::recent_siteswaps_json() const {
  jmcore::Json list = jmcore::Json::MakeArray();
  for (const RecentSiteswap& item : recent_siteswaps_) {
    jmcore::Json entry = jmcore::Json::MakeObject();
    entry.set("site", item.site);
    entry.set("style", item.style);
    entry.set("favorite", item.favorite);
    list.push(std::move(entry));
  }
  return jmcore::WriteJson(list);
}

void Model::restore_recent(const std::string& patterns, const std::string& siteswaps) {
  recent_patterns_.clear();
  recent_siteswaps_.clear();
  for (const jmcore::Json& entry : parse(patterns.c_str()).items) {
    if (entry.kind != jmcore::Json::Object || entry.str("data").empty()) continue;
    RecentPattern item;
    item.name = entry.str("name");
    item.site = entry.str("data");
    item.style = entry.str("style");
    item.category_id = entry.str("categoryId");
    item.category_label = entry.str("categoryName");
    item.engine = entry.str("engine");
    item.hr = entry.num("hr", default_number("hr"));
    item.dr = entry.num("dr", default_number("dr"));
    item.favorite = entry.flag("favorite");
    if (const jmcore::Json* object = entry.get("object"); object && object->kind == jmcore::Json::String) {
      item.object = object->s;
    }
    recent_patterns_.push_back(std::move(item));
  }
  for (const jmcore::Json& entry : parse(siteswaps.c_str()).items) {
    if (entry.kind != jmcore::Json::Object || entry.str("site").empty()) continue;
    recent_siteswaps_.push_back({entry.str("site"), entry.str("style"), entry.flag("favorite")});
  }
  if (recent_patterns_.size() > kRecentLimit) recent_patterns_.resize(kRecentLimit);
  if (recent_siteswaps_.size() > kRecentLimit) recent_siteswaps_.resize(kRecentLimit);
  notify();
}

bool Model::apply_recent(const RecentPattern& recent) {
  if (!gl()) return false;
  const RecentPattern item = recent;
  set_randomizing(false);
  const jmcore::Json* p = library_ ? library_->pattern(library_->find(item.site, item.name, item.category_id, ""))
                                   : nullptr;
  const std::string category = !p ? item.category_id
                               : pattern::in_category(*p, item.category_id) ? item.category_id
                                                                            : pattern::home_category(*p);
  const bool juggle_saver = item.engine == "js" || item.style == kJuggleSaverStyle;
  // a favourite comes back with its objects, and with the site its JuggleSaver version has for them
  std::optional<std::string> object = item.object;
  if (object && !includes_value(choices("object"), *object)) object.reset();
  std::string site = item.site;
  if (object && juggle_saver && p) {
    if (const auto play = pattern::object_play(*p, *object)) site = play->site;
  }
  if (!apply_played(item.name, site, item.style,
                    juggle_saver ? std::optional<int>(JM_ENGINE_JUGGLESAVER) : std::nullopt, category, item.hr,
                    item.dr, p ? engine_id(pattern::only(*p)) : std::nullopt)) {
    return false;
  }
  if (object) set_object(*object);
  RecentPattern pushed = item;
  if (p) {
    pushed.category_id = category;
    pushed.category_label = library_->category_label(category);
  }
  push_recent(std::move(pushed));
  return true;
}

bool Model::apply_recent(const RecentSiteswap& recent) {
  if (!gl()) return false;
  const RecentSiteswap item = recent;
  set_randomizing(false);
  const auto style =
      set_engine_pattern(item.site, item.site, item.style, std::nullopt, default_number("hr"),
                         default_number("dr"), std::nullopt);
  if (!style) return false;
  pattern_did_change(item.site, item.site, *style, false, "");
  push_recent(item);
  return true;
}

// MARK: Randomize

void Model::set_randomizing(bool on) {
  on = on && library_ && started_;
  if (flag("randomize") != on) set_state("randomize", jmcore::Json(on));
  if (on == randomizing_) return;
  randomizing_ = on;
  randomizer_.disconnect();
  title_.emit("");
  if (on) {
    show_random_pattern();
    start_randomizer();
  } else if (random_two_d_) {
    random_two_d_ = false;
    // the mode Randomize may have left for a pick in 2D
    if (gl()) apply_setting("mode");
  }
  notify();
}

void Model::randomize_now() {
  if (!randomizing_) {
    set_randomizing(true);
    return;
  }
  show_random_pattern();
  start_randomizer();
  notify();
}

// The next pick in randomizeInterval seconds, and every randomizeInterval seconds after
void Model::hold_randomizer() {
  if (!randomizing_) return;
  if (is_paused()) randomizer_.disconnect();
  else if (!randomizer_.connected()) start_randomizer();
}

void Model::start_randomizer() {
  randomizer_.disconnect();
  if (is_paused()) return;
  const auto seconds = static_cast<unsigned int>(std::max(1.0, state_.num("randomizeInterval")));
  randomizer_ = Glib::signal_timeout().connect_seconds(
      [this] {
        show_random_pattern();
        return true;
      },
      seconds);
}

// The shuffler's next pick (skipping any the engine refuses), with its objects, engine and 2D; with a fixed
// engine every pick plays in it where it can
void Model::show_random_pattern() {
  if (!library_ || !gl()) return;
  const auto fixed = fixed_engine();
  for (int attempt = 0; attempt < 5; ++attempt) {
    const jmcore::Json pick = library_->next_random_pick();
    const jmcore::Json* p = pick.kind == jmcore::Json::Object ? library_->pattern(pick.str("pattern")) : nullptr;
    if (!p) return;
    const std::string version = fixed ? pattern::open_version(*p, version_id(*fixed)) : pick.str("version");
    const std::string object = pick.str("object");
    const auto played = juggle(*p, version, object);
    if (!played) continue;
    if (!fixed && pick.flag("switchEngine") && jm_can_switch_engine() == 1) {
      jm_set_engine(version == "js" ? JM_ENGINE_JUGGLEMASTER : JM_ENGINE_JUGGLESAVER);
      set_state("engine", jmcore::Json(engine_param()));
    }
    set_object(object == "fish" ? "club" : object);
    // fish are clubs drawn as fish, leaving the clubs' chosen look as it is
    if (object == "fish") {
      jm_set_object_type(JM_OBJECT_FISH);
      random_fish_ = true;
    }
    random_two_d_ = pick.flag("twoD") && jm_get_engine() == JM_ENGINE_JUGGLEMASTER;
    jm_set_render_mode(engine_value("mode", random_two_d_ ? "2d" : choice("mode")));
    // starting Randomize cleared the title, and a pick of the pattern already playing does not show it again
    show_title(state_.str("name"), state_.str("pattern"));
    return;
  }
}

void Model::show_title(const std::string& name, const std::string& site) {
  const jmcore::Json title = parse(jm_pattern_title(name.c_str(), site.c_str()));
  title_.emit(title.kind == jmcore::Json::String ? title.s : "");
}

// MARK: Info

std::string Model::info_name() const {
  const std::string name = state_.str("name");
  return name.empty() && started_ ? jm_get_pattern_name() : name;
}

namespace {
std::string decimal(double value) {
  char text[32];
  std::snprintf(text, sizeof text, "%.3f", value);
  std::string shown = text;
  shown.erase(shown.find_last_not_of('0') + 1);
  if (!shown.empty() && shown.back() == '.') shown.pop_back();
  // the C library formats in the C locale (kept for the engines); the user's locale gives the decimal mark
  if (const auto dot = shown.find('.'); dot != std::string::npos) {
    try {
      shown[dot] = std::use_facet<std::numpunct<char>>(std::locale("")).decimal_point();
    } catch (const std::runtime_error&) {
    }
  }
  return shown;
}
}  // namespace

std::vector<InfoItem> Model::info_items() const {
  std::vector<InfoItem> items;
  if (!started_) return items;
  const jmcore::Json* p = current_library_pattern();
  const int engine = jm_get_engine();
  const std::string style = jm_get_style();
  const std::string site = state_.str("pattern");

  if (p) items.push_back({str::infoCategory(), library_->category_label(current_category_id())});
  if (const jmcore::Json* credits = p ? p->get("credits") : nullptr; credits && !credits->items.empty()) {
    std::string text;
    for (const auto& credit : credits->items) text += (text.empty() ? "" : ", ") + credit.s;
    items.push_back({str::infoCredits(), text});
  }
  items.push_back({str::infoEngine(), engine == JM_ENGINE_JUGGLESAVER ? str::engineJuggleSaver()
                                                                       : str::engineJuggleMaster()});
  if (const int objects = jm_get_object_count(site.c_str()); objects > 0) {
    items.push_back({str::infoObjects(), std::to_string(objects)});
  }
  items.push_back({str::infoJugglers(), std::to_string(jm_get_juggler_count())});
  // the library version's height and dwell ratios for the engine juggling it
  if (p) {
    const jmcore::Json* version = p->get(version_id(engine));
    if (version && version->kind == jmcore::Json::Object) {
      const jmcore::Json* defaults = schema_.get("defaults");
      if (engine == JM_ENGINE_JUGGLEMASTER) {
        items.push_back({str::infoRatios(), decimal(version->num("hr")) + " / " + decimal(version->num("dr"))});
      } else if (version->get("hr")) {
        items.push_back({str::infoRatios(),
                         decimal(version->num("hr")) + " / " + decimal(defaults ? defaults->num("dr") : 0.5)});
      }
    }
  }
  items.push_back({str::infoSite(), site, true});
  const std::string shown = jm_shown_site(site.c_str());
  if (shown != site) items.push_back({str::infoShownSite(), shown, true});
  const std::string juggled = jm_get_site();
  if (juggled != site && juggled != shown) items.push_back({str::infoJuggledSite(), juggled, true});
  items.push_back({str::infoStyle(), style});

  // JuggleSaver places its own throws unless a style other than Normal is chosen
  std::string rows;
  if (style != kNormalStyle) {
    if (const jmcore::Json* own = library_ ? library_->styles().get(style) : nullptr) rows = jmcore::WriteJson(*own);
  } else if (engine == JM_ENGINE_JUGGLEMASTER) {
    rows = jm_library_style_rows(nullptr, kNormalStyle);
  }
  if (!rows.empty()) {
    const jmcore::Json lines = parse(jm_style_block(style.c_str(), rows.c_str()));
    std::string text;
    for (size_t i = 1; i < lines.items.size(); ++i) text += (text.empty() ? "" : "\n") + lines.items[i].s;
    if (!text.empty()) items.push_back({str::infoStyleData(), text, true});
  }
  return items;
}
