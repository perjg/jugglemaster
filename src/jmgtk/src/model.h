// The juggler's settings, as a link holds them (jm_state_*), and how they reach the engine.
#pragma once

#include <sigc++/connection.h>
#include <sigc++/signal.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/json.h"
#include "library.h"

// A library pattern in Recent, as it was played (Apple: RecentPattern)
struct RecentPattern {
  std::string name;
  std::string site;
  std::string style;
  std::string category_id;
  std::string category_label;
  // "js" for a JuggleSaver version
  std::string engine;
  double hr = 0;
  double dr = 0;
  bool favorite = false;
  // The objects a favourite was saved with ("" for the pattern's own), as a link names them
  std::optional<std::string> object;
};

// A typed siteswap in Recent, with the style it was juggled in
struct RecentSiteswap {
  std::string site;
  std::string style;
  bool favorite = false;
};

// Which engines juggle a typed siteswap (Apple: SiteswapValidation)
struct SiteswapValidation {
  bool juggle_master = false;
  bool juggle_saver = false;
  // Whether submitting it juggles it
  bool valid = false;
};

// A pattern the generator lists
struct GeneratedPattern {
  std::string site;
  // Passes through the ground state
  bool ground = false;
};

// What the generator lists, shorter periods first and highest throws first
struct GeneratorResult {
  std::vector<GeneratedPattern> patterns;
  // The list stops short: there are more
  bool more = false;
};

// One labelled value of the pattern info; a site or style data is code, shown in a fixed-width font
struct InfoItem {
  std::string label;
  std::string text;
  bool code = false;
};

class Model {
public:
  // Makes the engine's GL context current; false when there is none
  using MakeCurrent = std::function<bool()>;

  // The settings of a link's query string; what it leaves out takes the default
  explicit Model(const std::string& query = "");
  ~Model();

  void set_make_current(MakeCurrent make_current) { make_current_ = std::move(make_current); }
  // The pattern library; set before the engine starts
  void set_library(std::unique_ptr<Library> library) { library_ = std::move(library); }
  const Library* library() const { return library_.get(); }
  // Applies every setting to the engine; call with the context current, once the engine has started
  void engine_did_start();
  bool is_started() const { return started_; }
  // Switches to the settings of a link's query string, ending Randomize (a link may start it again)
  void load(const std::string& query);
  // The settings as a link's query string, without the "?"
  std::string query() const;
  // A link to the web app with what is juggled now and how; never one that starts Randomize
  std::string share_link() const;

  // Emitted when a setting or what the engine juggles changes
  sigc::signal<void()>& signal_changed() { return changed_; }
  // Emitted with the name to show for a while after switching to another pattern; "" hides it
  sigc::signal<void(const std::string&)>& signal_title() { return title_; }

  // Settings with a few values (jm_state_schema's choices): their value, the values offered, and setting one
  std::string choice(const std::string& key) const;
  std::vector<std::string> choices(const std::string& key) const;
  void set_choice(const std::string& key, const std::string& value);
  bool flag(const std::string& key) const;
  void set_flag(const std::string& key, bool on);
  // The next of a setting's values, round to the first
  void cycle(const std::string& key);
  // Numbers (jm_state_schema's ranges): their value, range and step (0 for any), and setting one within the range
  double number(const std::string& key) const { return state_.num(key); }
  struct Range {
    double min = 0;
    double max = 0;
    double step = 0;
  };
  Range range(const std::string& key) const;
  void set_number(const std::string& key, double value);
  // Opens every pattern in that engine where it can ("" for each pattern's own, "jm", "js"), starting with this one
  void set_fixed_engine(const std::string& engine);

  // Speed, also as a multiple of the default (1×)
  double speed() const;
  double speed_multiple() const;
  void set_speed_multiple(double multiple);
  // One SpeedMultiple step faster (1) or slower (-1)
  void step_speed(int direction);
  static const std::vector<double>& speed_steps();
  static const std::vector<double>& speed_choices();
  static std::string speed_label(double multiple);

  bool is_paused() const;
  void set_paused(bool paused);
  void toggle_pause();
  // Pauses, then plays on until the pattern's next throw has been made (jm_play_to_next_throw)
  void play_to_next_throw();
  // Pauses and moves on one frame (jm_next_frame)
  void next_frame();

  // JM_ENGINE_* juggling now, and whether the pattern can switch to the other one
  int engine() const;
  bool can_switch_engine() const;
  void set_engine(int engine);
  std::string pattern_site() const { return state_.str("pattern"); }
  bool from_library() const { return flag("fromLibrary"); }

  // MARK: Style

  // The style picker's choices: the built-in styles, after the pattern's own when it is another
  std::vector<std::string> style_choices() const;
  std::string selected_style() const;
  // How the picker shows a style: Normal is "As written" for a JuggleSaver site that places its own throws
  std::string style_title(const std::string& style) const;
  void set_style(const std::string& style);

  // MARK: Siteswap

  // Which engines juggle the text; none for blank text
  static std::optional<SiteswapValidation> validate(const std::string& text);
  // Counts the times the engine was given a pattern or another engine, each of which starts the pattern again
  int pattern_starts() const { return pattern_starts_; }

  // MARK: Library patterns

  // The library pattern being juggled, nullptr for a typed siteswap
  const jmcore::Json* current_library_pattern() const;
  // The category it is browsed in: the link's when the pattern is in it, else its home; "" for none
  std::string current_category_id() const;
  // Juggles a library pattern browsed in `category_id` (its home for "") and adds it to Recent; false (and
  // nothing changes) when no engine juggles it
  bool apply(const jmcore::Json& pattern, const std::string& category_id = "");
  // Juggles typed text when either engine takes it, in the style chosen, and adds it to Recent
  bool submit_siteswap(const std::string& text);
  // Whether the current pattern has a category, or the generator's list, to step through
  bool can_step_pattern() const { return current_library_pattern() != nullptr || generated_index().has_value(); }
  // The pattern `step` places on in the current one's category or the generator's list (wrapping), or the first
  // pattern of the category `step` places on; in the engine being used where it juggles it, and not added to Recent
  bool step_pattern(int step);
  bool step_category(int step);
  // A library pattern in a search: same throws in another notation also match
  std::vector<std::string> search(const std::string& text) const;

  // MARK: Generator

  // The generator's choices, as the apps keep them (jm_generator_options), and setting them
  const jmcore::Json& generator_options() const { return generator_options_; }
  std::string generator_options_json() const { return jmcore::WriteJson(generator_options_); }
  void set_generator_options(const std::string& json);
  // A choice's range (jm_generator_schema)
  Range generator_range(const std::string& key) const;
  // What the generator lists for its choices, made when they change
  const GeneratorResult& generated() const;
  // Whether the pattern being juggled was chosen from the generator's list
  bool is_playing_generated() const { return playing_generated_; }
  // Where the generated pattern being juggled is in the list
  std::optional<size_t> generated_index() const;
  // Juggles a generated pattern chosen from the list in the style chosen, and adds it to Recent
  bool choose_generated(const std::string& site);
  // Whether the site is a favourite among the recent siteswaps
  bool is_favorite_siteswap(const std::string& site) const;
  // Makes the site a favourite (adding it in the style chosen), or no longer one
  void toggle_favorite_siteswap(const std::string& site);

  // Recent, most recent first
  const std::vector<RecentPattern>& recent_patterns() const { return recent_patterns_; }
  const std::vector<RecentSiteswap>& recent_siteswaps() const { return recent_siteswaps_; }
  bool apply_recent(const RecentPattern& item);
  bool apply_recent(const RecentSiteswap& item);
  // A favourite stays at the top of Recent; a pattern made one while juggled keeps the objects chosen
  void toggle_favorite(const RecentPattern& item);
  void toggle_favorite(const RecentSiteswap& item);
  void remove_recent(const RecentPattern& item);
  void remove_recent(const RecentSiteswap& item);
  // The library's label for a recent pattern's category, else the one it was saved with
  std::string category_label(const RecentPattern& item) const;
  // Recent as the apps keep it (their jm_recent_patterns and jm_recent_siteswaps), and read back
  std::string recent_patterns_json() const;
  std::string recent_siteswaps_json() const;
  void restore_recent(const std::string& patterns, const std::string& siteswaps);

  // Randomize: a random library pattern now and every randomizeInterval seconds until it is turned off or
  // another pattern is chosen
  bool is_randomizing() const { return randomizing_; }
  // Whether Randomize picked fish, which are clubs drawn as fish
  bool juggles_fish() const { return random_fish_; }
  void set_randomizing(bool on);
  // A new random pick now, with Randomize on and its next pick a full randomizeInterval later
  void randomize_now();

  // What the pattern info shows of the pattern being juggled: its name, then the items in order
  std::string info_name() const;
  std::vector<InfoItem> info_items() const;

  // Objects: "" (the pattern's own), "ball", "club" or "ring"
  std::string displayed_object() const;
  std::vector<std::string> objects_offered() const;
  void next_object();
  // Sets the objects; a JuggleSaver site made for that object (or back from one) is played too
  void choose_object(const std::string& object);
  // The kinds whose look applies to what is juggled now ("ball", "club", "ring")
  std::vector<std::string> look_kinds() const;
  static std::string look_setting(const std::string& kind);

  // Camera: the preset chosen (JM_CAMERA_*), none after the camera is turned by hand
  std::optional<int> camera_preset() const { return camera_preset_; }
  void set_camera_preset(int preset);
  void orbit(float dx, float dy);
  void pan(float dx, float dy);
  void zoom_by(float delta);
  void zoom_in();
  void zoom_out();
  void reset_zoom();
  bool can_zoom_in() const;
  bool can_zoom_out() const;
  // Still from any camera motion, else Rotate
  void toggle_rotate();
  // Whom the camera can follow in the pattern juggled: off, all and each juggler for two or more, else off alone
  std::vector<std::string> follow_choices() const;
  // Follows the next of follow_choices, round to off; nothing for a solo pattern
  void cycle_follow();

private:
  // What juggle played: the version, its play and the category it is browsed in
  struct LibraryPlay {
    std::string version;
    VersionPlay play;
    std::string category_id;
  };

  // Makes the context current when the engine has started
  bool gl() const;
  // Applies the whole state to the engine
  void apply_state();
  void start_randomizer();
  // Randomize waits while paused: the next pick comes a full interval after playing on
  void hold_randomizer();
  void apply_setting(const std::string& key);
  // Reads the engine's camera motion into the setting: a preset, orbiting, a new engine or pattern can stop or start it
  void sync_camera();
  // Whether the camera is on a tour (glide, sweep, zoom or random), which no preset frames
  static bool touring();
  void apply_pattern();
  void define_styles();
  std::optional<std::string> set_engine_pattern(const std::string& name, const std::string& site,
                                                const std::string& style, std::optional<int> wanted, double hr,
                                                double dr, std::optional<int> linked);
  std::optional<LibraryPlay> juggle(const jmcore::Json& pattern, const std::string& version = "",
                                    const std::string& object = "", const std::string& category_id = "");
  bool apply_played(const std::string& name, const std::string& site, const std::string& style,
                    std::optional<int> wanted, const std::string& category_id, double hr, double dr,
                    std::optional<int> linked);
  void pattern_did_change(const std::string& name, const std::string& site, const std::string& style,
                          bool from_library, const std::string& category_id);
  void play_version(const jmcore::Json& pattern, const std::string& version, const std::string& object);
  bool play_stepped(const jmcore::Json& next, const std::string& category_id);
  bool keep_only_pattern_in_its_engine();
  void apply_object_style();
  void set_object(const std::string& object);
  // The object a JuggleSaver site is made for: "fish" for clubs in the fish style
  std::string object_site_name(const std::string& object) const;
  std::optional<int> fixed_engine() const;
  // Juggles a generated pattern in `style` like a typed siteswap; not added to Recent
  bool play_generated(const std::string& site, const std::string& style);
  double default_number(const std::string& key) const;
  jmcore::Json current() const;
  void push_recent(const jmcore::Json& pattern, const LibraryPlay& played);
  void push_recent(RecentPattern item);
  void push_recent(RecentSiteswap item);
  void show_random_pattern();
  void show_title(const std::string& name, const std::string& site);
  void set_state(const std::string& key, jmcore::Json value);
  int engine_value(const std::string& key, const std::string& value) const;
  std::string engine_param() const;
  void notify() { changed_.emit(); }

  jmcore::Json state_;
  jmcore::Json schema_;
  std::unique_ptr<Library> library_;
  // The library pattern found for the state it was found for
  mutable std::optional<std::pair<std::string, std::string>> current_cache_;
  std::vector<RecentPattern> recent_patterns_;
  std::vector<RecentSiteswap> recent_siteswaps_;
  // A pattern key per site, worked out on the first search by throws
  mutable std::map<std::string, std::string> keys_;
  // The style the pattern was juggled with, which the style picker offers among the built-in ones
  std::string pattern_style_;
  jmcore::Json generator_options_;
  jmcore::Json generator_schema_;
  // The list made for the choices it was made for
  mutable std::optional<std::pair<std::string, GeneratorResult>> generated_;
  bool playing_generated_ = false;
  bool randomizing_ = false;
  // Randomize shows the pick in 2D, whatever the mode chosen
  bool random_two_d_ = false;
  // Randomize shows clubs as fish, whatever the club style chosen
  bool random_fish_ = false;
  int pattern_starts_ = 0;
  sigc::connection randomizer_;
  MakeCurrent make_current_;
  bool started_ = false;
  std::optional<int> camera_preset_;
  float zoom_ = 0;
  sigc::signal<void()> changed_;
  sigc::signal<void(const std::string&)> title_;
};
