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
      diagram->throws.push_back(t);
    }
  }
  free(ext);
  Finish(diagram);


  // Passes name the catcher (1-based) when there are more than two jugglers: "3p2"
  for (DiagramThrow& t : diagram->throws) {
    if (t.toJuggler != t.juggler) t.label += jugglers > 2 ? "p" + std::to_string(t.toJuggler + 1) : "p";
    else if (diagram->sync[t.juggler] && t.toHand != t.hand) t.label += "x";
  }
  return true;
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
