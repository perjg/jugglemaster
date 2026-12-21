/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#ifndef JM_DIAGRAM_H
#define JM_DIAGRAM_H

#include <string>
#include <vector>

/* A pattern as the throws of one period, for ladder and causal diagrams.
 * Times are in beats of one juggler (each hand throws every 2 beats), counted
 * on the engine's own clock, so the throw at time t is made when
 * getDiagramTime() reaches t (modulo the period). */
struct DiagramThrow {
  int juggler;
  int hand;          // 0 is the juggler's right hand, 1 the left
  float time;
  float catchTime;   // when the receiving hand catches it (time + the throw's beats)
  int toJuggler;
  int toHand;
  std::string label; // the throw as written: "5", "4x", "a", "3p", "4B"
  int bounces = 0;   // times it bounces on the floor
  int bounceStyle = 0;  // BOUNCE_LIFT etc. (jugglesaver.h)
};

struct Diagram {
  int jugglers = 1;
  float period = 0;              // beats; whole hand cycles, so the throws repeat as listed
  std::vector<bool> sync;        // per juggler: its hands throw at the same moments
  std::vector<DiagramThrow> throws;  // by time, then juggler, then hand
};

/* An object as it is juggled now: the throw it is on, on the diagram's clock
 * (times relative to the start of the current period, so they can be negative
 * or past the period), and how the engine draws it. */
struct DiagramObject {
  int index;         // the engine's object number
  int juggler;
  int hand;
  int toJuggler;     // who catches it, and with which hand
  int toHand;
  float time;
  float catchTime;
  unsigned rgb;      // 0xRRGGBB
};

/* JuggleMaster's parsed site: patt[i * stride + k] for k < patts[i] are the
 * throws at beat i (several for multiplex; negative is "x" in a sync pair),
 * pattw beats long; syn for sync sites. Mirror swaps the hands. */
void BuildJMDiagram(const int* patt, int stride, const int* patts, int pattw, int syn, int mirror,
                    Diagram* diagram);

/* A JuggleSaver site in any notation the engine juggles (solo, J<n>:, Prechac,
 * sync passing, solo sync). False if it does not parse. Only in builds with
 * JUGGLESAVER_SUPPORT. */
bool BuildJSDiagram(const char* site, Diagram* diagram);

/* {"jugglers":1,"period":2,"sync":[false],"throws":[{"j":0,"h":1,"t":0,
 *  "c":3,"tj":0,"th":0,"l":"3"},...]}; "{}" for an empty diagram. */
std::string DiagramToJson(const Diagram& diagram);

#ifdef JUGGLESAVER_H
void ApplyBounceLabels(const PATTERN_INFO& pattern, Diagram& diagram);
/* JuggleSaver's objects at Time (in slots, as the engine keeps it) for a
 * diagram of the given period; returns how many. */
int JSDiagramObjects(const PATTERN_INFO* pattern, float time, float period, DiagramObject* objects, int max);
#endif

/* [{"j":0,"h":1,"t":-1,"c":2,"rgb":16711680},...] */
std::string DiagramObjectsToJson(const DiagramObject* objects, int count);

/* A pattern as a sheet to read and print, from its diagram:
 * {"jugglers":2,"objects":7,"period":3,"rows":[{"start":[2,2],"first":1,
 *   "beats":[[[{"v":"4.5","p":1,"to":"","m":"X","w":"double"}]],...]},...]}
 * One row per juggler. "start" is the objects in the left and right hand before the first throw,
 * "first" which hands make the pattern's first throw (1 right, 2 left, 3 both, 0 neither).
 * "beats" covers "period" beats: each beat is a list of hands (two for a juggler whose hands throw
 * together, as sync pairs are written: right first solo, left first in passing bars), each hand a list
 * of throws (several for a multiplex, none for a 0). A throw is its beats in the air ("v", "x" on a self that changes hands against its parity), whether it is
 * a pass ("p"), the catcher's letter when more than two juggle ("to"), "X" for a pass to the
 * partner's same hand or "||" to the other hand ("m"), and the passers' name for it ("w", passing
 * only, empty when it has none). "{}" for an empty diagram. */
std::string PatternSheetToJson(const Diagram& diagram);

/* The pattern's throws as text, the same for two diagrams that juggle the same pattern whatever the
 * notation, start beat, time unit, juggler numbering or left/right mirroring: J2:975 and
 * 3.5p 4.5p 2.5p give the same key. "" for an empty diagram. */
std::string DiagramKey(const Diagram& diagram);

#endif
