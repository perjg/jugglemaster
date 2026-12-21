/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#include "passing_check.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef JUGGLESAVER_SUPPORT
#include <map>
#include <set>
#include <tuple>
#include <cstring>

#include "jugglesaver/js_passing.h"
#include "jugglesaver/jugglesaver.h"
#include "jugglesaver/routine.h"
#endif

namespace {

// js_passing.cpp's: the longest throw the engine's site holds, in slots
const int kMaxSlots = 35;
// beats checked at most before giving up on a period
const int kMaxPeriod = 4096;

int Gcd(int a, int b) { return b == 0 ? a : Gcd(b, a % b); }

}  // namespace

#ifdef JUGGLESAVER_SUPPORT

namespace {

struct Thrown {
  int juggler, beat, member;
  bool operator<(const Thrown& o) const {
    return std::tie(juggler, beat, member) < std::tie(o.juggler, o.beat, o.member);
  }
};

// The hand a row starts with, from its hands specifiers; -1 when they do not have the hands take turns
// (RowStartHand in js_passing.cpp)
int StartHand(const PASSING_ROW& row) {
  int start = row.Tokens[0].Hand < 0 ? 0 : row.Tokens[0].Hand;
  for (int i = 0; i < row.Count; i++) {
    int hand = row.Tokens[i].Hand;
    if (hand >= 0 && (row.Count % 2 != 0 || hand != (start ^ (i & 1)))) return -1;
  }
  return start;
}

class Checker {
 public:
  Checker(const PASSING_PATTERN& pattern, PassingCheck* out) : p(pattern), out(out) {}

  void Run() {
    int J = p.Jugglers;
    out->jugglers = J;
    int period = 2;
    for (int j = 0; j < J; j++) {
      start[j] = StartHand(p.Rows[j]);
      if (start[j] < 0) {
        Add("hands", j, -1, -1, {});
        start[j] = 0;
      }
      int count = p.Rows[j].Count;
      period = period / Gcd(period, count) * count;
      if (period > kMaxPeriod) period = kMaxPeriod;
    }
    out->period = period;
    Rows();
    for (int t = 0; t < period; t++)
      for (int j = 0; j < J; j++) Throws(j, t, period);
    Balance(period);
  }

 private:
  const PASSING_PATTERN& p;
  PassingCheck* out;
  int start[JS_MAX_JUGGLERS];
  // per juggler, hand and time in the period: objects thrown, and the throws landing
  std::map<std::tuple<int, int, int>, int> thrown;
  std::map<std::tuple<int, int, int>, std::vector<Thrown> > landing;
  std::set<std::tuple<std::string, int, int> > reported;

  int Value(const PASSING_THROW& t) const { return t.Slots / p.Jugglers; }
  int Receiver(int j, const PASSING_THROW& t) const {
    return t.To == PASSING_SELF ? j : t.To == PASSING_NEXT ? (j + 1) % p.Jugglers : t.To;
  }

  // The beat (index into the row) juggler j's hand throws at time t; -1 when it throws nothing then
  int BeatAt(int j, int hand, int t) const {
    const PASSING_ROW& row = p.Rows[j];
    if (row.Sync) return t % 2 == 0 ? t % row.Count + hand : -1;
    return ((start[j] + t) & 1) == hand ? t % row.Count : -1;
  }

  void Rows() {
    double objects = 0;
    for (int j = 0; j < p.Jugglers; j++) {
      const PASSING_ROW& row = p.Rows[j];
      PassingCheckRow r;
      r.start = row.TextStart;
      r.stop = row.TextStop;
      r.sync = row.Sync != 0;
      int sum = 0;
      for (int k = 0; k < row.Count; k++) {
        const PASSING_TOKEN& token = row.Tokens[k];
        PassingCheckBeat beat;
        beat.start = row.TextStart + token.Start;
        beat.stop = row.TextStart + token.Stop;
        beat.hand = row.Sync ? k & 1 : (start[j] + k) & 1;
        for (int m = 0; m < token.Members; m++) {
          const PASSING_THROW& t = token.Throw[m];
          if (t.Slots == 0) continue;
          PassingCheckThrow thrown;
          thrown.value = Value(t);
          thrown.to = Receiver(j, t);
          thrown.cross = t.Cross;
          beat.throws.push_back(thrown);
          sum += thrown.value;
        }
        r.beats.push_back(beat);
      }
      objects += (double)sum / row.Count;
      out->rows.push_back(r);
    }
    out->objects = objects;
  }

  // The throws juggler j makes at time t
  void Throws(int j, int t, int period) {
    for (int hand = 0; hand < 2; hand++) {
      int k = BeatAt(j, hand, t);
      if (k < 0) continue;
      const PASSING_TOKEN& token = p.Rows[j].Tokens[k];
      std::vector<PassingCheckThrow>& listed = out->rows[j].beats[k].throws;
      int member = 0;
      for (int m = 0; m < token.Members; m++) {
        const PASSING_THROW& t0 = token.Throw[m];
        if (t0.Slots == 0) {
          if (t0.To != PASSING_SELF || t0.Cross) Add("zero", j, hand, k, {});
          continue;
        }
        thrown[std::make_tuple(j, hand, t)]++;
        Thrown which = {j, k, member};
        PassingCheckThrow& shown = listed[member++];
        int v = Value(t0), to = Receiver(j, t0);
        if (t0.To >= 0 && to == j) Add("self", j, hand, k, {which});
        // a pass's weight in the engine's site depends on its layout; a self throw's is v * J
        if (to == j && v * p.Jugglers > kMaxSlots) Add("high", j, hand, k, {which});
        if (v < 3 && std::strstr(t0.Suffix, "^B")) Add("bounce", j, hand, k, {which});
        if (v == 1 && to != j) Add("short", j, hand, k, {which});
        int lands = t + v, landHand = (hand ^ v ^ t0.Cross) & 1;
        int beat = BeatAt(to, landHand, lands);
        if (shown.landHand < 0) {
          shown.caught = beat >= 0;
          shown.landHand = landHand;
          // the receiver's beat then, thrown by the other hand when this one does not throw
          shown.landBeat = beat >= 0 ? beat : BeatAt(to, landHand ^ 1, lands);
        }
        if (beat < 0) {
          Add("offbeat", j, hand, k, {which});
          continue;
        }
        landing[std::make_tuple(to, landHand, lands % period)].push_back(which);
      }
    }
  }

  // Each hand catches, on each beat, as many objects as it throws
  void Balance(int period) {
    for (int t = 0; t < period; t++) {
      for (int j = 0; j < p.Jugglers; j++) {
        for (int hand = 0; hand < 2; hand++) {
          int k = BeatAt(j, hand, t);
          if (k < 0) continue;
          std::tuple<int, int, int> at = std::make_tuple(j, hand, t);
          int throws = thrown.count(at) ? thrown[at] : 0;
          const std::vector<Thrown>& caught = landing[at];
          if ((int)caught.size() > throws) {
            std::vector<Thrown> sorted(caught);
            Add("collide", j, hand, k, sorted);
          } else if ((int)caught.size() < throws) {
            Add("empty", j, hand, k, {});
          }
        }
      }
    }
  }

  void Add(const std::string& kind, int juggler, int hand, int beat, std::vector<Thrown> throws) {
    if (!reported.insert(std::make_tuple(kind, juggler, beat)).second) return;
    std::set<Thrown> unique(throws.begin(), throws.end());
    PassingProblem problem;
    problem.kind = kind;
    problem.juggler = juggler;
    problem.hand = hand;
    problem.beat = beat;
    for (const Thrown& t : unique) problem.throws.push_back({t.juggler, t.beat, t.member});
    out->problems.push_back(problem);
  }
};

// A "J<n>:" site's throws as a grid (passing_check.h)
class Interleaved {
 public:
  Interleaved(const std::string& site, PassingCheck* out) : site(site), out(out) {}

  bool Run() {
    int len = 0, J = 1;
    std::vector<int> starts(site.size() + 1);
    EXT_SITE_INFO* info = ReadSiteBeats(site.c_str(), &len, &J, starts.data(), (int)starts.size());
    if (info == NULL || len == 0 || J < 2) {
      free(info);
      return false;
    }
    std::vector<std::vector<int> > weights(len);
    for (int i = 0; i < len; i++)
      for (int m = i; m >= 0; m = info[m].NextMember) weights[i].push_back(info[m].Weight);
    free(info);
    starts[len] = (int)site.size();

    // the site over until it starts with the first juggler again
    int slots = len / Gcd(len, J) * J, beats = slots / J;
    out->interleaved = true;
    out->readable = true;
    out->jugglers = J;
    out->period = beats;
    out->rows.resize(J);
    double sum = 0;
    for (int i = 0; i < len; i++)
      for (int w : weights[i]) sum += w;
    out->objects = sum / len;

    // checked until both the throws and the hands, which come round every 2J slots, start over
    int span = slots / Gcd(slots, 2 * J) * 2 * J;
    std::vector<int> thrown(span, 0), first(span, span);
    std::vector<std::vector<Thrown> > landing(span);
    for (int j = 0; j < J; j++) {
      PassingCheckRow& row = out->rows[j];
      row.start = starts[0];
      row.stop = Trimmed(starts[len]);
      row.sync = false;
      for (int k = 0; k < beats; k++) {
        int i = (k * J + j) % len;
        PassingCheckBeat beat;
        beat.start = starts[i];
        beat.stop = Trimmed(starts[i + 1]);
        beat.hand = k & 1;
        for (int w : weights[i]) {
          if (w == 0) continue;
          int lands = k * J + j + w;
          PassingCheckThrow t;
          t.value = w;
          t.to = lands % J;
          t.cross = 0;
          t.landHand = (lands / J) & 1;
          t.landBeat = (lands % slots) / J;
          t.caught = true;
          beat.throws.push_back(t);
        }
        row.beats.push_back(beat);
      }
    }
    for (int s = 0; s < span; s++) {
      const PassingCheckBeat& beat = out->rows[s % J].beats[(s / J) % beats];
      for (int m = 0; m < (int)beat.throws.size(); m++) {
        int lands = (s + beat.throws[m].value) % span;
        thrown[s]++;
        landing[lands].push_back({s % J, (s / J) % beats, m});
        if (s < first[lands]) first[lands] = s;
      }
    }
    // where the throws made the first time round land first, as each throw's landing says
    for (int pass = 0; pass < 2; pass++) {
      for (int s = 0; s < span; s++) {
        if ((first[s] < slots) != (pass == 0)) continue;
        if ((int)landing[s].size() > thrown[s]) Add("collide", s, landing[s]);
        else if ((int)landing[s].size() < thrown[s]) Add("empty", s, {});
      }
    }
    return true;
  }

 private:
  const std::string& site;
  PassingCheck* out;

  int Trimmed(int stop) const {
    while (stop > 0 && isspace((unsigned char)site[stop - 1])) stop--;
    return stop;
  }

  std::set<std::tuple<std::string, int, int> > reported;

  void Add(const char* kind, int slot, const std::vector<Thrown>& throws) {
    int J = out->jugglers, juggler = slot % J, beat = (slot / J) % out->period;
    if (!reported.insert(std::make_tuple(std::string(kind), juggler, beat)).second) return;
    std::set<Thrown> unique(throws.begin(), throws.end());
    PassingProblem problem;
    problem.kind = kind;
    problem.juggler = juggler;
    problem.hand = (slot / J) & 1;
    problem.beat = beat;
    for (const Thrown& t : unique) problem.throws.push_back({t.juggler, t.beat, t.member});
    out->problems.push_back(problem);
  }
};

}  // namespace

bool CheckPassing(const char* site, PassingCheck* out) {
  *out = PassingCheck();
  if (site == NULL) return false;
  PASSING_PATTERN* pattern = new PASSING_PATTERN();
  bool parsed = !IsRoutine(site) && ParsePassing(site, pattern) != 0 && pattern->Notation == PASSING_SYNC;
  out->bars = parsed;
  out->readable = parsed && pattern->Jugglers > 1;
  if (out->readable) {
    Checker checker(*pattern, out);
    checker.Run();
  }
  delete pattern;
  if (!parsed && site[0] == 'J' && !IsRoutine(site)) {
    *out = PassingCheck();
    Interleaved(site, out).Run();
  }
  return out->readable;
}

#else

bool CheckPassing(const char*, PassingCheck* out) {
  *out = PassingCheck();
  return false;
}

#endif

std::string PassingCheckToJson(const PassingCheck& check) {
  char buf[160];
  snprintf(buf, sizeof buf,
           "{\"bars\":%d,\"jn\":%d,\"readable\":%d,\"jugglers\":%d,\"period\":%d,\"objects\":%g,\"rows\":[",
           check.bars ? 1 : 0, check.interleaved ? 1 : 0, check.readable ? 1 : 0, check.jugglers, check.period, check.objects);
  std::string json = buf;
  for (size_t j = 0; j < check.rows.size(); j++) {
    const PassingCheckRow& row = check.rows[j];
    snprintf(buf, sizeof buf, "%s{\"start\":%d,\"stop\":%d,\"sync\":%d,\"beats\":[", j ? "," : "", row.start, row.stop,
             row.sync ? 1 : 0);
    json += buf;
    for (size_t k = 0; k < row.beats.size(); k++) {
      const PassingCheckBeat& beat = row.beats[k];
      snprintf(buf, sizeof buf, "%s{\"start\":%d,\"stop\":%d,\"hand\":%d,\"throws\":[", k ? "," : "", beat.start,
               beat.stop, beat.hand);
      json += buf;
      for (size_t m = 0; m < beat.throws.size(); m++) {
        const PassingCheckThrow& t = beat.throws[m];
        snprintf(buf, sizeof buf, "%s{\"v\":%d,\"to\":%d,\"x\":%d,\"lh\":%d,\"lb\":%d,\"c\":%d}", m ? "," : "", t.value,
                 t.to, t.cross, t.landHand, t.landBeat, t.caught ? 1 : 0);
        json += buf;
      }
      json += "]}";
    }
    json += "]}";
  }
  json += "],\"problems\":[";
  for (size_t i = 0; i < check.problems.size(); i++) {
    const PassingProblem& problem = check.problems[i];
    snprintf(buf, sizeof buf, "%s{\"kind\":\"%s\",\"j\":%d,\"h\":%d,\"b\":%d,\"throws\":[", i ? "," : "",
             problem.kind.c_str(), problem.juggler, problem.hand, problem.beat);
    json += buf;
    for (size_t n = 0; n < problem.throws.size(); n++) {
      const std::vector<int>& t = problem.throws[n];
      snprintf(buf, sizeof buf, "%s[%d,%d,%d]", n ? "," : "", t[0], t[1], t[2]);
      json += buf;
    }
    json += "]}";
  }
  return json + "]}";
}
