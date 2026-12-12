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
#include "query.h"

#include <stdint.h>

using namespace jmcore;

namespace {

const int kObjectsMin = 3;
const int kObjectsMax = 12;
const int kPassingEvery = 5;
const int kRecentLimit = 10;
const int kTwoDOneIn = 15;
const int kOtherEngineOneIn = 4;
const int kPassingOneIn = 5;

// Categories of tutorials and deliberately extreme patterns
const char* kExcluded[] = {"learn-3", "learn-4", "learn-5", "hard"};

bool Excluded(const LibraryPattern& p) {
  if (p.IsToy()) return true;
  for (const char* c : kExcluded)
    if (p.InCategory(c)) return true;
  return false;
}

// A JuggleSaver site that bounces throws on the floor ("4B", "<4pB 3|3 4pB>"), which keeps its balls: B after
// a digit, x or p, with a ^ between them or not
bool Bounces(const LibraryPattern& p) {
  if (!p.js.present) return false;
  const std::string& s = p.js.site;
  for (size_t i = 1; i < s.size(); i++) {
    if (s[i] != 'B') continue;
    size_t before = s[i - 1] == '^' && i >= 2 ? i - 2 : i - 1;
    char c = s[before];
    if ((c >= '0' && c <= '9') || c == 'x' || c == 'p') return true;
  }
  return false;
}

// splitmix32 from the pick's seed: the app's own random numbers choose each pick
class Random {
 public:
  explicit Random(uint32_t seed) : state(seed) {}
  uint32_t Next() {
    uint32_t z = (state += 0x9e3779b9u);
    z = (z ^ (z >> 16)) * 0x85ebca6bu;
    z = (z ^ (z >> 13)) * 0xc2b2ae35u;
    return z ^ (z >> 16);
  }
  int Below(int n) { return (int)(((uint64_t)Next() * (uint64_t)n) >> 32); }

 private:
  uint32_t state;
};

}  // namespace

struct jm_shuffler {
  std::vector<const LibraryPattern*> solo, passing;
  std::vector<std::string> recent;
  int sincePassing = 0;
};

extern "C" {

jm_shuffler* jm_shuffler_new(jm_library* lib) {
  jm_shuffler* s = new jm_shuffler;
  if (lib)
    for (const LibraryPattern& p : lib->library.patterns) {
      if (Excluded(p) || p.objects < kObjectsMin || p.objects > kObjectsMax) continue;
      (p.jugglers > 1 ? s->passing : s->solo).push_back(&p);
    }
  return s;
}

void jm_shuffler_free(jm_shuffler* s) {
  delete s;
}

int jm_shuffler_candidates(jm_shuffler* s) {
  return s ? (int)(s->solo.size() + s->passing.size()) : 0;
}

const char* jm_shuffler_next(jm_shuffler* s, unsigned int seed) {
  if (!s) return Returned(Json());
  Random random(seed);
  bool mustPass = s->sincePassing >= kPassingEvery - 1;
  bool wantPassing = !s->passing.empty() && (mustPass || s->solo.empty() || random.Below(kPassingOneIn) == 0);
  const std::vector<const LibraryPattern*>& pool = wantPassing ? s->passing : s->solo;
  if (pool.empty()) return Returned(Json());

  std::vector<const LibraryPattern*> fresh;
  for (const LibraryPattern* p : pool) {
    bool recent = false;
    for (const std::string& id : s->recent) recent = recent || id == p->id;
    if (!recent) fresh.push_back(p);
  }
  const std::vector<const LibraryPattern*>& from = fresh.empty() ? pool : fresh;
  const LibraryPattern& pattern = *from[random.Below((int)from.size())];

  s->recent.push_back(pattern.id);
  if ((int)s->recent.size() > kRecentLimit) s->recent.erase(s->recent.begin());
  s->sincePassing = wantPassing ? 0 : s->sincePassing + 1;

  std::string own = pattern.OpenVersion();
  std::string other = own == "js" ? "jm" : "js";
  bool otherEngine = pattern.only.empty() && random.Below(kOtherEngineOneIn) == 0;
  std::string version = otherEngine && pattern.Version(other).present ? other : own;
  bool switchEngine = otherEngine && version == own;
  bool inJuggleSaver = (version == "js") != switchEngine;

  // a JuggleSaver site brings its own objects, and a bounce pattern bounces balls
  static const char* passingObjects[] = {"club", "fish"};
  static const char* soloObjects[] = {"ball", "club", "ring"};
  Json object;
  if (Bounces(pattern)) object = Json();
  else if (wantPassing) object = Json(passingObjects[random.Below(2)]);
  else if (!inJuggleSaver) object = Json(soloObjects[random.Below(3)]);
  bool twoD = !inJuggleSaver && random.Below(kTwoDOneIn) == 0;

  Json pick = Json::MakeObject();
  pick.set("pattern", pattern.id).set("version", version).set("switchEngine", switchEngine);
  pick.set("object", object).set("twoD", twoD);
  return Returned(pick);
}

const char* jm_pattern_title(const char* name, const char* site) {
  // the name, unless it only repeats the site (ignoring spaces and case)
  auto squeezed = [](const char* given) {
    std::string text = given ? given : "", out;
    for (size_t i = 0, n; i < text.size(); i += n ? n : 1)
      if ((n = JsSpaceAt(text, i, false)) == 0) out += text[i];
    return Lower(out);
  };
  return Returned(squeezed(name) == squeezed(site) ? Json() : Json(name ? name : ""));
}

const char* jm_shuffler_settings(void) {
  Json v = Json::MakeObject();
  v.set("objectsMin", kObjectsMin).set("objectsMax", kObjectsMax).set("passingEvery", kPassingEvery);
  v.set("recentLimit", kRecentLimit).set("twoDOneIn", kTwoDOneIn).set("otherEngineOneIn", kOtherEngineOneIn);
  return Returned(v);
}

}  // extern "C"
