// The pattern library (data/library) as the shared core reads it (jm_library_*); Apple: PatternLibrary.swift.
// Queries go to the core, which names patterns and categories by id; patterns and categories are the JSON of
// jm_library_json.
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/json.h"

struct jm_library;
struct jm_shuffler;

// What a pattern's version plays: its site, style, and height and dwell ratios
struct VersionPlay {
  std::string site;
  std::string style;
  double hr = 0;
  double dr = 0;
};

class Library {
public:
  // The folder the library is read from: the installed one, else the source tree's
  static std::string folder();
  // index.json and the files it lists, from `folder`; nullptr, with what did not read, when it does not read
  static std::unique_ptr<Library> load(const std::string& folder, std::string& error);
  ~Library();
  Library(const Library&) = delete;
  Library& operator=(const Library&) = delete;

  const jmcore::Json* pattern(const std::string& id) const;
  const jmcore::Json* category(const std::string& id) const;
  // "Passing › 2 jugglers"
  std::string category_label(const std::string& id) const;
  // The categories with patterns, grouped under their parent's path, as the menus list them
  struct CategoryGroup {
    std::string title;
    std::vector<std::string> categories;
  };
  const std::vector<CategoryGroup>& category_groups() const { return groups_; }
  std::vector<std::string> patterns_in(const std::string& category_id) const;
  // JuggleMaster styles by name: rows of catch x, catch y, throw x, throw y
  const jmcore::Json& styles() const { return styles_; }

  // `current` is the pattern playing as a link records it: {"name","site","categoryId","style","fromLibrary"}
  std::string find_current(const jmcore::Json& current) const;
  std::string current_category(const std::string& pattern_id, const jmcore::Json& current) const;
  // "" when the current pattern is not from the library
  std::string adjacent_pattern(const jmcore::Json& current, int step) const;
  // The category and its first pattern
  std::optional<std::pair<std::string, std::string>> adjacent_category(const jmcore::Json& current, int step) const;
  std::string find(const std::string& site, const std::string& name, const std::string& category_id,
                   const std::string& style) const;
  // Patterns whose name or a site holds the text; with `key_of` (the engine's same-throws key), text with a
  // digit also finds the same throws in another notation
  std::vector<std::string> search(const std::string& text,
                                  const std::function<std::string(const std::string&)>& key_of) const;

  // The library in the classic file formats: JuggleMaster's patterns.jm and JuggleSaver's moresites.txt
  std::string export_jm() const;
  std::string export_js() const;

  // The Randomize picks: jm_shuffler_next's JSON, or null when there is nothing to offer
  jmcore::Json next_random_pick();

private:
  explicit Library(jm_library* core);

  jm_library* core_;
  jm_shuffler* shuffler_ = nullptr;
  std::vector<jmcore::Json> patterns_;
  std::vector<jmcore::Json> categories_;
  std::map<std::string, size_t> pattern_index_;
  std::map<std::string, size_t> category_index_;
  std::vector<CategoryGroup> groups_;
  jmcore::Json styles_;
  // The patterns' same-throws keys, made on the first search by throws
  mutable std::optional<std::string> keys_;
};

// What the apps read off a library pattern (its "derived", jm_pattern_derive)
namespace pattern {
std::string id(const jmcore::Json& p);
std::string name(const jmcore::Json& p);
// "jm" or "js": whether the pattern has that version
bool has_version(const jmcore::Json& p, const std::string& version);
// The engine it never leaves ("jm", "js"), else ""
std::string only(const jmcore::Json& p);
// The version it opens in by the fixed engine ("", "jm" or "js")
std::string open_version(const jmcore::Json& p, const std::string& fixed);
// What a version plays: JuggleSaver's site for `object` ("ball", "club", "ring", "fish") when it has one
std::optional<VersionPlay> play(const jmcore::Json& p, const std::string& version, const std::string& object = "");
// The site to show after its name; "" when long, placed or the name itself
std::string shown_site(const jmcore::Json& p);
// What JuggleSaver's version plays with a site made for `object`; none when it has no such site
std::optional<VersionPlay> object_play(const jmcore::Json& p, const std::string& object);
std::string first_site(const jmcore::Json& p);
std::string home_category(const jmcore::Json& p);
bool in_category(const jmcore::Json& p, const std::string& category_id);
// Whether JuggleSaver's version has sites made for one object
bool has_object_sites(const jmcore::Json& p);
}  // namespace pattern
