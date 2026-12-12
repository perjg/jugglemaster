/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#include "passing_grid.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <set>

namespace {

// A throw as written: value ("6", "12" or "C"), "x", "p" with any juggler number, the rest (object, spins, ...)
struct ThrowText {
  std::string value, cross, rest;
  bool hasPass = false;
  std::string target;  // the digits after "p"
};

bool IsSpace(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

bool ParseThrow(const std::string& text, ThrowText* out) {
  size_t i = 0;
  if (i < text.size() && text[i] >= '0' && text[i] <= '9')
    while (i < text.size() && text[i] >= '0' && text[i] <= '9') i++;
  else if (i < text.size() && text[i] >= 'A' && text[i] <= 'Z')
    i++;
  else
    return false;
  out->value = text.substr(0, i);
  out->cross = "";
  if (i < text.size() && text[i] == 'x') out->cross = "x", i++;
  out->hasPass = false;
  out->target = "";
  if (i < text.size() && text[i] == 'p') {
    out->hasPass = true;
    size_t start = ++i;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9') i++;
    out->target = text.substr(start, i - start);
  }
  out->rest = text.substr(i);
  return true;
}

std::string Slice(const std::string& site, int start, int stop) {
  if (start < 0) start = 0;
  if (stop > (int)site.size()) stop = (int)site.size();
  return start < stop ? site.substr(start, stop - start) : "";
}

// 0-9, then A-Z for 10-35
std::string ValueText(int v) {
  return v < 10 ? std::to_string(v) : std::string(1, (char)(55 + v));
}

// The pass part of a throw: none to the thrower, "p" between two jugglers, "pN" among more
std::string PassText(int thrower, int to, int jugglers) {
  return to == thrower ? "" : jugglers == 2 ? "p" : "p" + std::to_string(to + 1);
}

struct Edit {
  int start, stop;
  std::string text;
};

std::string ApplyEdits(const std::string& site, std::vector<Edit> edits) {
  std::stable_sort(edits.begin(), edits.end(), [](const Edit& a, const Edit& b) { return a.start > b.start; });
  std::string s = site;
  for (const Edit& e : edits) s = Slice(s, 0, e.start) + e.text + Slice(s, e.stop, (int)s.size());
  return s;
}

std::vector<const PassingCheckBeat*> AllBeats(const PassingCheck& grid) {
  std::vector<const PassingCheckBeat*> out;
  for (const PassingCheckRow& r : grid.rows)
    for (const PassingCheckBeat& b : r.beats) out.push_back(&b);
  return out;
}

// A "J<n>:" site's throws, one per slot, over until the site comes round to the first juggler again
std::vector<std::string> SlotTexts(const std::string& site, const PassingCheck& grid) {
  std::map<int, std::string> byStart;
  for (const PassingCheckBeat* b : AllBeats(grid)) byStart[b->start] = Slice(site, b->start, b->stop);
  std::vector<std::string> texts;
  for (const auto& e : byStart) texts.push_back(e.second);
  std::vector<std::string> out;
  for (int s = 0; !texts.empty() && s < grid.period * grid.jugglers; s++) out.push_back(texts[s % texts.size()]);
  return out;
}

// The "J<n>:" site with these throws, spaced as it was
std::string WithSlots(const std::string& site, const PassingCheck& grid, const std::vector<std::string>& texts) {
  std::vector<const PassingCheckBeat*> beats = AllBeats(grid);
  if (beats.empty()) return site;
  int first = beats[0]->start, last = beats[0]->stop;
  for (const PassingCheckBeat* b : beats) first = std::min(first, b->start), last = std::max(last, b->stop);
  int second = last;
  for (const PassingCheckBeat* b : beats)
    if (b->start > first) second = std::min(second, b->start);
  std::string between = Slice(site, first, second);
  bool spaced = std::any_of(between.begin(), between.end(), IsSpace);
  std::string joined;
  for (size_t i = 0; i < texts.size(); i++) joined += (i && spaced ? " " : "") + texts[i];
  return Slice(site, 0, first) + joined + Slice(site, last, (int)site.size());
}

struct Member {
  int start;
  std::string text;
};

// "[3p/3]" as its members and where each starts; false for a multiplex without slashes
bool SplitMultiplex(const std::string& text, int at, std::vector<Member>* out) {
  if (text.empty() || text.back() != ']' || text.find('/') == std::string::npos) return false;
  std::string inner = text.substr(1, text.size() - 2);
  int from = 1;
  size_t pos = 0;
  while (true) {
    size_t slash = inner.find('/', pos);
    std::string part = inner.substr(pos, slash == std::string::npos ? std::string::npos : slash - pos);
    size_t lead = 0, end = part.size();
    while (lead < part.size() && IsSpace(part[lead])) lead++;
    while (end > lead && IsSpace(part[end - 1])) end--;
    out->push_back({at + from + (int)lead, part.substr(lead, end - lead)});
    from += (int)part.size() + 1;
    if (slash == std::string::npos) break;
    pos = slash + 1;
  }
  return true;
}

// Each single throw's (or slashed multiplex member's) "p..." part as write(thrower, receiver) gives it, if it does
std::vector<Edit> PassEdits(const std::string& site, const PassingCheck& grid,
                            const std::function<bool(int, int, std::string*)>& write) {
  std::vector<Edit> edits;
  for (int j = 0; j < (int)grid.rows.size(); j++) {
    const PassingCheckRow& row = grid.rows[j];
    if (row.sync) continue;
    for (const PassingCheckBeat& beat : row.beats) {
      std::string text = Slice(site, beat.start, beat.stop);
      std::vector<Member> members;
      if (!text.empty() && text[0] == '[') {
        if (!SplitMultiplex(text, beat.start, &members)) continue;
      } else {
        members.push_back({beat.start, text});
      }
      if (members.size() != std::max<size_t>(beat.throws.size(), 1)) continue;
      for (size_t i = 0; i < members.size(); i++) {
        ThrowText m;
        if (!ParseThrow(members[i].text, &m) || i >= beat.throws.size()) continue;
        std::string pass;
        if (!write(j, beat.throws[i].to, &pass)) continue;
        int head = (int)(m.value.size() + m.cross.size());
        int old = m.hasPass ? 1 + (int)m.target.size() : 0;
        edits.push_back({members[i].start + head, members[i].start + head + old, pass});
      }
    }
  }
  return edits;
}

bool IsOk(const PassingCheck& grid) {
  return grid.readable && grid.problems.empty();
}

const PassingCheckBeat* BeatAt(const PassingCheck& grid, int j, int k) {
  if (j < 0 || j >= (int)grid.rows.size() || k < 0 || k >= (int)grid.rows[j].beats.size()) return nullptr;
  return &grid.rows[j].beats[k];
}

struct Cell {
  int j, k;
  bool operator==(const Cell& o) const { return j == o.j && k == o.k; }
};

// A throw a beat or two longer or shorter, to another juggler, with its "x" taken off or put on
std::vector<PassingThrowChange> Variants(const PassingCheck& grid, const std::string& site, Cell cell) {
  std::vector<PassingThrowChange> out;
  const PassingCheckBeat* beat = BeatAt(grid, cell.j, cell.k);
  if (!beat || !PassingIsEditable(grid, site, cell.j, cell.k)) return out;
  const PassingCheckThrow* t = beat->throws.empty() ? nullptr : &beat->throws[0];
  int value = t ? t->value : 0, to = t ? t->to : cell.j;
  bool cross = t ? t->cross != 0 : false;
  const int steps[] = {1, -1, 2, -2};
  if (grid.interleaved) {
    for (int d : steps) {
      int v = value + d;
      if (v >= 0 && v <= PASSING_MAX_VALUE) out.push_back({v, (cell.j + v) % grid.jugglers, false});
    }
    return out;
  }
  if (value > 0) out.push_back({value, to, !cross});
  for (int d : steps) {
    int v = value + d;
    if (v >= 0 && v <= PASSING_MAX_VALUE) out.push_back({v, to, cross && v > 0});
  }
  if (value > 0)
    for (int r = 0; r < grid.jugglers; r++)
      if (r != to) out.push_back({value, r, false});
  return out;
}

bool PassIsDiagonal(const PassingCheckBeat& beat, const PassingCheckThrow& t) {
  return t.landHand == beat.hand;
}

}  // namespace

bool PassingIsEditable(const PassingCheck& grid, const std::string& site, int j, int k) {
  const PassingCheckBeat* beat = BeatAt(grid, j, k);
  ThrowText m;
  return beat && !grid.rows[j].sync && beat->throws.size() <= 1 && ParseThrow(Slice(site, beat->start, beat->stop), &m);
}

std::string PassingSetThrow(const std::string& site, const PassingCheck& grid, int j, int k,
                            const PassingThrowChange& change) {
  const PassingCheckBeat* beat = BeatAt(grid, j, k);
  ThrowText m;
  if (!beat || !ParseThrow(Slice(site, beat->start, beat->stop), &m)) return site;
  if (change.value < 0 || change.value > PASSING_MAX_VALUE || change.to < 0 || change.to >= grid.jugglers) return site;
  std::string rest = m.rest;
  // a throw where there was a 0 takes the row's objects
  if (beat->throws.empty() && rest.empty())
    for (const PassingCheckBeat& b : grid.rows[j].beats) {
      ThrowText other;
      if (ParseThrow(Slice(site, b.start, b.stop), &other) && other.value != "0") {
        rest = other.rest;
        break;
      }
    }
  if (grid.interleaved) {
    std::string text = change.value == 0 ? "0" : ValueText(change.value) + rest;
    std::vector<std::string> texts = SlotTexts(site, grid);
    std::set<int> starts;
    for (const PassingCheckBeat* b : AllBeats(grid)) starts.insert(b->start);
    if (starts.size() == texts.size()) return ApplyEdits(site, {{beat->start, beat->stop, text}});
    size_t slot = (size_t)(k * grid.jugglers + j);
    if (slot < texts.size()) texts[slot] = text;
    return WithSlots(site, grid, texts);
  }
  std::string text = change.value == 0 ? "0"
                                       : ValueText(change.value) + (change.cross ? "x" : "") +
                                             PassText(j, change.to, grid.jugglers) + rest;
  return ApplyEdits(site, {{beat->start, beat->stop, text}});
}

std::string PassingInsertBeat(const std::string& site, const PassingCheck& grid, int k) {
  if (k < 0) return site;
  if (grid.interleaved) {
    std::vector<std::string> texts = SlotTexts(site, grid);
    int n = grid.jugglers;
    if ((size_t)((k + 1) * n) > texts.size()) return site;
    std::vector<std::string> copy(texts.begin() + k * n, texts.begin() + (k + 1) * n);
    texts.insert(texts.begin() + (k + 1) * n, copy.begin(), copy.end());
    return WithSlots(site, grid, texts);
  }
  std::vector<Edit> edits;
  for (const PassingCheckRow& row : grid.rows) {
    if (row.sync || row.beats.empty()) continue;
    const PassingCheckBeat& beat = row.beats[k % row.beats.size()];
    edits.push_back({beat.stop, beat.stop, " " + Slice(site, beat.start, beat.stop)});
  }
  return ApplyEdits(site, edits);
}

std::string PassingRemoveBeat(const std::string& site, const PassingCheck& grid, int k) {
  if (k < 0) return site;
  if (grid.interleaved) {
    std::vector<std::string> texts = SlotTexts(site, grid);
    int n = grid.jugglers;
    if ((int)texts.size() <= n || (size_t)((k + 1) * n) > texts.size()) return site;
    texts.erase(texts.begin() + k * n, texts.begin() + (k + 1) * n);
    return WithSlots(site, grid, texts);
  }
  std::vector<Edit> edits;
  for (const PassingCheckRow& row : grid.rows) {
    if (row.beats.size() <= 1 || row.sync) continue;
    size_t i = k % row.beats.size();
    const PassingCheckBeat& beat = row.beats[i];
    // with the space before it, or after it for the first
    if (i > 0) edits.push_back({row.beats[i - 1].stop, beat.stop, ""});
    else edits.push_back({beat.start, row.beats[1].start, ""});
  }
  return ApplyEdits(site, edits);
}

bool PassingCanChangeJugglers(const PassingCheck& grid) {
  if (!grid.readable || grid.interleaved) return false;
  for (const PassingCheckRow& r : grid.rows)
    if (r.sync) return false;
  return true;
}

std::string PassingAddJuggler(const std::string& site, const PassingCheck& grid) {
  if (!PassingCanChangeJugglers(grid) || grid.jugglers >= PASSING_MAX_JUGGLERS || grid.rows.empty()) return site;
  std::vector<Edit> edits = PassEdits(site, grid, [](int thrower, int to, std::string* pass) {
    if (to == thrower) return false;
    *pass = "p" + std::to_string(to + 1);
    return true;
  });
  std::string threes;
  for (size_t i = 0; i < grid.rows[0].beats.size(); i++) threes += i ? " 3" : "3";
  const PassingCheckRow& last = grid.rows.back();
  edits.push_back({last.stop, last.stop, "|" + threes});
  return ApplyEdits(site, edits);
}

std::string PassingRemoveJuggler(const std::string& site, const PassingCheck& grid, int j) {
  if (!PassingCanChangeJugglers(grid) || grid.jugglers <= 2 || j < 0 || j >= grid.jugglers ||
      j >= (int)grid.rows.size())
    return site;
  auto after = [j](int n) { return n > j ? n - 1 : n; };
  int jugglers = grid.jugglers;
  std::vector<Edit> all = PassEdits(site, grid, [&](int thrower, int to, std::string* pass) {
    if (thrower == j) return false;
    *pass = to == j ? "" : PassText(after(thrower), after(to), jugglers - 1);
    return true;
  });
  const PassingCheckRow& row = grid.rows[j];
  std::vector<Edit> edits;
  for (const Edit& e : all)
    if (e.start < row.start || e.start >= row.stop) edits.push_back(e);
  // the row with the "|" before it, or after it for the first
  if (j > 0) edits.push_back({grid.rows[j - 1].stop, row.stop, ""});
  else edits.push_back({row.start, grid.rows[1].start, ""});
  return ApplyEdits(site, edits);
}

int PassingValueTo(const PassingCheck& grid, int j, int value, int to) {
  if (value == 0 || grid.jugglers <= 0) return value;
  for (int d = 0; d < grid.jugglers; d++)
    for (int v : {value + d, value - d})
      if (v >= 1 && v <= PASSING_MAX_VALUE && (j + v) % grid.jugglers == to) return v;
  return value;
}

std::string PassingThrowLabel(const PassingCheck& grid, int j, const PassingThrowChange& c) {
  if (c.value == 0 || grid.interleaved) return ValueText(c.value);
  return ValueText(c.value) + (c.cross ? "x" : "") + PassText(j, c.to, grid.jugglers);
}

std::vector<PassingFix> PassingSuggestFixes(const std::string& site, const PassingCheck& grid,
                                            const PassingChecker& check, int max, double budgetMs) {
  std::vector<PassingFix> fixes;
  if (!grid.readable || IsOk(grid)) return fixes;
  auto deadline = std::chrono::steady_clock::now() + std::chrono::duration<double, std::milli>(budgetMs);
  // the cells the problems are about, the throws behind them first
  std::vector<Cell> focus;
  auto add = [&](int j, int k) {
    Cell c = {j, k};
    if (k >= 0 && std::find(focus.begin(), focus.end(), c) == focus.end()) focus.push_back(c);
  };
  for (const PassingProblem& p : grid.problems)
    for (const std::vector<int>& t : p.throws)
      if (t.size() >= 2) add(t[0], t[1]);
  for (const PassingProblem& p : grid.problems) add(p.juggler, p.beat);
  std::vector<Cell> all, order = focus;
  for (int j = 0; j < (int)grid.rows.size(); j++)
    for (int k = 0; k < (int)grid.rows[j].beats.size(); k++)
      if (PassingIsEditable(grid, site, j, k)) all.push_back({j, k});
  for (const Cell& c : all)
    if (std::find(focus.begin(), focus.end(), c) == focus.end()) order.push_back(c);
  std::set<std::string> seen;
  auto found = [&](const std::string& s, std::vector<PassingFixChange> changes) {
    if (seen.insert(s).second) fixes.push_back({s, changes});
  };
  auto done = [&] { return (int)fixes.size() >= max || std::chrono::steady_clock::now() > deadline; };

  for (const Cell& cell : order)
    for (const PassingThrowChange& c : Variants(grid, site, cell)) {
      if (done()) return fixes;
      std::string s = PassingSetThrow(site, grid, cell.j, cell.k, c);
      if (IsOk(check(s))) found(s, {{cell.j, cell.k, PassingThrowLabel(grid, cell.j, c)}});
    }
  for (const Cell& first : focus)
    for (const PassingThrowChange& c1 : Variants(grid, site, first)) {
      if (done()) return fixes;
      std::string s1 = PassingSetThrow(site, grid, first.j, first.k, c1);
      PassingCheck g1 = check(s1);
      if (!g1.readable) continue;
      for (const Cell& second : all) {
        if (second == first) continue;
        for (const PassingThrowChange& c2 : Variants(g1, s1, second)) {
          if (done()) return fixes;
          std::string s2 = PassingSetThrow(s1, g1, second.j, second.k, c2);
          if (IsOk(check(s2)))
            found(s2, {{first.j, first.k, PassingThrowLabel(grid, first.j, c1)},
                       {second.j, second.k, PassingThrowLabel(g1, second.j, c2)}});
        }
      }
    }
  return fixes;
}

std::string PassingMakePassType(const std::string& site, const PassingCheck& grid, const PassingChecker& check,
                                int j, int k, bool diagonal) {
  const PassingCheckBeat* beat = BeatAt(grid, j, k);
  if (!beat || beat->throws.empty() || grid.interleaved) return "";
  const PassingCheckThrow& t = beat->throws[0];
  if (t.to == j) return "";
  bool cross = t.cross != 0;
  const PassingThrowChange tries[] = {
      {t.value, t.to, !cross}, {t.value + 1, t.to, cross}, {t.value - 1, t.to, cross},
      {t.value + 1, t.to, false}, {t.value - 1, t.to, false},
  };
  // one that keeps the pattern working first
  std::string landed;
  for (const PassingThrowChange& c : tries) {
    if (c.value < 2 || c.value > PASSING_MAX_VALUE) continue;
    std::string s = PassingSetThrow(site, grid, j, k, c);
    PassingCheck g = check(s);
    const PassingCheckBeat* b = BeatAt(g, j, k);
    const PassingCheckThrow* moved = b && !b->throws.empty() ? &b->throws[0] : nullptr;
    if (!b || !moved || !moved->caught || PassIsDiagonal(*b, *moved) != diagonal) continue;
    if (IsOk(g)) return s;
    if (landed.empty()) landed = s;
  }
  return landed;
}
