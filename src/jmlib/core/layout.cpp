/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

/* The ladder and causal diagrams' layout, from the engine's diagram (jm_get_diagram, diagram.h) */

#include "include/jm_core.h"

#include "core.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <vector>

using namespace jmcore;

namespace {

struct Throw {
  int juggler, hand, toJuggler, toHand;
  double time, catchTime;
  std::string label;
};

struct Diagram {
  int jugglers = 0;
  double period = 0;
  std::vector<bool> sync;
  std::vector<Throw> throws;
  bool Sync(int j) const { return j >= 0 && j < (int)sync.size() && sync[j]; }
};

struct Object {
  int juggler, hand, toJuggler, toHand;
  double time, catchTime;
  int rgb;
};

struct Point {
  double x, y;
};

bool ReadDiagram(const Json& v, Diagram* d) {
  d->jugglers = (int)v.num("jugglers");
  d->period = v.num("period");
  if (const Json* sync = v.get("sync"))
    for (const Json& s : sync->items) d->sync.push_back(s.kind == Json::Bool && s.b);
  if (const Json* throws = v.get("throws"))
    for (const Json& t : throws->items)
      d->throws.push_back({(int)t.num("j"), (int)t.num("h"), (int)t.num("tj"), (int)t.num("th"), t.num("t"), t.num("c"),
                           t.str("l")});
  for (const Throw& t : d->throws)
    if (!isfinite(t.time) || !isfinite(t.catchTime)) return false;
  return !d->throws.empty() && d->period > 0 && isfinite(d->period) && d->jugglers > 0;
}

std::vector<Object> ReadObjects(const Json& v) {
  std::vector<Object> out;
  for (const Json& o : v.items)
    out.push_back({(int)o.num("j"), (int)o.num("h"), (int)o.num("tj"), (int)o.num("th"), o.num("t"), o.num("c"),
                   (int)o.num("rgb") & 0xffffff});
  return out;
}

// Times come as decimals (thirds of a beat in three-person patterns), so they are compared with some slack
bool SameTime(double a, double b) {
  return fabs(a - b) < 1e-3;
}

bool IsHold(const Throw& t) {
  return t.toJuggler == t.juggler && t.toHand == t.hand && SameTime(t.catchTime - t.time, 2);
}

// Where a strip shows now, how many pixels a beat takes, and the beats shown before and after now: about two
// periods, at least 8 and at most 16 beats, with now this far across so that most of it shows what comes next
const double kNowAt = 0.3;
struct Timeline {
  double nowX, beatWidth, before, after;
};
Timeline MakeTimeline(double period, double width) {
  double beats = std::min(16.0, std::max(8.0, 2 * period));
  return {width * kNowAt, width / beats, beats * kNowAt, beats * (1 - kNowAt)};
}

// The throws of every period that overlaps [from, to], with their times moved to that period
std::vector<Throw> RepeatThrows(const Diagram& d, double from, double to) {
  double longest = -INFINITY;
  for (const Throw& t : d.throws) longest = std::max(longest, t.catchTime - t.time);
  int first = (int)floor((from - longest) / d.period) - 1;
  int last = (int)ceil(to / d.period);
  std::vector<Throw> out;
  for (int k = first; k <= last; k++) {
    double shift = k * d.period;
    for (const Throw& t : d.throws) {
      if (t.catchTime + shift < from || t.time + shift > to) continue;
      Throw moved = t;
      moved.time += shift;
      moved.catchTime += shift;
      out.push_back(moved);
    }
  }
  return out;
}

// The colour of the object making each throw, where known: each object is followed from the throw it is on,
// forward (the catching hand's throw at the catch is its next throw) and back (its previous throw is the one
// this hand caught when it made this one)
// 0xRRGGBB per throw, -1 where unknown
std::vector<int> ObjectColors(const std::vector<Throw>& throws, const std::vector<Object>& objects) {
  std::vector<int> colors(throws.size(), -1);
  auto find = [&](auto match) -> int {
    for (size_t i = 0; i < throws.size(); i++)
      if (colors[i] < 0 && match(throws[i])) return (int)i;
    return -1;
  };
  // every object takes its own throw first: in a multiplex several throws leave one hand together
  std::vector<int> starts;
  for (const Object& o : objects) {
    int start = find([&](const Throw& t) {
      return t.juggler == o.juggler && t.hand == o.hand && t.toJuggler == o.toJuggler && t.toHand == o.toHand &&
             SameTime(t.time, o.time) && SameTime(t.catchTime, o.catchTime);
    });
    if (start >= 0) colors[start] = o.rgb;
    starts.push_back(start);
  }
  for (size_t k = 0; k < objects.size(); k++) {
    if (starts[k] < 0) continue;
    int color = objects[k].rgb;
    for (int i = starts[k];;) {
      const Throw& t = throws[i];
      i = find([&](const Throw& n) { return n.juggler == t.toJuggler && n.hand == t.toHand && SameTime(n.time, t.catchTime); });
      if (i < 0) break;
      colors[i] = color;
    }
    for (int i = starts[k];;) {
      const Throw& t = throws[i];
      i = find([&](const Throw& p) { return p.toJuggler == t.juggler && p.toHand == t.hand && SameTime(p.catchTime, t.time); });
      if (i < 0) break;
      colors[i] = color;
    }
  }
  return colors;
}

Point CurvePoint(Point from, Point control, Point to, double p) {
  double q = 1 - p;
  return {q * q * from.x + 2 * q * p * control.x + p * p * to.x, q * q * from.y + 2 * q * p * control.y + p * p * to.y};
}

Json PointJson(Point p) {
  Json v = Json::MakeObject();
  v.set("x", p.x).set("y", p.y);
  return v;
}

// A multiplex is one node with all its throws: "[34]"
struct Node {
  Point at;
  double time;
  std::string label;
  bool current;
  int labelSide;
};

void AddNode(std::vector<Node>& nodes, const Node& node) {
  for (Node& n : nodes)
    if (n.at.x == node.at.x && n.at.y == node.at.y) {
      std::string inner = n.label;
      if (!inner.empty() && inner.front() == '[') inner.erase(0, 1);
      if (!inner.empty() && inner.back() == ']') inner.pop_back();
      n.label = "[" + inner + node.label + "]";
      return;
    }
  nodes.push_back(node);
}

Json NodesJson(const std::vector<Node>& nodes) {
  Json out = Json::MakeArray();
  for (const Node& n : nodes) {
    Json v = Json::MakeObject();
    v.set("at", PointJson(n.at)).set("time", n.time).set("label", n.label).set("current", n.current);
    v.set("labelSide", n.labelSide);
    out.push(v);
  }
  return out;
}

// Room above the top rail and below the bottom one for same-hand arcs, as a share of a juggler's block; more
// when several pass, so each juggler's rails stand apart from the next juggler's
double ArcRoom(int jugglers) {
  return jugglers > 1 ? 0.3 : 0.24;
}
// A same-hand arc this many beats long or more uses all of the room
const double kTallestArc = 6;

Json Ladder(const Diagram& d, double now, double width, double height, const std::vector<Object>* objects) {
  Timeline tl = MakeTimeline(d.period, width);
  double block = height / d.jugglers, room = block * ArcRoom(d.jugglers);
  auto x = [&](double t) { return tl.nowX + (t - now) * tl.beatWidth; };
  auto y = [&](int j, int h) { return j * block + (h == 0 ? room : block - room); };

  Json rails = Json::MakeArray();
  for (int j = 0; j < d.jugglers; j++)
    for (int h = 0; h < 2; h++) {
      Json rail = Json::MakeObject();
      rail.set("juggler", j).set("hand", h).set("y", y(j, h));
      rails.push(rail);
    }
  Json rungs = Json::MakeArray();
  for (double b = ceil(now - tl.before); b <= now + tl.after; b++) rungs.push(x(b));

  Json curves = Json::MakeArray();
  std::vector<Node> nodes;
  std::vector<Throw> throws = RepeatThrows(d, now - tl.before, now + tl.after);
  std::vector<int> colors = objects ? ObjectColors(throws, *objects) : std::vector<int>(throws.size(), -1);
  for (size_t i = 0; i < throws.size(); i++) {
    const Throw& t = throws[i];
    Point from = {x(t.time), y(t.juggler, t.hand)}, to = {x(t.catchTime), y(t.toJuggler, t.toHand)};
    const char* kind = t.toJuggler != t.juggler ? "pass" : t.toHand != t.hand ? "cross" : IsHold(t) ? "hold" : "self";
    Point control = {(from.x + to.x) / 2, (from.y + to.y) / 2};
    if (!strcmp(kind, "self")) {
      // bulges away from the other rail; the curve's peak is half the control point's offset
      double rise = 2 * room * std::min(1.0, (t.catchTime - t.time) / kTallestArc) * 0.9;
      control = {control.x, from.y + (t.hand == 0 ? -rise : rise)};
    }
    Json curve = Json::MakeObject();
    curve.set("kind", kind).set("beats", t.catchTime - t.time);
    curve.set("from", PointJson(from)).set("control", PointJson(control)).set("to", PointJson(to));
    if (now >= t.time && now < t.catchTime)
      curve.set("object", PointJson(CurvePoint(from, control, to, (now - t.time) / (t.catchTime - t.time))));
    if (colors[i] >= 0) curve.set("objectColor", colors[i]);
    curves.push(curve);
    if (t.time < now - tl.before || t.time > now + tl.after) continue;
    AddNode(nodes, {from, t.time, t.label, now >= t.time && now < t.time + 1, t.hand == 0 ? 1 : -1});
  }
  Json v = Json::MakeObject();
  v.set("rails", rails).set("rungs", rungs).set("curves", curves).set("nodes", NodesJson(nodes)).set("nowX", tl.nowX);
  return v;
}

// How far an arrow within a row arcs away from it, per beat it spans, as a share of a juggler's block
const double kArcPerBeat = 0.12;
const double kMaxArc = 0.4;

Json Causal(const Diagram& d, double now, double width, double height, const std::vector<Object>* objects) {
  Timeline tl = MakeTimeline(d.period, width);
  double block = height / d.jugglers;
  auto x = [&](double t) { return tl.nowX + (t - now) * tl.beatWidth; };
  auto y = [&](int j, int h) {
    return j * block + (d.Sync(j) ? (h == 0 ? block / 3 : (2 * block) / 3) : block / 2);
  };
  // arrows in the top row of a block arc up, in the bottom row of a sync block down
  auto away = [&](int j, int h) { return d.Sync(j) && h == 1 ? 1 : -1; };

  Json rows = Json::MakeArray();
  for (int j = 0; j < d.jugglers; j++)
    for (int h = 0; h < (d.Sync(j) ? 2 : 1); h++) {
      Json row = Json::MakeObject();
      row.set("juggler", j).set("hand", d.Sync(j) ? Json(h) : Json()).set("y", y(j, h));
      rows.push(row);
    }

  Json arrows = Json::MakeArray();
  std::vector<Node> nodes;
  std::vector<Throw> throws = RepeatThrows(d, now - tl.before - 2, now + tl.after + 2);
  std::vector<int> colors = objects ? ObjectColors(throws, *objects) : std::vector<int>(throws.size(), -1);
  for (size_t i = 0; i < throws.size(); i++) {
    const Throw& t = throws[i];
    Point from = {x(t.time), y(t.juggler, t.hand)};
    bool current = now >= t.time && now < t.time + 1;
    double forced = t.catchTime - 2;
    Point to = {x(forced), y(t.toJuggler, t.toHand)};
    if (!SameTime(forced, t.time) || to.y != from.y) {
      Point control = {(from.x + to.x) / 2, (from.y + to.y) / 2};
      if (to.y == from.y) {
        double rise = std::min(kMaxArc, kArcPerBeat * fabs(forced - t.time)) * block;
        control = {control.x, from.y + 2 * rise * away(t.juggler, t.hand)};
      }
      Json arrow = Json::MakeObject();
      arrow.set("beats", t.catchTime - t.time);
      arrow.set("from", PointJson(from)).set("control", PointJson(control)).set("to", PointJson(to));
      arrow.set("pass", t.toJuggler != t.juggler).set("current", current);
      if (colors[i] >= 0) arrow.set("objectColor", colors[i]);
      arrows.push(arrow);
    }
    if (t.time < now - tl.before || t.time > now + tl.after) continue;
    AddNode(nodes, {from, t.time, t.label, current, -away(t.juggler, t.hand)});
  }
  Json v = Json::MakeObject();
  v.set("rows", rows).set("arrows", arrows).set("nodes", NodesJson(nodes)).set("nowX", tl.nowX);
  return v;
}

}  // namespace

extern "C" {

const char* jm_layout_diagram(const char* mode, const char* diagram, const char* objects, double now, double width,
                              double height) {
  Diagram d;
  if (!ReadDiagram(ReadArgument(diagram), &d) || !(width > 0) || !(height > 0) || !isfinite(now) || !isfinite(width) ||
      !isfinite(height))
    return Returned(Json());
  Json given = ReadArgument(objects);
  std::vector<Object> list = ReadObjects(given);
  const std::vector<Object>* colored = given.kind == Json::Array ? &list : nullptr;
  std::string m = mode ? mode : "";
  if (m == "ladder") return Returned(Ladder(d, now, width, height, colored));
  if (m == "causal") return Returned(Causal(d, now, width, height, colored));
  return Returned(Json());
}

const char* jm_layout_timeline(double period, double width) {
  Timeline tl = MakeTimeline(period, width);
  Json v = Json::MakeObject();
  v.set("nowX", tl.nowX).set("beatWidth", tl.beatWidth).set("before", tl.before).set("after", tl.after);
  return Returned(v);
}

int jm_layout_value_color(double beats) {
  // one colour per throw value, fractional passes taking the nearest: 1 to 9, and everything higher like 9
  static const int colors[] = {0xf472b6, 0xa3a3a3, 0x60a5fa, 0x4ade80, 0xfacc15, 0xfb923c, 0xf87171, 0xc084fc, 0x2dd4bf};
  double rounded = floor(beats + 0.5);
  int n = !(rounded >= 1) ? 1 : rounded > 9 ? 9 : (int)rounded;
  return colors[n - 1];
}

double jm_layout_strip_height(const char* mode, const char* diagram) {
  Diagram d;
  if (!ReadDiagram(ReadArgument(diagram), &d)) return 0;
  // ladders two rails per juggler, causal diagrams one row per juggler and another for each juggler whose hands
  // throw together
  if (mode && !strcmp(mode, "ladder")) return d.jugglers == 1 ? 110 : std::min(240, 70 * d.jugglers);
  int rows = d.jugglers;
  for (int j = 0; j < d.jugglers; j++) rows += d.Sync(j);
  return std::min(240, 30 + 40 * rows);
}

}  // extern "C"
