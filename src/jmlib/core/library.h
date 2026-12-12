/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#ifndef JM_CORE_LIBRARY_H
#define JM_CORE_LIBRARY_H

#include <string>
#include <utility>
#include <vector>

#include "json.h"

namespace jmcore {

extern const double kHeightRatio;  // JuggleMaster's #HR and #DR defaults (jmlib.h)
extern const double kDwellRatio;

/* One engine's version of a library pattern, as written (data/library/schema.json) */
struct PatternVersion {
  bool present = false;
  std::string site;
  std::string style = "Normal";  // JuggleMaster
  double hr = 0.17, dr = 0.5;
  bool hasHr = false;            // JuggleSaver: a height ratio is given
  std::string object;
  std::vector<std::pair<std::string, std::string>> sites;  // JuggleSaver: a site for one object type
};

struct LibraryPattern {
  std::string id, name, prefer, only;
  std::string objectStyle;  // the look its own objects of that look's kind take (an `object` link value)
  std::vector<std::string> categories, credits, tags;
  int objects = 0, jugglers = 0;
  PatternVersion jm, js;

  const PatternVersion& Version(const std::string& engine) const { return engine == "jm" ? jm : js; }
  bool InCategory(const std::string& id) const;
  bool IsToy() const;
  std::vector<std::string> sites;  // every site it is written with, made by ReadPattern
  const std::vector<std::string>& Sites() const { return sites; }
  // "jm" or "js": the only one, the fixed engine's, the preferred one, else JuggleSaver's
  std::string OpenVersion(const std::string& fixed = "") const;
  // "jm", "js" or "" when it is not written with the site
  std::string VersionOfSite(const std::string& site) const;
};

/* What a version plays: JuggleSaver's site for the chosen object when it has one */
struct VersionPlay {
  std::string site, style;
  double hr, dr;
};
bool Play(const LibraryPattern& p, const std::string& version, const std::string& object, VersionPlay* out);

struct LibraryCategory {
  std::string id, name, parentId;
  std::vector<std::string> path;  // names from the top, this one last
  bool leaf = true;
};

/* The pattern the app plays, as its link records it */
struct CurrentPattern {
  std::string name, site, categoryId, style;
  bool fromLibrary = false;
  static CurrentPattern FromJson(const Json& v);
};

class Library {
 public:
  // index.json: its categories and styles; false if it does not read
  bool ReadIndex(const std::string& text);
  // One of the pattern files the index lists, in its order
  bool AddFile(const std::string& text);

  std::vector<LibraryCategory> categories;  // parents before their children
  std::vector<LibraryPattern> patterns;
  std::vector<std::pair<std::string, std::vector<int>>> styles;  // rows of catch x, y, throw x, y
  std::vector<std::string> files;
  std::vector<std::string> errors;  // what did not read, file by file
  size_t added = 0;                  // pattern files added

  const LibraryCategory* Category(const std::string& id) const;
  const LibraryPattern* Pattern(const std::string& id) const;
  std::vector<const LibraryPattern*> PatternsIn(const std::string& categoryId) const;
  // The leaf categories grouped under their parent's path ("Passing › 2 jugglers")
  std::vector<std::pair<std::string, std::vector<const LibraryCategory*>>> CategoryGroups() const;

  // A pattern written with the site: one named `name` first, then one in `categoryId`, then one whose version
  // with that site has `style`
  const LibraryPattern* Find(const std::string& site, const std::string& name, const std::string& categoryId,
                             const std::string& style) const;
  const LibraryPattern* FindCurrent(const CurrentPattern& current) const;
  // The category the current pattern is browsed in: the link's when the pattern is in it, else its home
  std::string CurrentCategory(const LibraryPattern& p, const CurrentPattern& current) const;
  // The pattern `step` places on in the current one's category, wrapping at either end
  const LibraryPattern* AdjacentPattern(const CurrentPattern& current, int step) const;
  // The category `step` places on in the menu's order (only those with patterns, wrapping), with its first
  // pattern; from a typed siteswap, the first or last category
  bool AdjacentCategory(const CurrentPattern& current, int step, std::string* categoryId,
                        const LibraryPattern** first) const;

  // Partial, case-insensitive match on names and sites; with `key` (the engine's same-throws key of the text) and
  // `keys` (each pattern's id to the key of its first site), text with a digit also finds the patterns with the
  // same throws in another notation
  std::vector<const LibraryPattern*> Search(const std::string& text, const std::string& key, const Json& keys) const;
  // A style's rows: the built-in Normal, else the index's; null when there is no such style
  const std::vector<int>* StyleRows(const std::string& name) const;

  // The classic files: JuggleMaster's patterns.jm and JuggleSaver's pattern list
  std::string ExportJuggleMaster() const;
  std::string ExportJuggleSaver() const;

  Json ToJson() const;
};

/* A pattern from its JSON as a pattern file writes it */
LibraryPattern ReadPattern(const Json& v);
/* A pattern's JSON with every default filled in */
Json PatternJson(const LibraryPattern& p);
/* What the apps read off a pattern: its sites, the version it opens in by the fixed engine ("", "jm", "js"), what
 * each version plays (and JuggleSaver's for each object it has a site for), the version of each site, and
 * whether it is a toy */
Json DerivedJson(const LibraryPattern& p);

/* JuggleMaster's built-in Normal style (jmlib.cpp), which a classic file defines like any other */
extern const std::vector<int> kNormalRows;
/* A style as a classic file writes it: %name, then {catch x, catch y}{throw x, throw y} a row */
std::vector<std::string> StyleBlock(const std::string& name, const std::vector<int>& rows);

/* Lower case as JavaScript's toLowerCase for ASCII and Latin-1 letters, the only ones the library uses */
std::string Lower(const std::string& text);

}  // namespace jmcore

struct jm_library {
  jmcore::Library library;
};

#endif
