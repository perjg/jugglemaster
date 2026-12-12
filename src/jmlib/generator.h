/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#ifndef JM_GENERATOR_H
#define JM_GENERATOR_H

#include <functional>
#include <string>

/* Every pattern for a number of objects, a longest period and a highest throw,
 * found as the cycles of the juggling states: what lands when, in each hand.
 *
 *   async    one hand throws a beat: "744", "[43]14"
 *   sync     both hands throw together, even throws, "x" to the other hand: "(4,2x)(2x,4)", "([44],0)"
 *   passing  two jugglers throw together, "p" to the other juggler: "<3p 3|3p 3>", "<[3p/3] 3|3 3>"
 *
 * Each pattern comes once, in the rotation that starts with its highest beat;
 * the same pattern mirrored, or with the jugglers swapped, may come twice. */

#define GEN_ASYNC 0
#define GEN_SYNC 1
#define GEN_PASSING 2

#define GEN_BOUNCE_NONE 0
#define GEN_BOUNCE_LIFT 1
#define GEN_BOUNCE_FORCE 2

#define GEN_GROUND 1  /* only patterns that pass through the ground state */
#define GEN_PRIME 2   /* only patterns that pass through no state twice */
#define GEN_NO0 4     /* no empty hands */
#define GEN_NO2 8     /* no holds: 2s that stay in the hand */

#define GEN_MAX_PERIOD 24
#define GEN_MAX_THROW 35

struct GenOptions {
  int kind = GEN_ASYNC;
  int objects = 3;
  int maxPeriod = 5;
  int maxThrow = 7;
  int multiplex = 1;          // the most objects one hand throws at once: 1 or 2
  int bounce = GEN_BOUNCE_NONE;  // throws of 3 and up bounce; not with multiplex
  int flags = GEN_PRIME;
  double budgetMs = 0;        // 0: no limit
  bool sequences = false;     // every throw sequence of exactly maxPeriod beats, each rotation and repeat
                              // counted (for testing against the counting formulas)
};

struct GenPattern {
  std::string site;
  int period;
  bool ground;  // passes through the ground state
};

/* Calls accept for each pattern, shorter periods first and highest throws first
 * within a period, until it returns false. False when the time ran out. */
bool Generate(const GenOptions& options, const std::function<bool(const GenPattern&)>& accept);

#endif
