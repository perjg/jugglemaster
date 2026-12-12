/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#ifndef JM_PASSING_GRID_H
#define JM_PASSING_GRID_H

#include <functional>
#include <string>
#include <vector>

#include "passing_check.h"

/* The passing editor's edits to a passing pattern's text, from its grid
 * (passing_check.h). An edit rewrites only the throws it changes, so object
 * letters, spins, hand letters, spacing and a formation stay as written. */

enum { PASSING_MAX_JUGGLERS = 8, PASSING_MAX_VALUE = 35 };

/* A throw as the editor sets it: its value, the receiving juggler, "x" */
struct PassingThrowChange {
  int value;
  int to;
  bool cross;
};

/* Checks a site as the editor does: the grid's checks, and a pattern they
 * pass but no engine juggles has the one problem "engine" */
typedef std::function<PassingCheck(const std::string& site)> PassingChecker;

/* Whether the grid edits juggler j's beat k itself: a single throw (or a 0)
 * in a row that is not sync */
bool PassingIsEditable(const PassingCheck& grid, const std::string& site, int j, int k);
/* The site with juggler j's beat k thrown as given; a 0 neither passes nor
 * crosses. In a "J<n>:" site the value alone says who catches, and a throw
 * the jugglers share in turn becomes theirs alone. The site unchanged for a
 * value outside 0 to PASSING_MAX_VALUE or a receiver who is not there. */
std::string PassingSetThrow(const std::string& site, const PassingCheck& grid, int j, int k,
                            const PassingThrowChange& change);
/* A copy of column k after it, in every row but sync ones */
std::string PassingInsertBeat(const std::string& site, const PassingCheck& grid, int k);
/* Column k taken out of every row that has more than one beat */
std::string PassingRemoveBeat(const std::string& site, const PassingCheck& grid, int k);
/* Whether jugglers can be added and removed: the passes of sync rows are not
 * rewritten, and in a "J<n>:" site every value would change */
bool PassingCanChangeJugglers(const PassingCheck& grid);
/* Another juggler throwing 3s, as many beats as the first: every pass names
 * its juggler, since "p" alone passes to the next one */
std::string PassingAddJuggler(const std::string& site, const PassingCheck& grid);
/* Juggler j left out: passes to them become self throws, and the others are
 * numbered again */
std::string PassingRemoveJuggler(const std::string& site, const PassingCheck& grid, int j);
/* In a "J<n>:" site, the value nearest the given one that juggler j throws
 * to juggler `to` */
int PassingValueTo(const PassingCheck& grid, int j, int value, int to);
/* A throw as the grid writes it: "6p", "4xp3", "3" */
std::string PassingThrowLabel(const PassingCheck& grid, int j, const PassingThrowChange& change);

struct PassingFixChange {
  int j, k;
  std::string text;
};
struct PassingFix {
  std::string site;
  std::vector<PassingFixChange> changes;
};
/* Up to max patterns one or two throw changes away that the checks pass,
 * those changing the throws the problems are about and changing least first;
 * stops after budgetMs */
std::vector<PassingFix> PassingSuggestFixes(const std::string& site, const PassingCheck& grid,
                                            const PassingChecker& check, int max, double budgetMs);
/* The pass at juggler j's beat k made straight (to the partner's hand
 * opposite the thrower's) or diagonal by the smallest change that lands it in
 * a hand that catches then (its "x", or its value a beat longer or shorter),
 * one that keeps the pattern working if there is one; "" when none does */
std::string PassingMakePassType(const std::string& site, const PassingCheck& grid, const PassingChecker& check,
                                int j, int k, bool diagonal);

#endif
