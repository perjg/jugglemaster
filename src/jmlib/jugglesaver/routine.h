/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#ifndef JS_ROUTINE_H
#define JS_ROUTINE_H

#include <string>
#include <utility>
#include <vector>

/* A routine: patterns juggled in turn, each a number of times, round and round.
 *
 *   3 x4 > 441 x2 > 3 {Mills Mess} x6
 *   5c*2 x8 > 5c*0 x8 > 5c*4 x4
 *   <3p 3|3p 3> x4 > <3p 3 3 3|3p 3 3 3> x2
 *   (3^10)(531^2)
 *
 * Segments are separated by '>' outside a pattern's own brackets and positions.  A segment is a
 * site in any JuggleSaver notation, then an optional style in braces and a count " x<n>" (without
 * one it is juggled once, as written: a transition of one's own, "3 x4 > 4 > 441 x3").  As in
 * Juggling Lab a group "(<site>^<n>)" is that site n times.  Where a segment does not follow on
 * from the one before, the shortest throws that get there are put in (any start of the segment
 * will do, so "441" may start "144"); the last segment leads back into the first.
 *
 * None of '>' between patterns, braces or " x<n>" at the end of a segment is part of any other
 * notation, so a routine is never read as a pattern and a pattern never as a routine.
 *
 * Solo patterns and passing patterns written in bars ("<…|…>", or Prechac with every juggler
 * throwing together) find their transitions; solo sync patterns must follow on as written.  A
 * style is for solo routines. */

/* What part of the routine's text the beats [Beat, Beat + Beats) of the expanded site juggle: a
 * segment, or for a transition the '>' before the segment it leads into (empty where there is
 * none) */
struct RoutinePart
{
    int Beat;
    int Beats;
    int TextStart;
    int TextStop;
    bool Transition;
    int Phase;  /* a segment's first beat in its own cycle */
    /* A segment's throws in the routine's text, [juggler][beat of its cycle]; none for a transition
     * or a segment written in shorthand */
    std::vector<std::vector<std::pair<int, int>>> Throws;
};

struct Routine
{
    std::string Site;                 /* the expanded site, in the segments' own notation */
    int Beats = 0;                    /* its length in beats */
    int Jugglers = 1;
    std::vector<RoutinePart> Parts;
    std::vector<signed char> Style;   /* a JuggleMaster style row a beat when a segment has a style */
    std::string Error;
    /* ExpandChange: the beat from which only the new pattern's throws are in the air, and that
     * pattern's beat there; its period */
    int Settled = -1;
    int SettledBeat = 0;
    int SettledPeriod = 1;
    /* ExpandChange: the beat from which the new pattern's throws are juggled */
    int Started = -1;
};

/* Where juggler J's throw on beat Beat of the routine is in its text, when Beat is in Part and
 * Part has its throws */
bool PartThrow(const RoutinePart& Part, int Beat, int J, int* pStart, int* pStop);

/* Whether Text is written as a routine (it may still not be a valid one) */
bool IsRoutine(const char* Text);

/* Expands a routine; false with pOut->Error saying why when it is not one */
bool ExpandRoutine(const char* Text, Routine* pOut);

/* The styles routines may name, as JuggleMaster rows (see SetJugglingStyle) */
void SetRoutineStyle(const char* Name, const signed char* Data, int Rows);

/* For juggling into a new pattern while one plays: From juggled up to its beat FromBeat, then the
 * throws into To, and To.  The routine starts an even number of From's cycles before FromBeat
 * (so it starts with the right hand when FromBeat is even), long enough for everything in the air
 * at FromBeat to be From's throws, and keeps the hands: To's beats fall on the hands they do when
 * To is juggled on its own.  Both solo or both passing in bars, with the same jugglers and
 * objects. */
bool ExpandChange(const char* From, int FromBeat, const char* To, Routine* pOut);

/* The style rows of a change's beats, a row a beat: on its first part (the old pattern) From's
 * rows from FromShift beats on, on the new pattern's parts To's from ToShift beats on (no rows: as
 * without a style), and where JuggleSaver puts the throws in the transitions between; false when
 * the change has several jugglers */
bool ChangeStyle(const Routine& Change, const std::vector<signed char>& From, int FromShift,
    const std::vector<signed char>& To, int ToShift, std::vector<signed char>* pRows);

#endif
