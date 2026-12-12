/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#include "generator.h"

#include <string.h>
#include <algorithm>
#include <chrono>
#include <vector>

namespace {

const int kHands = 2;
const int kSlots = GEN_MAX_THROW + 1;

// What lands in each hand (each juggler, when passing) 0, 1, 2, ... beats from now
struct State {
  unsigned char at[kHands][kSlots];
  bool operator==(const State& other) const { return memcmp(at, other.at, sizeof at) == 0; }
};

// A throw as a byte that compares as the throws do: its beats in the air and whether it goes to the other
// hand (juggler); 0 is an empty hand
typedef unsigned char Throw;
inline Throw MakeThrow(int beats, int other) { return (Throw)(beats * 2 + other + 1); }
inline int ThrowBeats(Throw t) { return (t - 1) / 2; }
inline int ThrowOther(Throw t) { return (t - 1) % 2; }

// A beat's throws packed so that beats compare as their throws do: hand 0's then hand 1's, each hand's
// highest first
typedef unsigned int Beat;
inline Throw BeatThrow(Beat beat, int hand, int i) { return (Throw)(beat >> (24 - 8 * (hand * 2 + i))); }

struct Found {
  std::vector<Beat> beats;
  bool ground;
};

class Search {
 public:
  Search(const GenOptions& options, const std::function<bool(const GenPattern&)>& accept)
      : opt(options), accept(accept) {
    hands = opt.kind == GEN_ASYNC ? 1 : 2;
    // a sync beat is both hands' throws, and a throw of 2n lands n beats on
    slots = opt.kind == GEN_SYNC ? opt.maxThrow / 2 : opt.maxThrow;
    cap = opt.multiplex >= 2 ? 2 : 1;
    started = std::chrono::steady_clock::now();
  }

  bool Run() {
    if (slots < 1 || slots > GEN_MAX_THROW || opt.objects < 1 || opt.maxPeriod < 1 ||
        opt.maxPeriod > GEN_MAX_PERIOD)
      return true;
    for (period = opt.sequences ? opt.maxPeriod : 1; period <= opt.maxPeriod; period++) {
      found.clear();
      memset(&start, 0, sizeof start);
      Starts(0, opt.objects);
      std::sort(found.begin(), found.end(), [](const Found& a, const Found& b) { return a.beats > b.beats; });
      for (const Found& f : found) {
        GenPattern pattern;
        pattern.site = Site(f.beats);
        pattern.period = period;
        pattern.ground = f.ground;
        if (!accept(pattern)) return true;
      }
      if (outOfTime) return false;
    }
    return true;
  }

 private:
  const GenOptions& opt;
  const std::function<bool(const GenPattern&)>& accept;
  int hands, slots, cap;
  int period = 0;
  State start;
  State path[GEN_MAX_PERIOD + 1];
  Beat beats[GEN_MAX_PERIOD];
  std::vector<Found> found;
  std::chrono::steady_clock::time_point started;
  long nodes = 0;
  bool outOfTime = false;

  bool Prime() const { return (opt.flags & GEN_PRIME) && !opt.sequences; }
  int Value(int beats) const { return opt.kind == GEN_SYNC ? 2 * beats : beats; }

  // Every state of the objects, each as a pattern's first
  void Starts(int index, int left) {
    if (outOfTime) return;
    if (left == 0) {
      path[0] = start;
      Next(0);
      return;
    }
    if (index == hands * slots) return;
    unsigned char& count = start.at[index / slots][index % slots];
    for (int c = std::min(cap, left); c >= 0; c--) {
      count = (unsigned char)c;
      Starts(index + 1, left - c);
    }
    count = 0;
  }

  // The beat after d beats, from path[d]
  void Next(int d) {
    if ((++nodes & 1023) == 0 && opt.budgetMs > 0) {
      std::chrono::duration<double, std::milli> spent = std::chrono::steady_clock::now() - started;
      if (spent.count() > opt.budgetMs) outOfTime = true;
    }
    if (outOfTime) return;
    if (d == period) {
      if (path[d] == start) Finish();
      return;
    }
    State next;
    memset(&next, 0, sizeof next);
    for (int h = 0; h < hands; h++) memcpy(next.at[h], path[d].at[h] + 1, slots - 1);
    Throw throws[kHands * 2] = {0, 0, 0, 0};
    Place(d, 0, 0, 255, next, throws);
  }

  // Throw i of hand h, no higher than the hand's last
  void Place(int d, int h, int i, Throw bound, State& next, Throw* throws) {
    if (h == hands) {
      EndBeat(d, next, throws);
      return;
    }
    int holding = path[d].at[h][0];
    if (i >= holding) {
      if (holding == 0 && (opt.flags & GEN_NO0)) return;
      Place(d, h + 1, 0, 255, next, throws);
      return;
    }
    for (int b = slots; b >= 1; b--) {
      for (int other = hands - 1; other >= 0; other--) {
        // holds are 2s to the same hand; passes are 2 or higher
        if ((opt.flags & GEN_NO2) && Value(b) == 2 && !other) continue;
        if (opt.kind == GEN_PASSING && other && b == 1) continue;
        Throw t = MakeThrow(b, other);
        if (t > bound) continue;
        unsigned char& lands = next.at[other ? 1 - h : h][b - 1];
        if (lands >= cap) continue;
        lands++;
        throws[h * 2 + i] = t;
        Place(d, h, i + 1, t, next, throws);
        throws[h * 2 + i] = 0;
        lands--;
      }
    }
  }

  void EndBeat(int d, const State& next, const Throw* throws) {
    Beat beat = (Beat)throws[0] << 24 | (Beat)throws[1] << 16 | (Beat)throws[2] << 8 | throws[3];
    // only the rotation that starts with its highest beat
    if (d > 0 && beat > beats[0] && !opt.sequences) return;
    beats[d] = beat;
    // what is still in the air when the period ends must be in the start state
    int left = period - d - 1;
    for (int h = 0; h < hands; h++)
      for (int t = left; t < slots; t++)
        if (next.at[h][t] > start.at[h][t - left]) return;
    if (Prime()) {
      for (int j = left > 0 ? 0 : 1; j <= d; j++)
        if (next == path[j]) return;
    }
    path[d + 1] = next;
    Next(d + 1);
  }

  void Finish() {
    int n = period;
    if (!opt.sequences) {
      // not a shorter pattern repeated
      for (int p = 1; p < n; p++) {
        if (n % p) continue;
        int i = 0;
        while (i < n && beats[i] == beats[(i + p) % n]) i++;
        if (i == n) return;
      }
      // and no later rotation higher
      for (int r = 1; r < n; r++) {
        for (int i = 0; i < n; i++) {
          Beat a = beats[(i + r) % n], b = beats[i];
          if (a > b) return;
          if (a < b) break;
        }
      }
    }
    // a passing pattern passes at least once
    if (opt.kind == GEN_PASSING && !Any([](Throw t) { return ThrowOther(t) == 1; })) return;
    bool ground = false;
    for (int j = 0; j < n && !ground; j++) ground = Ground(path[j]);
    if ((opt.flags & GEN_GROUND) && !ground) return;
    if (Bounces() && !opt.sequences && !Any([this](Throw t) { return Value(ThrowBeats(t)) >= 3; })) return;
    Found f;
    f.beats.assign(beats, beats + n);
    f.ground = ground;
    found.push_back(f);
  }

  // Whether any throw of the period is one test likes
  template <typename Test>
  bool Any(Test test) const {
    for (int i = 0; i < period; i++)
      for (int k = 0; k < kHands * 2; k++) {
        Throw t = BeatThrow(beats[i], k / 2, k % 2);
        if (t != 0 && test(t)) return true;
      }
    return false;
  }

  // The ground state: one object a hand a beat, the earliest first
  bool Ground(const State& s) const {
    bool gap = false;
    for (int t = 0; t < slots; t++) {
      bool any = false, empty = false;
      for (int h = 0; h < hands; h++) {
        if (s.at[h][t] > 1) return false;
        if (s.at[h][t]) any = true;
        else empty = true;
      }
      if (gap && any) return false;
      if (empty) gap = true;
    }
    return true;
  }

  bool Bounces() const { return opt.bounce != GEN_BOUNCE_NONE && cap == 1; }

  std::string ThrowText(Throw t) const {
    int value = Value(ThrowBeats(t));
    std::string text(1, (char)(value < 10 ? '0' + value : 'A' + value - 10));
    if (ThrowOther(t)) text += opt.kind == GEN_SYNC ? "x" : "p";
    if (Bounces() && value >= 3) text += opt.bounce == GEN_BOUNCE_FORCE ? "BF" : "B";
    return text;
  }

  std::string HandText(Beat beat, int hand) const {
    Throw a = BeatThrow(beat, hand, 0), b = BeatThrow(beat, hand, 1);
    if (a == 0) return "0";
    if (b == 0) return ThrowText(a);
    return "[" + ThrowText(a) + (opt.kind == GEN_PASSING ? "/" : "") + ThrowText(b) + "]";
  }

  std::string Site(const std::vector<Beat>& beats) const {
    std::string site;
    if (opt.kind == GEN_PASSING) {
      for (int h = 0; h < 2; h++) {
        site += h == 0 ? "<" : "|";
        for (size_t i = 0; i < beats.size(); i++) site += (i ? " " : "") + HandText(beats[i], h);
      }
      return site + ">";
    }
    for (Beat beat : beats)
      site += opt.kind == GEN_SYNC ? "(" + HandText(beat, 0) + "," + HandText(beat, 1) + ")" : HandText(beat, 0);
    return site;
  }
};

}  // namespace

bool Generate(const GenOptions& options, const std::function<bool(const GenPattern&)>& accept) {
  Search search(options, accept);
  return search.Run();
}
