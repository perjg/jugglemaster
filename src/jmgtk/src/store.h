// What the app keeps between runs, in $XDG_CONFIG_HOME/jmgtk/jmgtk.ini under the apps' keys: the last state
// (jm_last_state), the settings a link leaves out (jm_remembered, jm_state_remembered), Recent, the generator's
// choices and whether it is open, the quick bar's pinned controls and whether the shortcuts hint was shown.
#pragma once

#include <glib.h>

#include <optional>
#include <string>

class Store {
public:
  Store();
  ~Store();
  Store(const Store&) = delete;
  Store& operator=(const Store&) = delete;

  // The query to open with: a link's, with the remembered settings it leaves out; without one the last state
  std::string query_for(const std::optional<std::string>& link) const;
  std::string recent_patterns() const { return get("jm_recent_patterns"); }
  std::string recent_siteswaps() const { return get("jm_recent_siteswaps"); }
  // The generator's choices as jm_generator_options reads them
  std::string generator() const { return get("jm_generator"); }
  bool generator_open() const { return get("jm_generator_open") == "true"; }
  // The pinned controls' ids, comma-separated; none when never edited
  std::optional<std::string> pinned() const;
  // The controls the app had when the pins were saved
  std::optional<std::string> pinned_known() const;
  bool help_hint_seen() const { return get("jm_help_hint") == "true"; }

  // Reads only: nothing it is given is written
  void set_read_only() { read_only_ = true; }

  // Each writes the file when what it keeps changed
  void save_state(const std::string& query);
  void save_recent(const std::string& patterns, const std::string& siteswaps);
  void save_generator(const std::string& options);
  void save_generator_open(bool open);
  void save_pinned(const std::string& pinned, const std::string& known);
  void save_help_hint_seen();

private:
  std::string get(const char* key) const;
  bool set(const char* key, const std::string& value);
  void write();

  GKeyFile* file_;
  std::string path_;
  bool read_only_ = false;
};
