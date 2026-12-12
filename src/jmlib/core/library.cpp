/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#include "library.h"

#include <math.h>
#include <stdio.h>

#include <unordered_map>

namespace jmcore {

const double kHeightRatio = 0.17;
const double kDwellRatio = 0.5;

namespace {

std::vector<std::string> Strings(const Json* v) {
  std::vector<std::string> out;
  if (v)
    for (const Json& i : v->items)
      if (i.kind == Json::String) out.push_back(i.s);
  return out;
}

bool Contains(const std::vector<std::string>& list, const std::string& s) {
  for (const std::string& i : list)
    if (i == s) return true;
  return false;
}

std::string Join(const std::vector<std::string>& parts, const std::string& separator) {
  std::string out;
  for (size_t i = 0; i < parts.size(); i++) out += (i ? separator : "") + parts[i];
  return out;
}

PatternVersion ReadVersion(const Json& v) {
  PatternVersion out;
  out.present = true;
  out.site = v.str("site");
  out.style = v.str("style", "Normal");
  out.hasHr = v.get("hr") && v.get("hr")->kind == Json::Number;
  out.hr = v.num("hr", kHeightRatio);
  out.dr = v.num("dr", kDwellRatio);
  out.object = v.str("object");
  if (const Json* sites = v.get("sites"))
    for (const auto& f : sites->fields)
      if (f.second.kind == Json::String) out.sites.emplace_back(f.first, f.second.s);
  return out;
}

void ReadCategories(std::vector<LibraryCategory>& out, const Json& nodes, const LibraryCategory* parent) {
  for (const Json& n : nodes.items) {
    LibraryCategory c;
    c.id = n.str("id");
    c.name = n.str("name");
    if (parent) {
      c.path = parent->path;
      c.parentId = parent->id;
    }
    c.path.push_back(c.name);
    const Json* children = n.get("children");
    c.leaf = !children || children->items.empty();
    out.push_back(c);
    if (children) ReadCategories(out, *children, &c);
  }
}

// Math.round(v * 1000) / 1000 as JavaScript writes it
std::string Rounded(double v) {
  return FormatNumber(floor(v * 1000 + 0.5) / 1000);
}

std::string Padded(int n) {
  char buf[16];
  snprintf(buf, sizeof buf, "%3d", n);
  return buf;
}

bool HasDigit(const std::string& s) {
  for (char c : s)
    if (c >= '0' && c <= '9') return true;
  return false;
}

std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\n' || s[a] == '\r' || s[a] == '\v' || s[a] == '\f')) a++;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\n' || s[b - 1] == '\r' || s[b - 1] == '\v' ||
                   s[b - 1] == '\f'))
    b--;
  return s.substr(a, b - a);
}

Json PlayJson(const VersionPlay& play) {
  Json v = Json::MakeObject();
  v.set("site", play.site).set("style", play.style).set("hr", play.hr).set("dr", play.dr);
  return v;
}

Json VersionJson(const PatternVersion& v, bool jm) {
  Json out = Json::MakeObject();
  out.set("site", v.site);
  if (jm) out.set("style", v.style).set("hr", v.hr).set("dr", v.dr);
  else if (v.hasHr) out.set("hr", v.hr);
  if (!v.object.empty()) out.set("object", v.object);
  if (!jm && !v.sites.empty()) {
    Json sites = Json::MakeObject();
    for (const auto& s : v.sites) sites.set(s.first, s.second);
    out.set("sites", sites);
  }
  return out;
}

Json StringList(const std::vector<std::string>& list) {
  Json out = Json::MakeArray();
  for (const std::string& s : list) out.push(s);
  return out;
}

}  // namespace

std::string Lower(const std::string& text) {
  std::string out = text;
  for (size_t i = 0; i < out.size(); i++) {
    unsigned char c = out[i];
    if (c >= 'A' && c <= 'Z') {
      out[i] = (char)(c + 32);
    } else if (c == 0xc3 && i + 1 < out.size()) {
      // U+00C0 to U+00DE, but for U+00D7 (×), are capitals a code point below their lower case
      unsigned char next = out[i + 1];
      if (next >= 0x80 && next <= 0x9e && next != 0x97) out[i + 1] = (char)(next + 0x20);
      i++;
    }
  }
  return out;
}

bool LibraryPattern::InCategory(const std::string& id) const {
  return Contains(categories, id);
}

bool LibraryPattern::IsToy() const {
  return Contains(tags, "toy");
}


std::string LibraryPattern::OpenVersion(const std::string& fixed) const {
  if (!only.empty()) return only;
  if ((fixed == "jm" || fixed == "js") && Version(fixed).present) return fixed;
  if (!prefer.empty()) return prefer;
  return js.present ? "js" : "jm";
}

std::string LibraryPattern::VersionOfSite(const std::string& site) const {
  if (js.present) {
    if (js.site == site) return "js";
    for (const auto& s : js.sites)
      if (s.second == site) return "js";
  }
  return jm.present && jm.site == site ? "jm" : "";
}

bool Play(const LibraryPattern& p, const std::string& version, const std::string& object, VersionPlay* out) {
  if (version == "jm") {
    if (!p.jm.present) return false;
    *out = {p.jm.site, p.jm.style, p.jm.hr, p.jm.dr};
    return true;
  }
  if (version != "js" || !p.js.present) return false;
  std::string site = p.js.site;
  for (const auto& s : p.js.sites)
    if (!object.empty() && s.first == object) site = s.second;
  *out = {site, "Normal", p.js.hasHr ? p.js.hr : kHeightRatio, kDwellRatio};
  return true;
}

CurrentPattern CurrentPattern::FromJson(const Json& v) {
  CurrentPattern c;
  c.name = v.str("name");
  c.site = v.str("site");
  c.categoryId = v.str("categoryId");
  c.style = v.str("style");
  c.fromLibrary = v.flag("fromLibrary");
  return c;
}

bool Library::ReadIndex(const std::string& text) {
  Json index;
  std::string error;
  if (!ParseJson(text, &index, &error) || index.kind != Json::Object) {
    errors.push_back("index: " + (error.empty() ? std::string("not an object") : error));
    return false;
  }
  files = Strings(index.get("files"));
  if (const Json* cats = index.get("categories")) ReadCategories(categories, *cats, nullptr);
  if (const Json* list = index.get("styles"))
    for (const auto& f : list->fields) {
      std::vector<int> rows;
      for (const Json& row : f.second.items)
        for (const Json& v : row.items) rows.push_back((int)v.n);
      styles.emplace_back(f.first, rows);
    }
  return true;
}

bool Library::AddFile(const std::string& text) {
  size_t n = added++;
  std::string name = n < files.size() ? files[n] : "file " + std::to_string(n + 1);
  Json doc;
  std::string error;
  if (!ParseJson(text, &doc, &error)) {
    errors.push_back(name + ": " + error);
    return false;
  }
  const Json* list = doc.get("patterns");
  if (!list) {
    errors.push_back(name + ": no patterns");
    return false;
  }
  for (const Json& j : list->items) patterns.push_back(ReadPattern(j));
  return true;
}

LibraryPattern ReadPattern(const Json& j) {
  LibraryPattern p;
  p.id = j.str("id");
  p.name = j.str("name");
  p.prefer = j.str("prefer");
  p.only = j.str("only");
  p.objectStyle = j.str("objectStyle");
  p.categories = Strings(j.get("categories"));
  p.credits = Strings(j.get("credits"));
  p.tags = Strings(j.get("tags"));
  p.objects = (int)j.num("objects");
  p.jugglers = (int)j.num("jugglers");
  if (const Json* v = j.get("jm")) p.jm = ReadVersion(*v);
  if (const Json* v = j.get("js")) p.js = ReadVersion(*v);
  if (p.jm.present) p.sites.push_back(p.jm.site);
  if (p.js.present) {
    p.sites.push_back(p.js.site);
    for (const auto& s : p.js.sites) p.sites.push_back(s.second);
  }
  return p;
}

const LibraryCategory* Library::Category(const std::string& id) const {
  for (const LibraryCategory& c : categories)
    if (c.id == id) return &c;
  return nullptr;
}

const LibraryPattern* Library::Pattern(const std::string& id) const {
  for (const LibraryPattern& p : patterns)
    if (p.id == id) return &p;
  return nullptr;
}

std::vector<const LibraryPattern*> Library::PatternsIn(const std::string& categoryId) const {
  std::vector<const LibraryPattern*> out;
  for (const LibraryPattern& p : patterns)
    if (p.InCategory(categoryId)) out.push_back(&p);
  return out;
}

std::vector<std::pair<std::string, std::vector<const LibraryCategory*>>> Library::CategoryGroups() const {
  std::vector<std::pair<std::string, std::vector<const LibraryCategory*>>> groups;
  for (const LibraryCategory& c : categories) {
    if (!c.leaf) continue;
    std::string title =
        c.path.size() > 1 ? Join(std::vector<std::string>(c.path.begin(), c.path.end() - 1), " \xe2\x80\xba ") : c.name;
    bool found = false;
    for (auto& g : groups)
      if (g.first == title) {
        g.second.push_back(&c);
        found = true;
      }
    if (!found) groups.push_back({title, {&c}});
  }
  return groups;
}

const LibraryPattern* Library::Find(const std::string& site, const std::string& name, const std::string& categoryId,
                                    const std::string& style) const {
  std::vector<const LibraryPattern*> pool;
  for (const LibraryPattern& p : patterns)
    if (Contains(p.Sites(), site)) pool.push_back(&p);
  auto narrow = [&](auto test) {
    std::vector<const LibraryPattern*> kept;
    for (const LibraryPattern* p : pool)
      if (test(*p)) kept.push_back(p);
    if (!kept.empty()) pool = kept;
  };
  auto styleOf = [&](const LibraryPattern& p) { return p.VersionOfSite(site) == "jm" ? p.jm.style : std::string("Normal"); };
  narrow([&](const LibraryPattern& p) { return p.name == name; });
  narrow([&](const LibraryPattern& p) { return p.InCategory(categoryId); });
  narrow([&](const LibraryPattern& p) {
    return style.empty() || style == styleOf(p) || (style == "JuggleSaver" && styleOf(p) == "Normal");
  });
  return pool.empty() ? nullptr : pool[0];
}

const LibraryPattern* Library::FindCurrent(const CurrentPattern& current) const {
  if (!current.fromLibrary) return nullptr;
  return Find(current.site, current.name, current.categoryId, current.style);
}

std::string Library::CurrentCategory(const LibraryPattern& p, const CurrentPattern& current) const {
  if (p.InCategory(current.categoryId)) return current.categoryId;
  return p.categories.empty() ? "" : p.categories[0];
}

static int Wrap(int i, int n) {
  return ((i % n) + n) % n;
}

const LibraryPattern* Library::AdjacentPattern(const CurrentPattern& current, int step) const {
  const LibraryPattern* p = FindCurrent(current);
  if (!p) return nullptr;
  std::vector<const LibraryPattern*> list = PatternsIn(CurrentCategory(*p, current));
  int index = -1;
  for (size_t i = 0; i < list.size(); i++)
    if (list[i] == p) index = (int)i;
  if (list.empty()) return nullptr;
  return list[Wrap(index + step, (int)list.size())];
}

bool Library::AdjacentCategory(const CurrentPattern& current, int step, std::string* categoryId,
                               const LibraryPattern** first) const {
  std::vector<const LibraryCategory*> list;
  for (const auto& g : CategoryGroups())
    for (const LibraryCategory* c : g.second)
      if (!PatternsIn(c->id).empty()) list.push_back(c);
  if (list.empty()) return false;
  const LibraryPattern* p = FindCurrent(current);
  int index = -1;
  if (p) {
    std::string home = CurrentCategory(*p, current);
    for (size_t i = 0; i < list.size(); i++)
      if (list[i]->id == home) {
        index = (int)i;
        break;
      }
  }
  const LibraryCategory* next =
      index < 0 ? list[step > 0 ? 0 : list.size() - 1] : list[Wrap(index + step, (int)list.size())];
  *categoryId = next->id;
  *first = PatternsIn(next->id)[0];
  return true;
}

std::vector<const LibraryPattern*> Library::Search(const std::string& text, const std::string& key,
                                                   const Json& keys) const {
  std::string trimmed = Trim(text);
  std::string q = Lower(trimmed);
  // words can read as sites (a, b, c are throws); only text with a digit is searched by its throws
  std::string byKey = HasDigit(trimmed) ? key : "";
  std::unordered_map<std::string, const std::string*> keyOf;
  if (!byKey.empty())
    for (const auto& f : keys.fields)
      if (f.second.kind == Json::String) keyOf.emplace(f.first, &f.second.s);
  std::vector<const LibraryPattern*> out;
  for (const LibraryPattern& p : patterns) {
    bool match = q.empty() || Lower(p.name).find(q) != std::string::npos;
    for (const std::string& s : p.Sites())
      if (!match && Lower(s).find(q) != std::string::npos) match = true;
    if (!match && !byKey.empty()) {
      auto own = keyOf.find(p.id);
      match = own != keyOf.end() && *own->second == byKey;
    }
    if (match) out.push_back(&p);
  }
  return out;
}

const std::vector<int> kNormalRows = {13, 0, 4, 0};

std::vector<std::string> StyleBlock(const std::string& name, const std::vector<int>& rows) {
  std::vector<std::string> lines = {"%" + name};
  for (size_t i = 0; i + 3 < rows.size(); i += 4)
    lines.push_back("{" + Padded(rows[i]) + "," + Padded(rows[i + 1]) + "}{" + Padded(rows[i + 2]) + "," +
                    Padded(rows[i + 3]) + "}");
  return lines;
}

const std::vector<int>* Library::StyleRows(const std::string& name) const {
  if (name == "Normal") return &kNormalRows;
  for (const auto& s : styles)
    if (s.first == name) return &s.second;
  return nullptr;
}

std::string Library::ExportJuggleMaster() const {
  std::vector<std::string> lines = {
      "/-------------------------------------",
      "/ JuggleMaster pattern library, exported from JuggleMaster (jugglemaster.net)",
      "/ The original library: JuggleMaster Version 1.60, Copyright (c) 1995-1996 Ken Matsuoka",
      "/-------------------------------------",
      "",
  };
  std::vector<std::string> defined;
  for (const LibraryCategory& c : categories) {
    if (!c.leaf) continue;
    std::vector<const LibraryPattern*> list;
    for (const LibraryPattern* p : PatternsIn(c.id))
      if (p->jm.present) list.push_back(p);
    if (list.empty()) continue;
    lines.push_back("/[ " + Join(c.path, " - ") + " ]");
    lines.push_back("");
    // a category starts with Normal at the default height and dwell
    std::string style = "Normal";
    double hr = kHeightRatio, dr = kDwellRatio;
    for (const LibraryPattern* p : list) {
      const PatternVersion& v = p->jm;
      if (v.dr != dr) lines.push_back("#DR=" + Rounded(v.dr));
      if (v.hr != hr) lines.push_back("#HR=" + Rounded(v.hr));
      if (v.style != style) {
        if (Contains(defined, v.style)) {
          lines.push_back("%" + v.style);
        } else {
          const std::vector<int>* rows = StyleRows(v.style);
          for (const std::string& line : StyleBlock(v.style, rows ? *rows : std::vector<int>())) lines.push_back(line);
          defined.push_back(v.style);
        }
      }
      style = v.style, hr = v.hr, dr = v.dr;
      lines.push_back(p->name == v.site ? v.site : v.site + "\t" + p->name);
    }
    lines.push_back("");
  }
  return Join(lines, "\n");
}

std::string Library::ExportJuggleSaver() const {
  // an entry's parentheses hold its authors and its quotes delimit it
  auto entryName = [](const LibraryPattern& p, const std::string& object) {
    std::string name;
    for (char c : p.name) name += c == '(' ? '[' : c == ')' ? ']' : c == '"' ? '\'' : c;
    if (!object.empty()) name += ", " + object + "s";
    if (!p.credits.empty()) name += " (" + Join(p.credits, " + ") + ")";
    return name;
  };
  std::vector<std::string> lines = {
      "$ ====================================================================== $",
      "$   JuggleSaver pattern library, exported from JuggleMaster              $",
      "$   (jugglemaster.net). Each pattern names its author.                   $",
      "$ ====================================================================== $",
      "",
  };
  for (const LibraryCategory& c : categories) {
    if (!c.leaf) continue;
    std::vector<const LibraryPattern*> list;
    size_t entries = 0;
    for (const LibraryPattern* p : PatternsIn(c.id))
      if (p->js.present) {
        list.push_back(p);
        entries += 1 + p->js.sites.size();
      }
    if (list.empty()) continue;
    std::string title = Join(c.path, " - ");
    lines.push_back("");
    lines.push_back("$ " + title);
    lines.push_back("$ " + std::string(title.size(), '-'));
    lines.push_back("$ (" + std::to_string(entries) + " entries)");
    lines.push_back("");
    for (const LibraryPattern* p : list) {
      lines.push_back("\"" + entryName(*p, "") + "\" " + p->js.site + ";");
      for (const auto& s : p->js.sites) lines.push_back("\"" + entryName(*p, s.first) + "\" " + s.second + ";");
    }
  }
  return Join(lines, "\r\n") + "\r\n";
}

Json PatternJson(const LibraryPattern& p) {
  Json v = Json::MakeObject();
  v.set("id", p.id).set("name", p.name).set("categories", StringList(p.categories));
  v.set("credits", StringList(p.credits)).set("tags", StringList(p.tags));
  v.set("objects", p.objects).set("jugglers", p.jugglers);
  if (!p.prefer.empty()) v.set("prefer", p.prefer);
  if (!p.only.empty()) v.set("only", p.only);
  if (!p.objectStyle.empty()) v.set("objectStyle", p.objectStyle);
  if (p.jm.present) v.set("jm", VersionJson(p.jm, true));
  if (p.js.present) v.set("js", VersionJson(p.js, false));
  return v;
}

Json DerivedJson(const LibraryPattern& p) {
  Json open = Json::MakeObject();
  for (const char* fixed : {"", "jm", "js"}) open.set(fixed, p.OpenVersion(fixed));
  Json plays = Json::MakeObject();
  for (const char* version : {"jm", "js"}) {
    VersionPlay play;
    if (Play(p, version, "", &play)) plays.set(version, PlayJson(play));
  }
  if (!p.js.sites.empty()) {
    Json objects = Json::MakeObject();
    for (const auto& s : p.js.sites) {
      VersionPlay play;
      Play(p, "js", s.first, &play);
      objects.set(s.first, PlayJson(play));
    }
    plays.set("jsObjects", objects);
  }
  Json siteVersions = Json::MakeObject();
  for (const std::string& site : p.Sites()) siteVersions.set(site, p.VersionOfSite(site));
  Json v = Json::MakeObject();
  v.set("sites", StringList(p.Sites())).set("open", open).set("plays", plays).set("siteVersions", siteVersions);
  // the site it opens with, to show after its name: none when long, placed, or the name itself
  std::string shown = p.Version(p.OpenVersion()).site;
  if (shown.size() > 24 || shown.find("@(") != std::string::npos || shown.find(">(") != std::string::npos ||
      shown == p.name)
    shown = "";
  v.set("toy", p.IsToy()).set("shownSite", shown);
  return v;
}

Json Library::ToJson() const {
  Json cats = Json::MakeArray();
  for (const LibraryCategory& c : categories) {
    Json v = Json::MakeObject();
    v.set("id", c.id).set("name", c.name).set("path", StringList(c.path)).set("label", Join(c.path, " \xe2\x80\xba "));
    v.set("parentId", c.parentId.empty() ? Json() : Json(c.parentId)).set("leaf", c.leaf);
    cats.push(v);
  }
  Json list = Json::MakeArray();
  for (const LibraryPattern& p : patterns) list.push(PatternJson(p).set("derived", DerivedJson(p)));
  Json styleList = Json::MakeObject();
  for (const auto& s : styles) {
    Json rows = Json::MakeArray();
    for (int n : s.second) rows.push(n);
    styleList.set(s.first, rows);
  }
  Json v = Json::MakeObject();
  v.set("patterns", list).set("categories", cats).set("styles", styleList);
  return v;
}

}  // namespace jmcore
