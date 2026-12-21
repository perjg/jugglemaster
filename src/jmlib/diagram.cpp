/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#ifdef JUGGLESAVER_SUPPORT
#include "jugglesaver/jugglesaver.h"
#endif
#include "diagram.h"

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// A bounce as Juggling Lab writes it after the throw: "B", "BB", "BF", "BHL" (lift is the default)
static std::string BounceText(const DiagramThrow& t) {
  static const char* styles[] = {"", "F", "HL", "HF"};
  if (t.bounces <= 0) return "";
  return std::string(t.bounces, 'B') + styles[t.bounceStyle & 3];
}

static std::string ValueText(float beats) {
  char text[16];
  int whole = (int)lroundf(beats);
  if (fabsf(beats - whole) > 0.001f) {
    snprintf(text, sizeof(text), "%.2f", beats);
    char* end = text + strlen(text) - 1;
    while (*end == '0') *end-- = '\0';
  }
  else if (whole < 10) {
    snprintf(text, sizeof(text), "%d", whole);
  }
  else {
    snprintf(text, sizeof(text), "%c", 'a' + whole - 10);
  }
  return text;
}

static void Finish(Diagram* diagram) {
  std::sort(diagram->throws.begin(), diagram->throws.end(), [](const DiagramThrow& a, const DiagramThrow& b) {
    if (a.time != b.time) return a.time < b.time;
    if (a.juggler != b.juggler) return a.juggler < b.juggler;
    return a.hand < b.hand;
  });
  diagram->sync.assign(diagram->jugglers, false);
  for (size_t i = 1; i < diagram->throws.size(); i++) {
    const DiagramThrow& a = diagram->throws[i - 1];
    const DiagramThrow& b = diagram->throws[i];
    if (a.time == b.time && a.juggler == b.juggler && a.hand != b.hand) diagram->sync[a.juggler] = true;
  }
}

void BuildJMDiagram(const int* patt, int stride, const int* patts, int pattw, int syn, int mirror,
                    Diagram* diagram) {
  *diagram = Diagram();
  if (pattw <= 0) return;
  // Sync pairs take two beats; async hands alternate, so odd sites repeat once
  int period = syn || pattw % 2 == 0 ? pattw : 2 * pattw;
  diagram->period = (float)period;
  for (int beat = 0; beat < period; beat++) {
    int i = beat % pattw;
    // The engine throws even beats from the left hand, and a sync pair's first throw from the right
    int hand = (syn ? i % 2 : 1 - beat % 2) ^ (mirror ? 1 : 0);
    float time = (float)(syn ? beat - beat % 2 : beat);
    for (int k = 0; k < patts[i]; k++) {
      int value = patt[i * stride + k];
      if (value == 0) continue;
      int beats = abs(value);
      bool cross = syn ? value < 0 : beats % 2 == 1;
      DiagramThrow t;
      t.juggler = t.toJuggler = 0;
      t.hand = hand;
      t.toHand = cross ? 1 - hand : hand;
      t.time = time;
      t.catchTime = time + beats;
      t.label = ValueText((float)beats) + (value < 0 ? "x" : "");
      diagram->throws.push_back(t);
    }
  }
  Finish(diagram);
}

#ifdef JUGGLESAVER_SUPPORT
static int Gcd(int a, int b) { return b == 0 ? a : Gcd(b, a % b); }

bool BuildJSDiagram(const char* site, Diagram* diagram) {
  *diagram = Diagram();
  int len = 0;
  PASSING_LAYOUT layout;
  EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
  if (ext == NULL || len <= 0) {
    free(ext);
    return false;
  }

  bool bars = strchr(site, '|') != NULL;
  // Slot s is thrown by hand s mod 2J (juggler hand mod J, side hand / J) at s + HandShift
  int jugglers = layout.Jugglers;
  int hands = 2 * jugglers;
  int slots = len / Gcd(len, hands) * hands;
  diagram->jugglers = jugglers;
  diagram->period = (float)slots / jugglers;
  for (int s = 0; s < slots; s++) {
    for (int m = s % len; m >= 0; m = ext[m].NextMember) {
      int weight = ext[m].Weight;
      if (weight == 0) continue;
      int from = s % hands;
      int to = (s + weight) % hands;
      DiagramThrow t;
      t.juggler = from % jugglers;
      t.hand = from / jugglers;
      t.toJuggler = to % jugglers;
      t.toHand = to / jugglers;
      float flight = (float)(weight + layout.HandShift[to] - layout.HandShift[from]) / jugglers;
      t.time = fmodf((float)(s + layout.HandShift[from]) / jugglers, diagram->period);
      t.catchTime = t.time + flight;
      t.label = ValueText(flight);
      t.bounces = ext[m].Bounces;
      t.bounceStyle = ext[m].BounceStyle;
      // in bars, a whole-beat pass landing in the other hand from a self of its length: "4xp" (Prechac
      // and interleaved sites have no hands to write)
      int whole = (int)flight;
      if (bars && t.toJuggler != t.juggler && flight == (float)whole && t.toHand != (t.hand ^ (whole & 1)))
        t.label += "x";
      diagram->throws.push_back(t);
    }
  }
  free(ext);
  Finish(diagram);
  // in bars, a juggler whose hands are shifted apart throws them together, even where one of them throws a 0
  for (int j = 0; bars && j < jugglers; j++)
    if (layout.HandShift[j] != layout.HandShift[j + jugglers]) diagram->sync[j] = true;


  // Passes name the catcher (1-based) when there are more than two jugglers: "3p2"
  for (DiagramThrow& t : diagram->throws) {
    if (t.toJuggler != t.juggler) t.label += jugglers > 2 ? "p" + std::to_string(t.toJuggler + 1) : "p";
    else if (diagram->sync[t.juggler] && t.toHand != t.hand) t.label += "x";
    t.label += BounceText(t);
  }
  return true;
}

void ApplyBounceLabels(const PATTERN_INFO& pattern, Diagram& diagram) {
  if (pattern.Jugglers != diagram.jugglers || pattern.ThrowLen <= 0) return;
  for (DiagramThrow& t : diagram.throws) {
    if (!t.bounces) continue;
    const int hand = t.juggler + t.hand * diagram.jugglers;
    const int slot = (int)lroundf(t.time * diagram.jugglers) - pattern.HandShift[hand];
    const THROW_INFO& actual = pattern.pThrowInfo[(slot % pattern.ThrowLen + pattern.ThrowLen) % pattern.ThrowLen];
    const std::string suffix = BounceText(t);
    t.label.resize(t.label.size() - suffix.size());
    t.bounces = actual.Bounces;
    t.bounceStyle = actual.BounceStyle;
    t.label += BounceText(t);
  }
}

int JSDiagramObjects(const PATTERN_INFO* pattern, float time, float period, DiagramObject* objects, int max) {
  int jugglers = pattern->Jugglers;
  int hands = 2 * jugglers;
  float beats = time / jugglers;
  float start = beats - fmodf(beats, period);
  if (start > beats) start -= period;
  int n = 0;
  for (int i = 0; i < pattern->Objects && n < max; i++) {
    const OBJECT_POSITION* object = &pattern->pObjectInfo[i];
    int weight = pattern->pThrowInfo[object->ThrowIndex].TimeInAir;
    int from = ((object->TimeOffset % hands) + hands) % hands;
    // Objects start out waiting in a hand for their first throw
    if (weight == 0 || object->TimeOffset + pattern->HandShift[from] > time) continue;
    int to = (from + weight) % hands;
    DiagramObject& o = objects[n++];
    o.index = i;
    o.juggler = from % jugglers;
    o.hand = from / jugglers;
    o.toJuggler = to % jugglers;
    o.toHand = to / jugglers;
    o.time = (float)(object->TimeOffset + pattern->HandShift[from]) / jugglers - start;
    o.catchTime = (float)(object->TimeOffset + weight + pattern->HandShift[to]) / jugglers - start;
    o.rgb = 0;
  }
  return n;
}
#endif

std::string DiagramToJson(const Diagram& diagram) {
  if (diagram.throws.empty()) return "{}";
  char buf[160];
  std::string json;
  snprintf(buf, sizeof(buf), "{\"jugglers\":%d,\"period\":%.7g,\"sync\":[", diagram.jugglers, diagram.period);
  json += buf;
  for (size_t i = 0; i < diagram.sync.size(); i++) json += (i ? "," : "") + std::string(diagram.sync[i] ? "true" : "false");
  json += "],\"throws\":[";
  for (size_t i = 0; i < diagram.throws.size(); i++) {
    const DiagramThrow& t = diagram.throws[i];
    snprintf(buf, sizeof(buf), "%s{\"j\":%d,\"h\":%d,\"t\":%.7g,\"c\":%.7g,\"tj\":%d,\"th\":%d,\"l\":\"%s\"}", i ? "," : "",
             t.juggler, t.hand, t.time, t.catchTime, t.toJuggler, t.toHand, t.label.c_str());
    json += buf;
  }
  json += "]}";
  return json;
}

std::string DiagramObjectsToJson(const DiagramObject* objects, int count) {
  std::string json = "[";
  char buf[128];
  for (int i = 0; i < count; i++) {
    const DiagramObject& o = objects[i];
    snprintf(buf, sizeof(buf), "%s{\"j\":%d,\"h\":%d,\"tj\":%d,\"th\":%d,\"t\":%.7g,\"c\":%.7g,\"rgb\":%u}",
             i ? "," : "", o.juggler, o.hand, o.toJuggler, o.toHand, o.time, o.catchTime, o.rgb);
    json += buf;
  }
  return json + "]";
}

static bool SameTime(float a, float b) { return fabsf(a - b) < 1e-3f; }

// The passers' names: selfs by their beats when they change hands as their parity says, passes by
// the spins they get (GetDefaultPassSpins)
static const char* PassingWord(const DiagramThrow& t) {
  float beats = t.catchTime - t.time;
  if (t.toJuggler != t.juggler) {
    static const char* passes[] = {"zap", "single", "double", "triple"};
    if (beats < 2 - 1e-3f) return "";
    int spins = (int)floorf(beats - 2 + 1e-3f);
    return spins < 4 ? passes[spins] : "";
  }
  static const char* selfs[] = {"", "zip", "flip", "self", "heff", "trelf"};
  int whole = (int)lroundf(beats);
  if (!SameTime(beats, (float)whole) || whole < 1 || whole > 5) return "";
  return (t.toHand != t.hand) == (whole % 2 == 1) ? selfs[whole] : "";
}

static std::string SheetThrowJson(const Diagram& diagram, const DiagramThrow& t) {
  float beats = t.catchTime - t.time;
  bool pass = t.toJuggler != t.juggler;
  std::string value = ValueText(beats);
  int whole = (int)lroundf(beats);
  if (!pass && SameTime(beats, (float)whole) && (t.toHand != t.hand) != (whole % 2 == 1)) value += "x";
  value += BounceText(t);
  std::string to = pass && diagram.jugglers > 2 ? std::string(1, (char)('A' + t.toJuggler)) : "";
  const char* mark = !pass ? "" : t.toHand == t.hand ? "X" : "||";
  return "{\"v\":\"" + value + "\",\"p\":" + (pass ? "1" : "0") + ",\"to\":\"" + to + "\",\"m\":\"" + mark +
         "\",\"w\":\"" + (diagram.jugglers > 1 ? PassingWord(t) : "") + "\"}";
}

// The objects each hand holds before its first throw: following the throws from the start, a hand
// throwing with nothing caught yet throws one it started with
static void StartObjects(const Diagram& diagram, std::vector<int>* start, float first) {
  start->assign(2 * diagram.jugglers, 0);
  float longest = 0;
  for (const DiagramThrow& t : diagram.throws) longest = fmaxf(longest, t.catchTime - t.time);
  int periods = (int)ceilf(longest / diagram.period) + 2;
  std::vector<DiagramThrow> throws;
  for (int k = 0; k < periods; k++)
    for (DiagramThrow t : diagram.throws) {
      t.time += k * diagram.period;
      t.catchTime += k * diagram.period;
      if (t.time >= first - 1e-3f) throws.push_back(t);
    }
  std::sort(throws.begin(), throws.end(), [](const DiagramThrow& a, const DiagramThrow& b) { return a.time < b.time; });
  std::vector<int> held(2 * diagram.jugglers, 0);
  std::vector<std::pair<float, int>> catches;  // (time, hand) of the throws made so far
  size_t caught = 0;
  for (const DiagramThrow& t : throws) {
    if (t.time > first + diagram.period + longest) break;
    std::sort(catches.begin() + caught, catches.end());
    while (caught < catches.size() && catches[caught].first < t.time + 1e-3f) held[catches[caught++].second]++;
    int hand = t.hand * diagram.jugglers + t.juggler;
    if (held[hand] > 0) held[hand]--;
    else (*start)[hand]++;
    catches.push_back({t.catchTime, t.toHand * diagram.jugglers + t.toJuggler});
  }
}

std::string PatternSheetToJson(const Diagram& diagram) {
  if (diagram.throws.empty() || diagram.period <= 0) return "{}";
  int jugglers = diagram.jugglers;
  int period = (int)lroundf(diagram.period);
  float first = diagram.throws.front().time;
  for (const DiagramThrow& t : diagram.throws) first = fminf(first, t.time);

  // Each juggler's beats, every beat (async) or every other (hands together), from its first; hands
  // together are written right first solo and left first in passing bars
  std::vector<std::vector<std::string>> beats(jugglers);
  std::vector<int> step(jugglers);
  for (int j = 0; j < jugglers; j++) {
    bool sync = j < (int)diagram.sync.size() && diagram.sync[j];
    step[j] = sync ? 2 : 1;
    float t0 = diagram.period;
    for (const DiagramThrow& t : diagram.throws)
      if (t.juggler == j) t0 = fminf(t0, t.time);
    t0 = fmodf(t0, (float)step[j]);
    for (int k = 0; k * step[j] < period; k++) {
      float time = t0 + k * step[j];
      std::string beat = "[";
      for (int side = 0; side < (sync ? 2 : 1); side++) {
        std::string hand = "[";
        for (const DiagramThrow& t : diagram.throws) {
          if (t.juggler != j || !SameTime(t.time, time) || (sync && t.hand != (jugglers > 1 ? 1 - side : side))) continue;
          hand += (hand.size() > 1 ? "," : "") + SheetThrowJson(diagram, t);
        }
        beat += (side ? "," : "") + hand + "]";
      }
      beats[j].push_back(beat + "]");
    }
  }

  // The shortest repeat that every juggler's beats follow
  int repeat = period;
  for (int p = 1; p < period; p++) {
    if (period % p != 0) continue;
    bool ok = true;
    for (int j = 0; j < jugglers && ok; j++) {
      if (p % step[j] != 0) { ok = false; break; }
      int n = (int)beats[j].size(), m = p / step[j];
      for (int k = 0; k < n && ok; k++) ok = beats[j][k] == beats[j][(k + m) % n];
    }
    if (ok) { repeat = p; break; }
  }

  std::vector<int> start;
  StartObjects(diagram, &start, first);
  int objects = 0;
  for (int n : start) objects += n;

  char buf[96];
  snprintf(buf, sizeof(buf), "{\"jugglers\":%d,\"objects\":%d,\"period\":%d,\"rows\":[", jugglers, objects, repeat);
  std::string json = buf;
  for (int j = 0; j < jugglers; j++) {
    int firstHands = 0;
    for (const DiagramThrow& t : diagram.throws)
      if (t.juggler == j && SameTime(t.time, first)) firstHands |= t.hand == 0 ? 1 : 2;
    snprintf(buf, sizeof(buf), "%s{\"start\":[%d,%d],\"first\":%d,\"beats\":[", j ? "," : "", start[jugglers + j], start[j],
             firstHands);
    json += buf;
    for (int k = 0; k < repeat / step[j]; k++) json += (k ? "," : "") + beats[j][k];
    json += "]}";
  }
  return json + "]}";
}

// Times as fractions with a small denominator, e.g. 3.67 beats of a Prechac site is 11/3
static void Fraction(float x, long* num, long* den) {
  for (long d = 1; d <= 12; d++) {
    float n = roundf(x * d);
    if (fabsf(x * d - n) < 0.03f) {
      *num = (long)n;
      *den = d;
      return;
    }
  }
  *num = lroundf(x * 840);
  *den = 840;
}

static long LongGcd(long a, long b) { return b == 0 ? (a < 0 ? -a : a) : LongGcd(b, a % b); }
static long Lcm(long a, long b) { return a / LongGcd(a, b) * b; }

namespace {
struct KeyEvent {
  int j, h;
  long t, v;  // time and beats in the air, in units of the common denominator
  int tj, th;
  int b;      // bounces and their style: a bounced 4 is not a 4
  bool operator<(const KeyEvent& o) const {
    if (j != o.j) return j < o.j;
    if (h != o.h) return h < o.h;
    if (t != o.t) return t < o.t;
    if (v != o.v) return v < o.v;
    if (tj != o.tj) return tj < o.tj;
    if (th != o.th) return th < o.th;
    return b < o.b;
  }
  bool operator==(const KeyEvent& o) const {
    return j == o.j && h == o.h && t == o.t && v == o.v && tj == o.tj && th == o.th && b == o.b;
  }
};
}  // namespace

std::string DiagramKey(const Diagram& d) {
  struct Raw {
    int j, h;
    long tn, td, vn, vd;
    int tj, th, b;
  };
  std::vector<Raw> raw;
  long pn, pd;
  Fraction(d.period, &pn, &pd);
  long m = pd;
  for (size_t i = 0; i < d.throws.size(); i++) {
    const DiagramThrow& t = d.throws[i];
    Raw r = {t.juggler, t.hand, 0, 1, 0, 1, t.toJuggler, t.toHand, t.bounces * 4 + t.bounceStyle};
    Fraction(t.time, &r.tn, &r.td);
    Fraction(t.catchTime - t.time, &r.vn, &r.vd);
    if (r.vn == 0) continue;
    m = Lcm(m, Lcm(r.td, r.vd));
    raw.push_back(r);
  }
  if (raw.empty()) return "";
  // times stay in units of 1/m beat: dividing them down would make (8,8)(0,0) the (4,4) it is not
  long P = pn * (m / pd);
  if (P <= 0) return "";
  std::vector<KeyEvent> ev;
  for (size_t i = 0; i < raw.size(); i++) {
    const Raw& r = raw[i];
    KeyEvent e = {r.j, r.h, ((r.tn * (m / r.td)) % P + P) % P, r.vn * (m / r.vd), r.tj, r.th, r.b};
    ev.push_back(e);
  }
  // identical events stay: two equal throws of a multiplex are two throws
  std::sort(ev.begin(), ev.end());

  // the shortest period the throws repeat with
  for (long p = 1; p < P; p++) {
    if (P % p) continue;
    std::vector<KeyEvent> shifted = ev;
    for (size_t i = 0; i < shifted.size(); i++) shifted[i].t = (shifted[i].t + p) % P;
    std::sort(shifted.begin(), shifted.end());
    if (shifted != ev) continue;
    std::vector<KeyEvent> reduced;
    for (size_t i = 0; i < ev.size(); i++)
      if (ev[i].t < p) reduced.push_back(ev[i]);
    ev = reduced;
    P = p;
    break;
  }

  int J = d.jugglers;
  std::vector<std::vector<int> > perms;
  if (J <= 5) {
    std::vector<int> p(J);
    for (int i = 0; i < J; i++) p[i] = i;
    do perms.push_back(p);
    while (std::next_permutation(p.begin(), p.end()));
  }
  else {
    for (int r = 0; r < J; r++)
      for (int s = 0; s < 2; s++) {
        int step = s == 0 ? 1 : J - 1;
        std::vector<int> p(J);
        for (int i = 0; i < J; i++) p[i] = (i * step + r) % J;
        perms.push_back(p);
      }
  }
  std::vector<KeyEvent> best;
  for (size_t pi = 0; pi < perms.size(); pi++)
    for (int mirror = 0; mirror < 2; mirror++)
      for (long s = 0; s < P; s++) {
        std::vector<KeyEvent> k;
        for (size_t i = 0; i < ev.size(); i++) {
          const KeyEvent& e = ev[i];
          KeyEvent x = {perms[pi][e.j], e.h ^ mirror, ((e.t - s) % P + P) % P, e.v, perms[pi][e.tj], e.th ^ mirror,
                        e.b};
          k.push_back(x);
        }
        std::sort(k.begin(), k.end());
        if (best.empty() || k < best) best = k;
      }

  char text[64];
  snprintf(text, sizeof(text), "%d %ld", J, P);
  std::string key = text;
  for (size_t i = 0; i < best.size(); i++) {
    const KeyEvent& e = best[i];
    snprintf(text, sizeof(text), " %d %d %ld %ld %d %d", e.j, e.h, e.t, e.v, e.tj, e.th);
    key += text;
    if (e.b != 0) {
      snprintf(text, sizeof(text), "b%d", e.b);
      key += text;
    }
  }
  return key;
}
