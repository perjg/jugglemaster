#include "store.h"

#include <glib/gstdio.h>

#include <iostream>

#include "jm_core.h"

namespace {
constexpr const char* kGroup = "JuggleMaster";
}

Store::Store() : file_(g_key_file_new()) {
  gchar* folder = g_build_filename(g_get_user_config_dir(), "jmgtk", nullptr);
  gchar* path = g_build_filename(folder, "jmgtk.ini", nullptr);
  path_ = path;
  g_free(path);
  g_free(folder);
  GError* error = nullptr;
  if (!g_key_file_load_from_file(file_, path_.c_str(), G_KEY_FILE_KEEP_COMMENTS, &error)) {
    if (!g_error_matches(error, G_FILE_ERROR, G_FILE_ERROR_NOENT)) {
      std::cerr << "jmgtk: " << path_ << ": " << error->message << "\n";
    }
    g_error_free(error);
  }
}

Store::~Store() { g_key_file_free(file_); }

std::string Store::get(const char* key) const {
  gchar* value = g_key_file_get_string(file_, kGroup, key, nullptr);
  std::string text = value ? value : "";
  g_free(value);
  return text;
}

bool Store::set(const char* key, const std::string& value) {
  if (g_key_file_has_key(file_, kGroup, key, nullptr) && get(key) == value) return false;
  g_key_file_set_string(file_, kGroup, key, value.c_str());
  return true;
}

std::string Store::query_for(const std::optional<std::string>& link) const {
  if (!link) return get("jm_last_state");
  const std::string remembered = get("jm_remembered");
  return jm_state_merge_remembered(link->c_str(), remembered.empty() ? "{}" : remembered.c_str());
}

std::optional<std::string> Store::pinned() const {
  if (!g_key_file_has_key(file_, kGroup, "jm_quickbar", nullptr)) return std::nullopt;
  return get("jm_quickbar");
}

std::optional<std::string> Store::pinned_known() const {
  if (!g_key_file_has_key(file_, kGroup, "jm_quickbar_known", nullptr)) return std::nullopt;
  return get("jm_quickbar_known");
}

void Store::save_state(const std::string& query) {
  const bool last = set("jm_last_state", query);
  const bool remembered = set("jm_remembered", jm_state_remembered(query.c_str()));
  if (last || remembered) write();
}

void Store::save_recent(const std::string& patterns, const std::string& siteswaps) {
  const bool changed = set("jm_recent_patterns", patterns);
  if (set("jm_recent_siteswaps", siteswaps) || changed) write();
}

void Store::save_generator(const std::string& options) {
  if (set("jm_generator", options)) write();
}

void Store::save_generator_open(bool open) {
  if (set("jm_generator_open", open ? "true" : "false")) write();
}

void Store::save_pinned(const std::string& pinned, const std::string& known) {
  const bool pins = set("jm_quickbar", pinned);
  if (set("jm_quickbar_known", known) || pins) write();
}

void Store::save_help_hint_seen() {
  if (set("jm_help_hint", "true")) write();
}

void Store::write() {
  if (read_only_) return;
  gchar* folder = g_path_get_dirname(path_.c_str());
  g_mkdir_with_parents(folder, 0700);
  g_free(folder);
  GError* error = nullptr;
  if (!g_key_file_save_to_file(file_, path_.c_str(), &error)) {
    std::cerr << "jmgtk: " << error->message << "\n";
    g_error_free(error);
  }
}
