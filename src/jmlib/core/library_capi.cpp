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
#include "library.h"

using namespace jmcore;


namespace {

std::string Arg(const char* text) {
  return text ? text : "";
}

Json Ids(const std::vector<const LibraryPattern*>& list) {
  Json out = Json::MakeArray();
  for (const LibraryPattern* p : list) out.push(p->id);
  return out;
}

const char* Id(const LibraryPattern* p) {
  return Returned(std::string(p ? p->id : ""));
}

}  // namespace

extern "C" {

jm_library* jm_library_new(const char* index) {
  jm_library* lib = new jm_library;
  if (!lib->library.ReadIndex(Arg(index))) {
    delete lib;
    return nullptr;
  }
  return lib;
}

int jm_library_add_file(jm_library* lib, const char* file) {
  return lib && lib->library.AddFile(Arg(file)) ? 1 : 0;
}

void jm_library_free(jm_library* lib) {
  delete lib;
}

const char* jm_library_files(jm_library* lib) {
  Json out = Json::MakeArray();
  if (lib)
    for (const std::string& f : lib->library.files) out.push(f);
  return Returned(out);
}

const char* jm_library_errors(jm_library* lib) {
  Json out = Json::MakeArray();
  if (lib)
    for (const std::string& e : lib->library.errors) out.push(e);
  return Returned(out);
}

const char* jm_library_json(jm_library* lib) {
  return Returned(lib ? lib->library.ToJson() : Json());
}

const char* jm_library_find(jm_library* lib, const char* site, const char* name, const char* categoryId,
                            const char* style) {
  return Id(lib ? lib->library.Find(Arg(site), Arg(name), Arg(categoryId), Arg(style)) : nullptr);
}

const char* jm_library_find_current(jm_library* lib, const char* current) {
  return Id(lib ? lib->library.FindCurrent(CurrentPattern::FromJson(ReadArgument(current))) : nullptr);
}

const char* jm_library_current_category(jm_library* lib, const char* patternId, const char* current) {
  const LibraryPattern* p = lib ? lib->library.Pattern(Arg(patternId)) : nullptr;
  return Returned(p ? lib->library.CurrentCategory(*p, CurrentPattern::FromJson(ReadArgument(current))) : "");
}

const char* jm_library_patterns_in(jm_library* lib, const char* categoryId) {
  return Returned(Ids(lib ? lib->library.PatternsIn(Arg(categoryId)) : std::vector<const LibraryPattern*>()));
}

const char* jm_library_category_groups(jm_library* lib) {
  Json out = Json::MakeArray();
  if (lib)
    for (const auto& g : lib->library.CategoryGroups()) {
      Json ids = Json::MakeArray();
      for (const LibraryCategory* c : g.second) ids.push(c->id);
      Json group = Json::MakeObject();
      group.set("title", g.first).set("categories", ids);
      out.push(group);
    }
  return Returned(out);
}

const char* jm_library_adjacent_pattern(jm_library* lib, const char* current, int step) {
  return Id(lib ? lib->library.AdjacentPattern(CurrentPattern::FromJson(ReadArgument(current)), step) : nullptr);
}

const char* jm_library_adjacent_category(jm_library* lib, const char* current, int step) {
  std::string categoryId;
  const LibraryPattern* first = nullptr;
  if (!lib || !lib->library.AdjacentCategory(CurrentPattern::FromJson(ReadArgument(current)), step, &categoryId, &first))
    return Returned(Json());
  Json out = Json::MakeObject();
  out.set("categoryId", categoryId).set("pattern", first->id);
  return Returned(out);
}

const char* jm_library_search(jm_library* lib, const char* text, const char* key, const char* keys) {
  return Returned(Ids(lib ? lib->library.Search(Arg(text), Arg(key), ReadArgument(keys)) : std::vector<const LibraryPattern*>()));
}

const char* jm_library_style_rows(jm_library* lib, const char* name) {
  const std::vector<int>* rows = Arg(name) == "Normal" ? &kNormalRows : lib ? lib->library.StyleRows(Arg(name)) : nullptr;
  if (!rows) return Returned(Json());
  Json out = Json::MakeArray();
  for (int n : *rows) out.push(n);
  return Returned(out);
}

const char* jm_style_block(const char* name, const char* rows) {
  std::vector<int> list;
  for (const Json& v : ReadArgument(rows).items) list.push_back((int)v.n);
  Json out = Json::MakeArray();
  for (const std::string& line : StyleBlock(Arg(name), list)) out.push(line);
  return Returned(out);
}

const char* jm_library_export_jm(jm_library* lib) {
  return Returned(lib ? lib->library.ExportJuggleMaster() : std::string());
}

const char* jm_library_export_js(jm_library* lib) {
  return Returned(lib ? lib->library.ExportJuggleSaver() : std::string());
}

const char* jm_pattern_derive(const char* pattern) {
  return Returned(DerivedJson(ReadPattern(ReadArgument(pattern))));
}

}  // extern "C"
