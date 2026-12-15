#include "library.h"

#include <glib.h>

#include <algorithm>
#include <cctype>

#include "config.h"
#include "jm_core.h"

namespace {
jmcore::Json parse(const char* text) {
  jmcore::Json value;
  jmcore::ParseJson(text ? text : "null", &value);
  return value;
}

std::string text(const char* result) { return result ? result : ""; }

std::vector<std::string> strings(const jmcore::Json& list) {
  std::vector<std::string> values;
  for (const auto& item : list.items) values.push_back(item.s);
  return values;
}

bool read_file(const std::string& path, std::string& contents, std::string& error) {
  gchar* data = nullptr;
  gsize length = 0;
  GError* failure = nullptr;
  if (!g_file_get_contents(path.c_str(), &data, &length, &failure)) {
    error = failure ? failure->message : path;
    g_clear_error(&failure);
    return false;
  }
  contents.assign(data, length);
  g_free(data);
  return true;
}

std::string in_folder(const std::string& folder, const std::string& name) {
  gchar* path = g_build_filename(folder.c_str(), name.c_str(), nullptr);
  std::string result = path;
  g_free(path);
  return result;
}
}  // namespace

std::string Library::folder() {
  const std::string installed = JMGTK_LIBRARY_DIR;
  if (g_file_test(in_folder(installed, "index.json").c_str(), G_FILE_TEST_IS_REGULAR)) return installed;
  return JMGTK_SOURCE_LIBRARY_DIR;
}

std::unique_ptr<Library> Library::load(const std::string& folder, std::string& error) {
  std::string index;
  if (!read_file(in_folder(folder, "index.json"), index, error)) return nullptr;
  jm_library* core = jm_library_new(index.c_str());
  if (!core) {
    error = "index.json does not read";
    return nullptr;
  }
  std::unique_ptr<Library> library(new Library(core));
  for (const std::string& name : strings(parse(jm_library_files(core)))) {
    std::string file;
    if (!read_file(in_folder(folder, name), file, error)) return nullptr;
    jm_library_add_file(core, file.c_str());
  }
  const jmcore::Json errors = parse(jm_library_errors(core));
  if (!errors.items.empty()) {
    error = errors.items.front().s;
    return nullptr;
  }

  jmcore::Json json = parse(jm_library_json(core));
  if (const jmcore::Json* patterns = json.get("patterns")) library->patterns_ = patterns->items;
  if (const jmcore::Json* categories = json.get("categories")) library->categories_ = categories->items;
  if (const jmcore::Json* styles = json.get("styles")) library->styles_ = *styles;
  for (size_t i = 0; i < library->patterns_.size(); ++i) library->pattern_index_.emplace(library->patterns_[i].str("id"), i);
  for (size_t i = 0; i < library->categories_.size(); ++i) {
    library->category_index_.emplace(library->categories_[i].str("id"), i);
  }
  for (const auto& group : parse(jm_library_category_groups(core)).items) {
    const jmcore::Json* ids = group.get("categories");
    library->groups_.push_back({group.str("title"), ids ? strings(*ids) : std::vector<std::string>{}});
  }
  return library;
}

Library::Library(jm_library* core) : core_(core) {}

Library::~Library() {
  if (shuffler_) jm_shuffler_free(shuffler_);
  jm_library_free(core_);
}

const jmcore::Json* Library::pattern(const std::string& id) const {
  const auto at = pattern_index_.find(id);
  return at == pattern_index_.end() ? nullptr : &patterns_[at->second];
}

const jmcore::Json* Library::category(const std::string& id) const {
  const auto at = category_index_.find(id);
  return at == category_index_.end() ? nullptr : &categories_[at->second];
}

std::string Library::category_label(const std::string& id) const {
  const jmcore::Json* found = category(id);
  return found ? found->str("label") : "";
}

std::vector<std::string> Library::patterns_in(const std::string& category_id) const {
  return strings(parse(jm_library_patterns_in(core_, category_id.c_str())));
}

std::string Library::find_current(const jmcore::Json& current) const {
  return text(jm_library_find_current(core_, jmcore::WriteJson(current).c_str()));
}

std::string Library::current_category(const std::string& pattern_id, const jmcore::Json& current) const {
  return text(jm_library_current_category(core_, pattern_id.c_str(), jmcore::WriteJson(current).c_str()));
}

std::string Library::adjacent_pattern(const jmcore::Json& current, int step) const {
  return text(jm_library_adjacent_pattern(core_, jmcore::WriteJson(current).c_str(), step));
}

std::optional<std::pair<std::string, std::string>> Library::adjacent_category(const jmcore::Json& current,
                                                                                int step) const {
  const jmcore::Json next = parse(jm_library_adjacent_category(core_, jmcore::WriteJson(current).c_str(), step));
  if (next.kind != jmcore::Json::Object) return std::nullopt;
  return std::make_pair(next.str("categoryId"), next.str("pattern"));
}

std::string Library::find(const std::string& site, const std::string& name, const std::string& category_id,
                          const std::string& style) const {
  return text(jm_library_find(core_, site.c_str(), name.c_str(), category_id.c_str(), style.c_str()));
}

std::vector<std::string> Library::search(const std::string& query,
                                         const std::function<std::string(const std::string&)>& key_of) const {
  // words can read as sites (a, b, c are throws); only text with a digit is searched by its throws
  const bool by_key = key_of && std::any_of(query.begin(), query.end(), [](unsigned char c) { return std::isdigit(c); });
  std::string key;
  if (by_key) {
    gchar* trimmed = g_strstrip(g_strdup(query.c_str()));
    key = key_of(trimmed);
    g_free(trimmed);
    if (!keys_) {
      jmcore::Json keys = jmcore::Json::MakeObject();
      for (const auto& p : patterns_) keys.set(p.str("id"), jmcore::Json(key_of(pattern::first_site(p))));
      keys_ = jmcore::WriteJson(keys);
    }
  }
  return strings(parse(jm_library_search(core_, query.c_str(), key.c_str(), by_key ? keys_->c_str() : "null")));
}

std::string Library::export_jm() const { return text(jm_library_export_jm(core_)); }

std::string Library::export_js() const { return text(jm_library_export_js(core_)); }

jmcore::Json Library::next_random_pick() {
  if (!shuffler_) shuffler_ = jm_shuffler_new(core_);
  return parse(jm_shuffler_next(shuffler_, g_random_int()));
}

// MARK: Patterns

namespace pattern {
namespace {
const jmcore::Json* derived(const jmcore::Json& p, const char* key) {
  const jmcore::Json* all = p.get("derived");
  return all ? all->get(key) : nullptr;
}

VersionPlay to_play(const jmcore::Json& play) {
  return {play.str("site"), play.str("style", "Normal"), play.num("hr"), play.num("dr")};
}
}  // namespace

std::string id(const jmcore::Json& p) { return p.str("id"); }
std::string name(const jmcore::Json& p) { return p.str("name"); }

bool has_version(const jmcore::Json& p, const std::string& version) {
  const jmcore::Json* found = p.get(version);
  return found && found->kind == jmcore::Json::Object;
}

std::string only(const jmcore::Json& p) { return p.str("only"); }

std::string open_version(const jmcore::Json& p, const std::string& fixed) {
  const jmcore::Json* open = derived(p, "open");
  return open ? open->str(fixed, "jm") : "jm";
}

std::optional<VersionPlay> play(const jmcore::Json& p, const std::string& version, const std::string& object) {
  const jmcore::Json* plays = derived(p, "plays");
  if (!plays) return std::nullopt;
  if (version == "js" && !object.empty()) {
    const jmcore::Json* objects = plays->get("jsObjects");
    if (const jmcore::Json* own = objects ? objects->get(object) : nullptr) return to_play(*own);
  }
  const jmcore::Json* found = plays->get(version);
  if (!found || found->kind != jmcore::Json::Object) return std::nullopt;
  return to_play(*found);
}

std::optional<VersionPlay> object_play(const jmcore::Json& p, const std::string& object) {
  const jmcore::Json* plays = derived(p, "plays");
  const jmcore::Json* objects = plays ? plays->get("jsObjects") : nullptr;
  const jmcore::Json* own = objects && !object.empty() ? objects->get(object) : nullptr;
  if (!own) return std::nullopt;
  return to_play(*own);
}

std::string shown_site(const jmcore::Json& p) {
  const jmcore::Json* shown = derived(p, "shownSite");
  return shown ? shown->s : "";
}

std::string first_site(const jmcore::Json& p) {
  const jmcore::Json* sites = derived(p, "sites");
  return sites && !sites->items.empty() ? sites->items.front().s : "";
}

std::string home_category(const jmcore::Json& p) {
  const jmcore::Json* categories = p.get("categories");
  return categories && !categories->items.empty() ? categories->items.front().s : "";
}

bool in_category(const jmcore::Json& p, const std::string& category_id) {
  const jmcore::Json* categories = p.get("categories");
  if (!categories) return false;
  return std::any_of(categories->items.begin(), categories->items.end(),
                     [&](const jmcore::Json& item) { return item.s == category_id; });
}

bool has_object_sites(const jmcore::Json& p) {
  const jmcore::Json* js = p.get("js");
  const jmcore::Json* sites = js ? js->get("sites") : nullptr;
  return sites && !sites->fields.empty();
}
}  // namespace pattern
