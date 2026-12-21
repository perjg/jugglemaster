/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#include "js_passing.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Largest slot value the J<n>: site can spell (0-9, A-Z) */
#define MAX_SLOT_VALUE 35

typedef struct
{
    double Value;
    int Cross;
    int Pass;
    int Target;   /* 1-based juggler after 'p', 0 for the next one */
    char Suffix[PASSING_MAX_SUFFIX];
    int BadSuffix;  /* the suffix is not one throw's: the pattern is wrong */
} RAW_THROW;

typedef struct
{
    RAW_THROW Throw[JS_MAX_MULTIPLEX];
    int Members;
    int Hand;     /* a hands specifier before it: 0 right, 1 left, -1 none */
    int Start;
    int Stop;
} RAW_TOKEN;

static int IsDigit(char c) { return c >= '0' && c <= '9'; }

static int IsObject(char c) { return c == 'b' || c == 'c' || c == 'r' || c == 'd'; }

static int IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

static int IsDelimiter(char c) { return c == '\0' || IsSpace(c) || c == '|' || c == '>'; }

static int IsHand(const char* p, int Letters);

/* InGroup: a multiplex with its throws separated by '/', or in a sync pair
 * written without one ("[44x]"), each throw then a single digit or letter */
#define GROUP_SLASHED 1
#define GROUP_COMPACT 2

/* Whether p is the '/' between a multiplex's throws, not a snatch "/(1,0)" */
static int IsSeparator(const char* p)
{
    if (*p != '/')
        return 0;
    for (p++; IsSpace(*p); p++)
        ;
    return *p != '(';
}

/* Whether a throw's suffix ends at p: at a delimiter, inside a multiplex at
 * its ']' or the '/' between throws ("/(" is a snatch), or in a sync pair at
 * its ',' or ')' only ("(4xc @(1,0),4c)") */
static int SuffixEnds(const char* p, int InGroup, int Letters, int InPair)
{
    if (!InPair && IsHand(p, Letters))
        return 1;  /* the next throw's hand: "4xpL3" */
    if (InGroup == GROUP_COMPACT)
        return *p == '\0' || *p == ']';
    if (InGroup)
        return *p == '\0' || *p == ']' || IsSeparator(p);
    if (InPair)
        return *p == '\0' || *p == ',' || *p == ')';
    return IsDelimiter(*p) && !(*p == '>' && p[1] == '(');
}

/* Whether a suffix is an object letter, positions, a snatch or spins for
 * exactly one throw: on a lone 5 it reads as a site of one throw, with the
 * object letter the generated site gives it when it has none */
static int IsSuffix(const char* s)
{
    char Site[PASSING_MAX_SUFFIX + 3];

    const char* t = s;
    int Letter;

    while (*t == ' ')
        t++;
    t += *t == '~';
    Letter = IsObject(*t);
    t += Letter;
    if (Letter && *t == '!') t++;
    while (*t == ' ')
        t++;
    if (*t != '\0' && *t != '@' && *t != '/' && *t != '*' && *t != '^' && *t != '~')
        return 0;
    snprintf(Site, sizeof(Site), Letter ? "5%s" : "5d%s", s);
    return IsOneThrow(Site);
}

/* A bounce at p ("B", "BBF", or "^B…"), written to Bounce as a generated
 * J<n>: site spells it ("^BBF"): the characters it takes, 0 for none */
static size_t ReadBounceText(const char* p, char* Bounce, size_t Size)
{
    int Bounces, Style;
    int n = ReadBounce(p, &Bounces, &Style);
    if (n == 0 || (size_t) n + 2 > Size)
        return 0;
    Bounce[0] = '^';
    memcpy(Bounce + 1, p + (*p == '^'), (size_t) n - (*p == '^'));
    Bounce[n + 1 - (*p == '^')] = '\0';
    return (size_t) n;
}

/* A throw's suffix with its bounce placed after the object letter, where
 * ParseThrow reads it in a J<n>: site: "c" and "^BF" make "c^BF" */
static int PlaceBounce(char* Suffix, const char* Bounce)
{
    size_t Len = strlen(Suffix), b = strlen(Bounce);
    size_t At = 0;
    if (b == 0)
        return 1;
    if (Len + b >= PASSING_MAX_SUFFIX)
        return 0;
    while (At < Len && Suffix[At] == ' ')
        At++;
    At += IsObject(Suffix[At]);
    memmove(Suffix + At + b, Suffix + At, Len - At + 1);
    memcpy(Suffix + At, Bounce, b);
    return 1;
}

/* Whether p starts the next throw of a compact multiplex, after the suffix
 * Suffix[0, n) of the one before: a letter does, a digit unless it goes on
 * spins ("*2") */
static int StartsThrow(const char* p, const char* Suffix, size_t n, int Letters)
{
    char Last = n > 0 ? Suffix[n - 1] : '\0';
    if (Letters && *p >= 'A' && *p <= 'Z')
        return 1;
    if (!IsDigit(*p))
        return 0;
    return n == 0 || IsObject(Last) || IsSpace(Last) || Last == ')' || Last == '!';
}

/* Reads "<int>[.<digits>][x][p[<int>]][suffix]", where the suffix is Juggle Saver
 * throw syntax starting with an object letter or '@', '/' or '*'.  With
 * Letters, a single 'A'-'Z' may stand for the whole number 10-35.  In a
 * compact multiplex the value and the juggler after 'p' are one character. */
static int ReadOne(const char** pp, RAW_THROW* pThrow, int Letters, int InGroup, int InPair)
{
    const char* p = *pp;
    const char* begin = p;
    double Scale = 1.0;
    int Compact = InGroup == GROUP_COMPACT;

    if (Letters && *p >= 'A' && *p <= 'Z')
        pThrow->Value = *p++ - 'A' + 10;
    else if (!IsDigit(*p))
        return 0;
    else
    {
        pThrow->Value = 0.0;
        while (IsDigit(*p) && pThrow->Value < 1000.0 && !(Compact && p > begin))
            pThrow->Value = pThrow->Value * 10.0 + (*p++ - '0');
    }
    if (*p == '.' && (!IsDigit(*begin) || Compact))
        return 0;
    if (*p == '.')
    {
        p++;
        if (!IsDigit(*p))
            return 0;
        while (IsDigit(*p))
        {
            Scale /= 10.0;
            pThrow->Value += Scale * (*p++ - '0');
        }
    }
    if (IsDigit(*p) && !Compact)
        return 0;  /* too long to be a throw */

    pThrow->Cross = 0;
    if (*p == 'x')
    {
        pThrow->Cross = 1;
        p++;
    }
    pThrow->Pass = 0;
    pThrow->Target = 0;
    if (*p == 'p')
    {
        pThrow->Pass = 1;
        p++;
        while (IsDigit(*p) && pThrow->Target <= JS_MAX_JUGGLERS && !(Compact && pThrow->Target > 0))
            pThrow->Target = pThrow->Target * 10 + *p++ - '0';
        if (IsDigit(*p) && !Compact)
            return 0;
    }

    /* a bounce comes first, so its style letters are not read as a hand: "4pBL 3" */
    char Bounce[PASSING_MAX_SUFFIX] = "";
    if (!InGroup && (*p == 'B' || *p == '^'))
    {
        size_t b = ReadBounceText(p, Bounce, sizeof(Bounce));
        if (b == 0)
            return 0;
        p += b;
    }

    if (!SuffixEnds(p, InGroup, Letters, InPair) && !IsObject(*p) && *p != '@' && *p != '/' && *p != '*' && *p != '~' &&
        !((InPair || Compact) && IsSpace(*p)) && !(Compact && StartsThrow(p, p, 0, Letters)))
        return 0;
    {
        size_t n = 0, Kept, Lead = 0, i;
        int Depth = 0;
        /* inside positions only the end of the text ends it: "@(\t1,0)" */
        while (p[n] != '\0' && (Depth > 0 || (!SuffixEnds(p + n, InGroup, Letters, InPair) &&
                                               !(Compact && StartsThrow(p + n, p, n, Letters)))))
        {
            Depth += p[n] == '(' ? 1 : p[n] == ')' && Depth > 0 ? -1 : 0;
            n++;
        }
        for (Kept = n; Kept > 0 && IsSpace(p[Kept - 1]); Kept--)
            ;  /* before the '/' of a multiplex: "[3*1 /3]" */
        while (Lead < Kept && IsSpace(p[Lead]))
            Lead++;  /* "(4x c,4xp c)" */
        if (Kept - Lead >= PASSING_MAX_SUFFIX)
            return 0;
        for (i = Lead; i < Kept; i++)
            pThrow->Suffix[i - Lead] = IsSpace(p[i]) ? ' ' : p[i];
        pThrow->Suffix[Kept - Lead] = '\0';
        pThrow->BadSuffix = !PlaceBounce(pThrow->Suffix, Bounce) || !IsSuffix(pThrow->Suffix);
        p += n;
    }
    *pp = p;
    return 1;
}

/* Whether p starts a hands specifier, "R" or "L" before a throw or on its own;
 * without Letters ("A"-"Z" throws) there are none */
static int IsHand(const char* p, int Letters)
{
    char n;
    if (!Letters || (*p != 'R' && *p != 'L'))
        return 0;
    n = p[1];
    return IsDelimiter(n) || IsDigit(n) || n == '[' || (n >= 'A' && n <= 'Z');
}

/* Whether the multiplex starting at p ("[") has no '/' between its throws */
static int IsCompact(const char* p)
{
    int Depth = 0;
    for (p++; *p != '\0' && (*p != ']' || Depth > 0); p++)
    {
        Depth += *p == '(' ? 1 : *p == ')' && Depth > 0 ? -1 : 0;
        if (Depth == 0 && IsSeparator(p))
            return 0;
    }
    return 1;
}

/* Reads a throw, or a multiplex "[3p/3]", ending at a space, '|', '>' or the
 * end, after any hands specifier ("R3", "L [3p/3]", "R L 3": the last counts);
 * in a sync pair, without one, ending at its ',' or ')', where a multiplex may
 * also be compact ("[44x]") */
static int ReadThrow(const char* Text, int* pPos, RAW_TOKEN* pToken, int Letters, int InPair)
{
    const char* p = Text + *pPos;
    const char* begin;
    int Group;

    pToken->Hand = -1;
    while (!InPair && IsHand(p, Letters))
    {
        pToken->Hand = *p++ == 'L';
        while (IsSpace(*p))
            p++;
    }
    begin = p;
    pToken->Members = 0;
    if (*p == '[')
    {
        Group = InPair && IsCompact(p) ? GROUP_COMPACT : GROUP_SLASHED;
        p++;
        for (;;)
        {
            while ((InPair || Group == GROUP_COMPACT) && IsSpace(*p))
                p++;  /* "([4xp/ 2],2x)" */
            if (pToken->Members == JS_MAX_MULTIPLEX ||
                !ReadOne(&p, &pToken->Throw[pToken->Members], Letters, Group, InPair) ||
                pToken->Throw[pToken->Members].Value == 0.0)
                return 0;
            pToken->Members++;
            if (*p == ']')
                break;
            if (Group == GROUP_SLASHED && *p++ != '/')
                return 0;
        }
        p++;
        while (InPair && IsSpace(*p))
            p++;
        if (!SuffixEnds(p, 0, Letters, InPair))
            return 0;
    }
    else
    {
        if (!ReadOne(&p, &pToken->Throw[0], Letters, 0, InPair))
            return 0;
        pToken->Members = 1;
    }

    pToken->Start = (int) (begin - Text);
    pToken->Stop = (int) (p - Text);
    *pPos = (int) (p - Text);
    return 1;
}

/* Whether a throw read has a suffix that is not one throw's */
static int AnyBadSuffix(const RAW_TOKEN* pRaw, int Count)
{
    int i, m;
    for (i = 0; i < Count; i++)
    {
        for (m = 0; m < pRaw[i].Members; m++)
        {
            if (pRaw[i].Throw[m].BadSuffix)
                return 1;
        }
    }
    return 0;
}

/* Reads space-separated throws until '|', '>' or the end */
static int ReadThrows(const char* Text, int* pPos, RAW_TOKEN* pRaw, int* pCount, int Letters)
{
    *pCount = 0;
    for (;;)
    {
        while (IsSpace(Text[*pPos]))
            (*pPos)++;
        if (Text[*pPos] == '\0' || Text[*pPos] == '|' || Text[*pPos] == '>')
            return *pCount > 0;
        if (*pCount == PASSING_MAX_TOKENS || !ReadThrow(Text, pPos, &pRaw[*pCount], Letters, 0))
            return 0;
        (*pCount)++;
    }
}

/* Reads "(a,b)" sync pairs until '|', '>' or the end.  As in Juggling Lab a is
 * the left hand's throw; the right hand's goes first, on the even beat. */
static int ReadPairs(const char* Text, int* pPos, RAW_TOKEN* pRaw, int* pCount)
{
    *pCount = 0;
    for (;;)
    {
        int Begin, Hand;
        while (IsSpace(Text[*pPos]))
            (*pPos)++;
        if (Text[*pPos] == '\0' || Text[*pPos] == '|' || Text[*pPos] == '>')
            return *pCount > 0;
        if (Text[*pPos] != '(' || *pCount + 2 > PASSING_MAX_TOKENS)
            return 0;
        Begin = (*pPos)++;
        for (Hand = 1; Hand >= 0; Hand--)
        {
            while (IsSpace(Text[*pPos]))
                (*pPos)++;
            if (!ReadThrow(Text, pPos, &pRaw[*pCount + Hand], 1, 1))
                return 0;
            while (IsSpace(Text[*pPos]))
                (*pPos)++;
            if (Text[*pPos] != (Hand ? ',' : ')'))
                return 0;
            (*pPos)++;
        }
        pRaw[*pCount].Start = pRaw[*pCount + 1].Start = Begin;
        pRaw[*pCount].Stop = pRaw[*pCount + 1].Stop = *pPos;
        *pCount += 2;
    }
}

static int WholeSlots(double Value, int Jugglers, int* pSlots)
{
    double Slots = Value * Jugglers;
    int Rounded = (int) floor(Slots + 0.5);
    /* allow the two-decimal thirds and sixths people write (3.33p, 3.67p) */
    if (fabs(Slots - Rounded) > 0.05)
        return 0;
    *pSlots = Rounded;
    return 1;
}

/* Converts raw throws to tokens of a row; 0 if a value is not a whole number
 * of slots or a pass names a juggler that is not there */
static int FillRow(PASSING_ROW* pRow, const RAW_TOKEN* pRaw, int Count, int Jugglers, int Base)
{
    int i, m;
    pRow->Count = Count;
    for (i = 0; i < Count; i++)
    {
        PASSING_TOKEN* t = &pRow->Tokens[i];
        t->Members = pRaw[i].Members;
        for (m = 0; m < t->Members; m++)
        {
            const RAW_THROW* r = &pRaw[i].Throw[m];
            PASSING_THROW* pThrow = &t->Throw[m];
            if (!WholeSlots(r->Value, Jugglers, &pThrow->Slots) || r->Target > Jugglers)
                return 0;
            pThrow->To = r->Pass ? (r->Target > 0 ? r->Target - 1 : PASSING_NEXT) : PASSING_SELF;
            pThrow->Cross = r->Cross;
            strcpy(pThrow->Suffix, r->Suffix);
        }
        t->Hand = pRaw[i].Hand;
        t->Start = pRaw[i].Start - Base;
        t->Stop = pRaw[i].Stop - Base;
    }
    return 1;
}

static int ReadPrefix(const char* Site, const char** pText)
{
    const char* p = Site + 1;
    int n = 0;

    *pText = Site;
    if (Site[0] != 'J' || !IsDigit(Site[1]))
        return 0;
    while (IsDigit(*p) && n <= JS_MAX_JUGGLERS)
        n = n * 10 + *p++ - '0';
    if (*p != ':')
        return 0;
    *pText = p + 1;
    return n;
}

static int AllWholeSlots(const RAW_TOKEN* pRaw, int Count, int Jugglers)
{
    int i, m, Slots;
    for (i = 0; i < Count; i++)
    {
        for (m = 0; m < pRaw[i].Members; m++)
        {
            if (!WholeSlots(pRaw[i].Throw[m].Value, Jugglers, &Slots))
                return 0;
        }
    }
    return 1;
}

static int ParsePrechacThrows(const char* Site, PASSING_PATTERN* pPattern, RAW_TOKEN* Raw);

static int ParsePrechac(const char* Site, PASSING_PATTERN* pPattern)
{
    RAW_TOKEN* Raw = (RAW_TOKEN*) malloc(sizeof(RAW_TOKEN) * PASSING_MAX_TOKENS);
    int Result = ParsePrechacThrows(Site, pPattern, Raw);
    free(Raw);
    return Result;
}

static int ParsePrechacThrows(const char* Site, PASSING_PATTERN* pPattern, RAW_TOKEN* Raw)
{
    const char* Text;
    int Jugglers = ReadPrefix(Site, &Text);
    int Count, Pos = 0, HasPrechac = 0, i, j, m;
    int Base = (int) (Text - Site);

    if (!ReadThrows(Text, &Pos, Raw, &Count, 0) || Text[Pos] != '\0')
        return 0;
    for (i = 0; i < Count; i++)
    {
        for (m = 0; m < Raw[i].Members; m++)
        {
            if (Raw[i].Throw[m].Pass || Raw[i].Throw[m].Value != floor(Raw[i].Throw[m].Value))
                HasPrechac = 1;
        }
    }
    if (!HasPrechac)
        return 0;
    /* hands are not part of the notation, so "x" is left to the solo
     * sites ("2x 3p 3 3 7") */
    for (i = 0; i < Count; i++)
    {
        for (m = 0; m < Raw[i].Members; m++)
        {
            if (Raw[i].Throw[m].Cross)
                return 0;
        }
    }

    pPattern->Notation = PASSING_PRECHAC;
    if (AnyBadSuffix(Raw, Count))
    {
        pPattern->Jugglers = 0;  /* Prechac, but wrong */
        return 1;
    }
    pPattern->Formation = FORMATION_AUTO;
    pPattern->Feeder = -1;
    if (Jugglers == 0)
    {
        /* the fewest jugglers that make every throw a whole number of slots */
        for (j = 2; j <= JS_MAX_JUGGLERS && Jugglers == 0; j++)
        {
            if (AllWholeSlots(Raw, Count, j))
                Jugglers = j;
        }
    }
    pPattern->Jugglers = 0;
    if (Jugglers < 2 || Jugglers > JS_MAX_JUGGLERS)
        return 1;

    for (j = 0; j < Jugglers; j++)
    {
        PASSING_ROW* pRow = &pPattern->Rows[j];
        if (!FillRow(pRow, Raw, Count, Jugglers, 0))
            return 1;
        pRow->Sync = 0;
        pRow->TextStart = Base;
        pRow->TextStop = Base + (int) strlen(Text);
        pPattern->Offset[j] = j * Count;
    }
    pPattern->Jugglers = Jugglers;
    return 1;
}

/* The juggler who passes to each of the others, who only pass back; -1 if none */
static int FindFeeder(const PASSING_PATTERN* pPattern)
{
    int J = pPattern->Jugglers, f, j, k;
    if (J < 3)
        return -1;
    for (f = 0; f < J; f++)
    {
        int Ok = 1, Fed = 0;
        for (j = 0; j < J && Ok; j++)
        {
            const PASSING_ROW* pRow = &pPattern->Rows[j];
            for (k = 0; k < pRow->Count * JS_MAX_MULTIPLEX && Ok; k++)
            {
                const PASSING_TOKEN* t = &pRow->Tokens[k / JS_MAX_MULTIPLEX];
                int To = t->Throw[k % JS_MAX_MULTIPLEX].To;
                if (k % JS_MAX_MULTIPLEX >= t->Members || To == PASSING_SELF)
                    continue;
                if (To == PASSING_NEXT)
                    To = (j + 1) % J;
                Ok = j == f || To == f;
                if (j == f)
                    Fed |= 1 << To;
            }
        }
        if (Ok && Fed == ((1 << J) - 1) - (1 << f))
            return f;
    }
    return -1;
}

static int ReadBars(const char* Site, int Pos, PASSING_PATTERN* pPattern, RAW_TOKEN (*Raw)[PASSING_MAX_TOKENS]);

static int ParseSync(const char* Site, PASSING_PATTERN* pPattern)
{
    RAW_TOKEN (*Raw)[PASSING_MAX_TOKENS];
    int Result, Lead = 0;

    while (IsSpace(Site[Lead]))
        Lead++;  /* pasted text */
    if (Site[Lead] != '<')
        return 0;
    Raw = (RAW_TOKEN (*)[PASSING_MAX_TOKENS]) malloc(sizeof(RAW_TOKEN) * JS_MAX_JUGGLERS * PASSING_MAX_TOKENS);
    Result = ReadBars(Site, Lead + 1, pPattern, Raw);
    free(Raw);
    return Result;
}

/* Fills pPattern from the bars of "<a b|c d>", the first bar starting at Pos */
static int ReadBars(const char* Site, int Pos, PASSING_PATTERN* pPattern, RAW_TOKEN (*Raw)[PASSING_MAX_TOKENS])
{
    int Count[JS_MAX_JUGGLERS];
    int J = 0, i, k;
    pPattern->Notation = PASSING_SYNC;
    pPattern->Formation = FORMATION_AUTO;
    pPattern->Feeder = -1;
    pPattern->Jugglers = 0;

    for (;;)
    {
        PASSING_ROW* pRow = &pPattern->Rows[J];
        if (J == JS_MAX_JUGGLERS)
            return 1;
        while (IsSpace(Site[Pos]))
            Pos++;
        pRow->TextStart = Pos;
        pRow->Sync = Site[Pos] == '(';
        if (!(pRow->Sync ? ReadPairs(Site, &Pos, Raw[J], &Count[J]) : ReadThrows(Site, &Pos, Raw[J], &Count[J], 1)) ||
            AnyBadSuffix(Raw[J], Count[J]))
            return 1;
        for (k = 0; k < Count[J]; k++)
        {
            for (i = 0; i < Raw[J][k].Members; i++)
            {
                if (Raw[J][k].Throw[i].Value != floor(Raw[J][k].Throw[i].Value))
                    return 1;
            }
        }
        pRow->TextStop = Pos;
        while (pRow->TextStop > pRow->TextStart && IsSpace(Site[pRow->TextStop - 1]))
            pRow->TextStop--;
        J++;
        if (Site[Pos] == '|')
        {
            Pos++;
            continue;
        }
        if (Site[Pos] == '>')
        {
            for (Pos++; IsSpace(Site[Pos]); Pos++)
                ;
            if (Site[Pos] == '\0')
                break;
        }
        return 1;
    }
    if (J < 2)
        return 1;

    for (i = 0; i < J; i++)
    {
        if (!FillRow(&pPattern->Rows[i], Raw[i], Count[i], J, pPattern->Rows[i].TextStart))
            return 1;
        pPattern->Offset[i] = 0;
    }
    pPattern->Jugglers = J;
    pPattern->Feeder = FindFeeder(pPattern);
    if (pPattern->Feeder >= 0)
        pPattern->Formation = FORMATION_FEED;
    return 1;
}

/* One throw of a solo sync pair: "<even>[x][obj][x][suffix]", the suffix ending
 * at the ',' or ')' of the pair, or inside a multiplex at its ']', the '/'
 * before the next throw, or the next throw's digits */
static int ReadSyncThrow(const char** pp, PASSING_THROW* t, int InGroup)
{
    const char* p = *pp;
    int Value = 0;
    size_t n = 0;
    int Depth = 0;

    if (!IsDigit(*p))
        return 0;
    /* inside a multiplex each digit is a throw, as in JuggleMaster: "[46]" */
    while (IsDigit(*p) && Value <= MAX_SLOT_VALUE)
    {
        Value = Value * 10 + *p++ - '0';
        if (InGroup)
            break;
    }
    if (IsDigit(*p) && !InGroup)
        return 0;
    /* "x" before or after the object letter, then any other throw syntax; a
     * bounce goes before the object letter ("4xB", "4Bx", "4Bc") */
    char Bounce[PASSING_MAX_SUFFIX] = "";
    t->Cross = 0;
    if (*p == 'x')
    {
        t->Cross = 1;
        p++;
    }
    if (!InGroup && (*p == 'B' || *p == '^'))
    {
        size_t b = ReadBounceText(p, Bounce, sizeof(Bounce));
        if (b == 0)
            return 0;
        p += b;
    }
    if (IsObject(*p))
        t->Suffix[n++] = *p++;
    if (*p == 'x' && !t->Cross)
    {
        t->Cross = 1;
        p++;
    }
    while (*p != '\0' && (Depth > 0 || (InGroup ?
        *p != ']' && !(*p == '/' && p[1] != '(') &&
            !(IsDigit(*p) && (n == 0 || IsObject(t->Suffix[n - 1]) || t->Suffix[n - 1] == ' ' ||
                              t->Suffix[n - 1] == ')' || t->Suffix[n - 1] == '!')) :
        *p != ',' && *p != ')')))
    {
        if (n + 1 >= PASSING_MAX_SUFFIX)
            return 0;
        Depth += *p == '(' ? 1 : *p == ')' ? -1 : 0;
        t->Suffix[n++] = *p++;
    }
    while (n > 0 && t->Suffix[n - 1] == ' ')
        n--;  /* before the next throw of a multiplex: "[4c 4c]" */
    t->Suffix[n] = '\0';
    if (Value % 2 != 0 || (t->Cross && Value == 0) || (InGroup && Value == 0) || !PlaceBounce(t->Suffix, Bounce) ||
        !IsSuffix(t->Suffix))
        return 0;
    t->Slots = Value;
    t->To = PASSING_SELF;
    *pp = p;
    return 1;
}

/* "(<even>[x][obj],<even>[x][obj])" pairs, with the object letter before or
 * after the x; either hand may be a multiplex, "([4x4],2)" or "([4xc/4c],2c)" */
static int ParseSoloSync(const char* Site, PASSING_PATTERN* pPattern)
{
    PASSING_ROW* pRow = &pPattern->Rows[0];
    const char* p = Site;
    int Count = 0;

    while (*p == ' ')
        p++;
    if (*p != '(')
        return 0;

    pPattern->Notation = PASSING_SOLO_SYNC;
    pPattern->Formation = FORMATION_AUTO;
    pPattern->Feeder = -1;
    pPattern->Jugglers = 0;
    pPattern->Offset[0] = 0;
    pRow->TextStart = 0;
    pRow->TextStop = (int) strlen(Site);
    pRow->Sync = 1;

    while (*p != '\0')
    {
        const char* Begin = p;
        int Hand;
        if (*p != '(' || Count + 2 > PASSING_MAX_TOKENS)
            return 1;
        p++;
        for (Hand = 0; Hand < 2; Hand++)
        {
            PASSING_TOKEN* t = &pRow->Tokens[Count + Hand];
            t->Members = 0;
            t->Hand = -1;
            if (*p == '[')
            {
                p++;
                for (;;)
                {
                    if (t->Members == JS_MAX_MULTIPLEX || !ReadSyncThrow(&p, &t->Throw[t->Members], 1))
                        return 1;
                    t->Members++;
                    if (*p == ']')
                        break;
                    if (*p == '/')
                        p++;
                }
                p++;
            }
            else
            {
                if (!ReadSyncThrow(&p, &t->Throw[0], 0))
                    return 1;
                t->Members = 1;
            }
            if (*p != (Hand == 0 ? ',' : ')'))
                return 1;
            p++;
        }
        pRow->Tokens[Count].Start = pRow->Tokens[Count + 1].Start = (int) (Begin - Site);
        pRow->Tokens[Count].Stop = pRow->Tokens[Count + 1].Stop = (int) (p - Site);
        Count += 2;
        while (*p == ' ')
            p++;
    }
    pRow->Count = Count;
    pPattern->Jugglers = 1;
    return 1;
}

/* The throws of the site a pattern makes, Count[s] of them in slot s */
typedef struct
{
    int Len;
    int* Count;
    int* Slots;                   /* Len * JS_MAX_MULTIPLEX */
    const PASSING_THROW** Throws;  /* the same */
} SITE_THROWS;

static void InitSiteThrows(SITE_THROWS* pSite, int Len)
{
    pSite->Len = Len;
    pSite->Count = (int*) calloc(Len, sizeof(int));
    pSite->Slots = (int*) malloc(sizeof(int) * Len * JS_MAX_MULTIPLEX);
    pSite->Throws = (const PASSING_THROW**) malloc(sizeof(PASSING_THROW*) * Len * JS_MAX_MULTIPLEX);
}

static void FreeSiteThrows(SITE_THROWS* pSite)
{
    free(pSite->Count);
    free(pSite->Slots);
    free(pSite->Throws);
}

static void AddSiteThrow(SITE_THROWS* pSite, int Slot, int Weight, const PASSING_THROW* pThrow)
{
    int i = Slot * JS_MAX_MULTIPLEX + pSite->Count[Slot]++;
    pSite->Slots[i] = Weight;
    pSite->Throws[i] = pThrow;
}

static char* BuildSite(const PASSING_PATTERN* pPattern, PASSING_LAYOUT* pLayout, SITE_THROWS* pOut);

/* Whether every slot of the site the pattern makes catches as many objects as
 * it throws */
static int LandsCleanly(const PASSING_PATTERN* pPattern)
{
    PASSING_LAYOUT Layout;
    SITE_THROWS Site;
    int s, m, Ok = 1;
    int* pCaught;
    char* pSite = BuildSite(pPattern, &Layout, &Site);

    if (pSite == NULL)
        return 0;
    pCaught = (int*) calloc(Site.Len, sizeof(int));
    for (s = 0; s < Site.Len; s++)
    {
        for (m = 0; m < Site.Count[s]; m++)
            pCaught[(s + Site.Slots[s * JS_MAX_MULTIPLEX + m]) % Site.Len]++;
    }
    for (s = 0; s < Site.Len; s++)
        Ok = Ok && pCaught[s] == Site.Count[s];
    free(pCaught);
    FreeSiteThrows(&Site);
    free(pSite);
    return Ok;
}

static int ParseThrows(const char* Site, PASSING_PATTERN* pPattern);

/* The throws only: a formation after them is the engine's (ParsePatternEx) */
int ParsePassing(const char* Site, PASSING_PATTERN* pPattern)
{
    int At = FormationStart(Site), Ok;
    char* pThrows;
    if (Site[At] == '\0')
        return ParseThrows(Site, pPattern);
    pThrows = (char*) malloc(At + 1);
    memcpy(pThrows, Site, At);
    pThrows[At] = '\0';
    Ok = ParseThrows(pThrows, pPattern);
    free(pThrows);
    return Ok;
}

static int ParseThrows(const char* Site, PASSING_PATTERN* pPattern)
{
    int j;
    if (ParseSync(Site, pPattern) || ParseSoloSync(Site, pPattern))
        return 1;
    if (!ParsePrechac(Site, pPattern))
        return 0;

    /* Prechac patterns usually start each juggler a fraction of the period
     * after the previous one ("4.5p 3 3"); whole-beat patterns such as the
     * 4-count "3p 3 3 3" are often written for jugglers throwing together, so
     * try that when the staggered start does not work. */
    if (pPattern->Jugglers > 1 && !LandsCleanly(pPattern))
    {
        for (j = 0; j < pPattern->Jugglers; j++)
            pPattern->Offset[j] = 0;
        if (!LandsCleanly(pPattern))
        {
            for (j = 0; j < pPattern->Jugglers; j++)
                pPattern->Offset[j] = j * pPattern->Rows[0].Count;
        }
    }
    return 1;
}

static int Gcd(int a, int b)
{
    while (b != 0)
    {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}

static int FloorDiv(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

/* Every throw gets an object letter, 'd' for the pattern's default; a slot
 * with several throws is written as a multiplex */
static char* SpellSite(int Jugglers, const SITE_THROWS* pSite)
{
    size_t Size = 8 + (size_t) pSite->Len * (JS_MAX_MULTIPLEX * (PASSING_MAX_SUFFIX + 3) + 3);
    char* pText = (char*) malloc(Size);
    int o = snprintf(pText, Size, "J%d:", Jugglers), s, m;
    for (s = 0; s < pSite->Len; s++)
    {
        int Count = pSite->Count[s];
        if (Count > 1)
            pText[o++] = '[';
        for (m = 0; m < Count; m++)
        {
            const char* Suffix = pSite->Throws[s * JS_MAX_MULTIPLEX + m]->Suffix;
            int v = pSite->Slots[s * JS_MAX_MULTIPLEX + m];
            pText[o++] = (char) (v < 10 ? '0' + v : 'A' + v - 10);
            if (!IsObject(Suffix[0]))
                pText[o++] = 'd';
            o += snprintf(pText + o, Size - o, m + 1 < Count ? "%s " : "%s", Suffix);
        }
        if (Count > 1)
            pText[o++] = ']';
        if (s + 1 < pSite->Len)
            pText[o++] = ' ';
    }
    pText[o] = '\0';
    return pText;
}

static char* SoloSyncToSite(const PASSING_PATTERN* pPattern, PASSING_LAYOUT* pLayout, SITE_THROWS* pOut)
{
    const PASSING_ROW* pRow = &pPattern->Rows[0];
    SITE_THROWS Site;
    char* pSite;
    int s, m;

    /* As JuggleMaster does it: the left hand throws one slot later than the
     * right, shifted back to throw together; a crossing throw from the right
     * is one slot longer and one from the left one slot shorter. */
    InitSiteThrows(&Site, pRow->Count);
    for (s = 0; s < pRow->Count; s++)
    {
        const PASSING_TOKEN* t = &pRow->Tokens[s];
        for (m = 0; m < t->Members; m++)
        {
            const PASSING_THROW* pThrow = &t->Throw[m];
            AddSiteThrow(&Site, s, pThrow->Slots + (pThrow->Cross ? (s % 2 == 0 ? 1 : -1) : 0), pThrow);
        }
    }
    pSite = SpellSite(1, &Site);
    memset(pLayout, 0, sizeof(*pLayout));
    pLayout->Jugglers = 1;
    pLayout->HandShift[1] = -1;
    if (pOut != NULL)
        *pOut = Site;
    else
        FreeSiteThrows(&Site);
    return pSite;
}

/* Where juggler j's k-th throw lands for a layout: its receiver and its
 * weight in the site; 0 when it does not land on one of the receiver's beats.
 * In the bars notation it must also land in the hand Juggling Lab sends it
 * to: the one a self throw of its length reaches, "x" making it the other,
 * in the receiver's matching hand for a pass.  A sync row's left hand throws
 * with its right, a beat before its slot.  The Prechac notation says nothing
 * of hands. */
static int Landing(const PASSING_PATTERN* pPattern, const PASSING_LAYOUT* pLayout, int j, int k,
    const PASSING_THROW* pThrow, int* pReceiver, int* pWeight)
{
    int J = pPattern->Jugglers;
    int Receiver = pThrow->To == PASSING_SELF ? j : pThrow->To == PASSING_NEXT ? (j + 1) % J : pThrow->To;
    int From = k + pLayout->Index[j];
    int Time = k - (pPattern->Rows[j].Sync ? From & 1 : 0);
    int Land = Time * J + pPattern->Offset[j] + pThrow->Slots - pPattern->Offset[Receiver];
    int To, Hand;

    *pReceiver = Receiver;
    if (Receiver < 0 || Receiver >= J || Land % J != 0)
        return 0;
    To = FloorDiv(Land, J) + pLayout->Index[Receiver];
    if (pPattern->Notation == PASSING_SYNC)
    {
        Hand = (From ^ (pThrow->Slots / J) ^ pThrow->Cross) & 1;
        if (pPattern->Rows[Receiver].Sync)
        {
            if (To & 1)
                return 0;
            To += Hand;
        }
        else if ((To & 1) != Hand)
            return 0;
    }
    *pWeight = To * J + Receiver - (From * J + j);
    return 1;
}

/* The hand a row starts with (0 right, 1 left) from its hands specifiers; -1
 * when they ask for something other than one hand after the other all the way
 * round, which the engine cannot juggle ("R3R3xL3L3x", or an odd row with one) */
static int RowStartHand(const PASSING_ROW* pRow)
{
    int Start = pRow->Tokens[0].Hand < 0 ? 0 : pRow->Tokens[0].Hand, i;
    for (i = 0; i < pRow->Count; i++)
    {
        int Hand = pRow->Tokens[i].Hand;
        if (Hand >= 0 && (pRow->Count % 2 != 0 || Hand != (Start ^ (i & 1))))
            return -1;
    }
    return Start;
}

/* The site's throws for a layout, or 0 when one does not land on its
 * receiver's beat and hand, or is out of the site's range */
static int LayOutThrows(const PASSING_PATTERN* pPattern, const PASSING_LAYOUT* pLayout, int N, SITE_THROWS* pSite)
{
    int J = pPattern->Jugglers;
    int Len = N * J, j, k, m;

    InitSiteThrows(pSite, Len);
    for (j = 0; j < J; j++)
    {
        const PASSING_ROW* pRow = &pPattern->Rows[j];
        for (k = 0; k < N; k++)
        {
            const PASSING_TOKEN* t = &pRow->Tokens[k % pRow->Count];
            int Slot = (k + pLayout->Index[j]) * J + j;
            for (m = 0; m < t->Members; m++)
            {
                const PASSING_THROW* pThrow = &t->Throw[m];
                int Receiver, Weight;

                /* "pN" naming the thrower itself */
                if (!Landing(pPattern, pLayout, j, k, pThrow, &Receiver, &Weight) || (pThrow->To >= 0 && Receiver == j) ||
                    Weight < 0 || Weight > MAX_SLOT_VALUE || (Weight == 0) != (pThrow->Slots == 0))
                {
                    FreeSiteThrows(pSite);
                    return 0;
                }
                AddSiteThrow(pSite, ((Slot % Len) + Len) % Len, Weight, pThrow);
            }
        }
    }
    return 1;
}

/* Shift[j] lays juggler j out that many hand cycles (two of its throws)
 * earlier in the site: its hands and throw times stay, but the passes it
 * receives get 2J shorter and those it throws 2J longer.  The fewest shifts
 * that bring every pass into range, solved as difference constraints
 * (Bellman-Ford); 0 when there are none */
static int FitPasses(const PASSING_PATTERN* pPattern, const PASSING_LAYOUT* pLayout, int N, int* Shift)
{
    int J = pPattern->Jugglers, Round, Changed = 1, Least = 0, j, k, m;

    for (j = 0; j < J; j++)
        Shift[j] = 0;
    for (Round = 0; Changed; Round++)
    {
        if (Round > J)
            return 0;
        Changed = 0;
        for (j = 0; j < J; j++)
        {
            const PASSING_ROW* pRow = &pPattern->Rows[j];
            for (k = 0; k < N; k++)
            {
                const PASSING_TOKEN* t = &pRow->Tokens[k % pRow->Count];
                for (m = 0; m < t->Members; m++)
                {
                    int Receiver, Weight, Most, Fewest;
                    if (!Landing(pPattern, pLayout, j, k, &t->Throw[m], &Receiver, &Weight) || Receiver == j)
                        continue;
                    /* Shift[Receiver] - Shift[j] in [Fewest, Most] */
                    Most = FloorDiv(Weight - 1, 2 * J);
                    Fewest = -FloorDiv(MAX_SLOT_VALUE - Weight, 2 * J);
                    if (Shift[Receiver] > Shift[j] + Most)
                    {
                        Shift[Receiver] = Shift[j] + Most;
                        Changed = 1;
                    }
                    if (Shift[j] > Shift[Receiver] - Fewest)
                    {
                        Shift[j] = Shift[Receiver] - Fewest;
                        Changed = 1;
                    }
                }
            }
        }
    }
    for (j = 0; j < J; j++)
        Least = Shift[j] < Least ? Shift[j] : Least;
    for (j = 0; j < J; j++)
        Shift[j] -= Least;
    return 1;
}

/* PassingToSite, also handing back the site's throws when pOut is given */
static char* BuildSite(const PASSING_PATTERN* pPattern, PASSING_LAYOUT* pLayout, SITE_THROWS* pOut)
{
    int J = pPattern->Jugglers;
    int N = 1, j;
    int Shift[JS_MAX_JUGGLERS];
    SITE_THROWS Site;
    char* pSite;

    if (J < 1)
        return NULL;
    if (pPattern->Notation == PASSING_SOLO_SYNC)
        return SoloSyncToSite(pPattern, pLayout, pOut);

    for (j = 0; j < J; j++)
    {
        N = N / Gcd(N, pPattern->Rows[j].Count) * pPattern->Rows[j].Count;
        if (N > 4 * PASSING_MAX_TOKENS)
            return NULL;
    }
    memset(pLayout, 0, sizeof(*pLayout));
    pLayout->Jugglers = J;
    pLayout->Formation = pPattern->Formation;
    pLayout->Feeder = pPattern->Feeder;

    /* Juggler j's k-th throw is made at time k * J + Offset[j]; it goes in
     * slot (k + Index[j]) * J + j, of the right hand when k + Index[j] is even.
     * Index[j] is even for a juggler starting with the right hand and odd for
     * one starting with the left, and leaves the hand's shift in [0, 2J). */
    for (j = 0; j < J; j++)
    {
        const PASSING_ROW* pRow = &pPattern->Rows[j];
        int Start = RowStartHand(pRow), k, m;
        if (Start < 0)
            return NULL;
        for (k = 0; k < pRow->Count; k++)
        {
            pLayout->ByFlight |= pRow->Tokens[k].Hand >= 0 || pRow->Sync;
            for (m = 0; m < pRow->Tokens[k].Members; m++)
                pLayout->ByFlight |= pRow->Tokens[k].Throw[m].Cross;
        }
        pLayout->Index[j] = 2 * FloorDiv(pPattern->Offset[j] - j - Start * J, 2 * J) + Start;
        pLayout->HandShift[j] = pPattern->Offset[j] - j - pLayout->Index[j] * J;
        pLayout->HandShift[j + J] = pLayout->HandShift[j] - (pRow->Sync ? J : 0);
    }

    if (!FitPasses(pPattern, pLayout, N, Shift))
        return NULL;
    for (j = 0; j < J; j++)
    {
        pLayout->ByFlight |= Shift[j] != 0;
        pLayout->Index[j] -= 2 * Shift[j];
        pLayout->HandShift[j] += 2 * J * Shift[j];
        pLayout->HandShift[j + J] += 2 * J * Shift[j];
    }
    if (!LayOutThrows(pPattern, pLayout, N, &Site))
        return NULL;

    pSite = SpellSite(J, &Site);
    if (pOut != NULL)
        *pOut = Site;
    else
        FreeSiteThrows(&Site);
    return pSite;
}

int PassingThrows(const PASSING_PATTERN* pPattern)
{
    int N = 1, Throws = 0, j, k;
    for (j = 0; j < pPattern->Jugglers; j++)
    {
        N = N / Gcd(N, pPattern->Rows[j].Count) * pPattern->Rows[j].Count;
        if (N > 4 * PASSING_MAX_TOKENS)
            return -1;
    }
    for (j = 0; j < pPattern->Jugglers; j++)
    {
        for (k = 0; k < N; k++)
            Throws += pPattern->Rows[j].Tokens[k % pPattern->Rows[j].Count].Members;
    }
    return Throws;
}

char* PassingToSite(const PASSING_PATTERN* pPattern, PASSING_LAYOUT* pLayout)
{
    return BuildSite(pPattern, pLayout, NULL);
}
