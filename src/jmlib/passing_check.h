/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#ifndef JM_PASSING_CHECK_H
#define JM_PASSING_CHECK_H

#include <string>
#include <vector>

/* A passing pattern in the bars notation ("<3p 3 3|3p 3 3>", js_passing.h) as a
 * grid of throws, and what keeps it from being juggled: where each throw
 * lands, and each hand and beat that catches more or fewer objects than it
 * throws.
 *
 * Every juggler throws on every beat, the hands taking turns from the hand the
 * row starts with; a sync row ("(4x,4xp)") throws with both hands on even
 * beats, its right hand's throw first.  A throw of v beats from hand h lands v
 * beats later in hand h ^ v ^ x, the receiver's for a pass.
 *
 * A "J<n>:" site ("J2:966", four-handed siteswap for n = 2) is one sequence of
 * throws the jugglers take turns throwing, a slot apart: slot s is juggler
 * s % n's, and juggler j's beats are slots j, j + n, ... with the hands taking
 * turns from the right.  Its grid has the site's throws as written, one per
 * juggler's beat, as many beats as the site takes to come round to the first
 * juggler again; a throw of v slots goes to juggler (j + v) % n.  Its values
 * are slots, not beats. */

struct PassingCheckThrow {
  int value;    // beats in the air
  int to;       // the receiving juggler
  int cross;    // "x"
  // where it lands on its first time round: the receiver's hand, and the receiver's beat then (an index into
  // its row's beats, -1 between beats); caught unless that hand does not throw on that beat
  int landHand = -1;
  int landBeat = -1;
  bool caught = false;
};

struct PassingCheckBeat {
  int start, stop;  // the throw (or multiplex, or sync pair) in the text
  int hand;         // 0 right, 1 left, on the beat's first time round
  std::vector<PassingCheckThrow> throws;  // several for a multiplex, none for a 0
};

struct PassingCheckRow {
  int start, stop;  // the bar in the text
  bool sync;
  std::vector<PassingCheckBeat> beats;
};

/* kind:
 *   collide  more objects land in the hand on the beat than it throws
 *   empty    the hand throws more objects than land in it
 *   offbeat  the throw lands in a hand that does not throw on that beat
 *   self     "pN" names the thrower
 *   high     the self throw is too long for the engine
 *   bounce   a bounce must have at least three beats
 *   short    a pass of 1 beat, which neither engine juggles
 *   zero     a 0 with "p" or "x": an empty hand throws nothing
 *   hands    a row's "R"/"L" do not have the hands take turns
 *   engine   the checks find nothing, but the engine does not juggle it */
struct PassingProblem {
  std::string kind;
  int juggler = -1;
  int hand = -1;
  int beat = -1;
  // the throws concerned, as {juggler, beat, member}: those landing for collide, the throw for the others
  std::vector<std::vector<int> > throws;
};

struct PassingCheck {
  bool bars = false;     // written in the bars notation
  bool interleaved = false; // a "J<n>:" site
  bool readable = false; // and its throws make sense (jugglers named, whole beats)
  int jugglers = 0;
  int period = 0;        // beats until every row and hand starts over
  double objects = 0;
  std::vector<PassingCheckRow> rows;
  std::vector<PassingProblem> problems;
};

/* Fills out; false when the site is not in the bars notation or a "J<n>:" site,
 * or cannot be read.  Only in builds with JUGGLESAVER_SUPPORT. */
bool CheckPassing(const char* site, PassingCheck* out);

/* {"bars":1,"jn":0,"readable":1,"jugglers":2,"period":6,"objects":6,"rows":[{"start":1,"stop":8,"sync":0,
 *  "beats":[{"start":1,"stop":3,"hand":0,"throws":[{"v":3,"to":1,"x":0,"lh":0,"lb":0,"c":1}]},...]},...],
 *  "problems":[{"kind":"collide","j":1,"h":0,"b":0,"throws":[[0,0,0],[1,1,0]]}]} */
std::string PassingCheckToJson(const PassingCheck& check);

#endif
