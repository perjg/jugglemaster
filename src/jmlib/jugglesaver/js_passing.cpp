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
    int Pass;
    int Target;   /* 1-based juggler after 'p', 0 for the next one */
    char Suffix[PASSING_MAX_SUFFIX];
} RAW_THROW;

typedef struct
{
    RAW_THROW Throw[JS_MAX_MULTIPLEX];
    int Members;
    int Start;
    int Stop;
} RAW_TOKEN;

static int IsDigit(char c) { return c >= '0' && c <= '9'; }

static int IsObject(char c) { return c == 'b' || c == 'c' || c == 'r' || c == 'd'; }

static int IsDelimiter(char c) { return c == '\0' || c == ' ' || c == '|' || c == '>'; }

/* Whether a throw's suffix ends at p: at a delimiter, or inside a multiplex at
 * its ']' or the '/' between throws ("/(" is a snatch) */
static int SuffixEnds(const char* p, int InGroup)
{
    if (InGroup)
        return *p == '\0' || *p == ']' || (*p == '/' && p[1] != '(');
    return IsDelimiter(*p) && !(*p == '>' && p[1] == '(');
}

/* Reads "<int>[.<digits>][p[<int>]][suffix]", where the suffix is Juggle Saver
 * throw syntax starting with an object letter or '@', '/' or '*'.  With
 * Letters, a single 'A'-'Z' may stand for the whole number 10-35. */
static int ReadOne(const char** pp, RAW_THROW* pThrow, int Letters, int InGroup)
{
    const char* p = *pp;
    const char* begin = p;
    double Scale = 1.0;

    if (Letters && *p >= 'A' && *p <= 'Z')
        pThrow->Value = *p++ - 'A' + 10;
    else if (!IsDigit(*p))
        return 0;
    else
    {
        pThrow->Value = 0.0;
        while (IsDigit(*p) && pThrow->Value < 1000.0)
            pThrow->Value = pThrow->Value * 10.0 + (*p++ - '0');
    }
    if (*p == '.' && !IsDigit(*begin))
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
    if (IsDigit(*p))
        return 0;  /* too long to be a throw */

    pThrow->Pass = 0;
    pThrow->Target = 0;
    if (*p == 'p')
    {
        pThrow->Pass = 1;
        p++;
        while (IsDigit(*p) && pThrow->Target <= JS_MAX_JUGGLERS)
            pThrow->Target = pThrow->Target * 10 + *p++ - '0';
        if (IsDigit(*p))
            return 0;
    }

    if (!SuffixEnds(p, InGroup) && !IsObject(*p) && *p != '@' && *p != '/' && *p != '*')
        return 0;
    {
        size_t n = 0;
        while (!SuffixEnds(p + n, InGroup))
            n++;
        if (n >= PASSING_MAX_SUFFIX)
            return 0;
        memcpy(pThrow->Suffix, p, n);
        pThrow->Suffix[n] = '\0';
        p += n;
    }
    *pp = p;
    return 1;
}

/* Reads a throw, or a multiplex "[3p/3]", ending at a space, '|', '>' or the
 * end */
static int ReadThrow(const char* Text, int* pPos, RAW_TOKEN* pToken, int Letters)
{
    const char* p = Text + *pPos;
    const char* begin = p;

    pToken->Members = 0;
    if (*p == '[')
    {
        p++;
        for (;;)
        {
            if (pToken->Members == JS_MAX_MULTIPLEX ||
                !ReadOne(&p, &pToken->Throw[pToken->Members], Letters, 1) ||
                pToken->Throw[pToken->Members].Value == 0.0)
                return 0;
            pToken->Members++;
            if (*p == ']')
                break;
            if (*p != '/')
                return 0;
            p++;
        }
        p++;
        if (!IsDelimiter(*p))
            return 0;
    }
    else
    {
        if (!ReadOne(&p, &pToken->Throw[0], Letters, 0))
            return 0;
        pToken->Members = 1;
    }

    pToken->Start = (int) (begin - Text);
    pToken->Stop = (int) (p - Text);
    *pPos = (int) (p - Text);
    return 1;
}

/* Reads space-separated throws until '|', '>' or the end */
static int ReadThrows(const char* Text, int* pPos, RAW_TOKEN* pRaw, int* pCount, int Letters)
{
    *pCount = 0;
    for (;;)
    {
        while (Text[*pPos] == ' ')
            (*pPos)++;
        if (Text[*pPos] == '\0' || Text[*pPos] == '|' || Text[*pPos] == '>')
            return *pCount > 0;
        if (*pCount == PASSING_MAX_TOKENS || !ReadThrow(Text, pPos, &pRaw[*pCount], Letters))
            return 0;
        (*pCount)++;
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
            pThrow->Cross = 0;
            strcpy(pThrow->Suffix, r->Suffix);
        }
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

    pPattern->Notation = PASSING_PRECHAC;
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

static int ReadBars(const char* Site, PASSING_PATTERN* pPattern, RAW_TOKEN (*Raw)[PASSING_MAX_TOKENS]);

static int ParseSync(const char* Site, PASSING_PATTERN* pPattern)
{
    RAW_TOKEN (*Raw)[PASSING_MAX_TOKENS];
    int Result;

    if (Site[0] != '<')
        return 0;
    Raw = (RAW_TOKEN (*)[PASSING_MAX_TOKENS]) malloc(sizeof(RAW_TOKEN) * JS_MAX_JUGGLERS * PASSING_MAX_TOKENS);
    Result = ReadBars(Site, pPattern, Raw);
    free(Raw);
    return Result;
}

/* Fills pPattern from the bars of "<a b|c d>" */
static int ReadBars(const char* Site, PASSING_PATTERN* pPattern, RAW_TOKEN (*Raw)[PASSING_MAX_TOKENS])
{
    int Count[JS_MAX_JUGGLERS];
    int Pos = 1, J = 0, i, k;
    pPattern->Notation = PASSING_SYNC;
    pPattern->Formation = FORMATION_AUTO;
    pPattern->Feeder = -1;
    pPattern->Jugglers = 0;

    for (;;)
    {
        PASSING_ROW* pRow = &pPattern->Rows[J];
        if (J == JS_MAX_JUGGLERS)
            return 1;
        while (Site[Pos] == ' ')
            Pos++;
        pRow->TextStart = Pos;
        if (!ReadThrows(Site, &Pos, Raw[J], &Count[J], 1))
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
        while (pRow->TextStop > pRow->TextStart && Site[pRow->TextStop - 1] == ' ')
            pRow->TextStop--;
        J++;
        if (Site[Pos] == '|')
        {
            Pos++;
            continue;
        }
        if (Site[Pos] == '>' && Site[Pos + 1] == '\0')
            break;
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
    /* "x" before or after the object letter, then any other throw syntax */
    t->Cross = 0;
    if (*p == 'x')
    {
        t->Cross = 1;
        p++;
    }
    if (IsObject(*p))
        t->Suffix[n++] = *p++;
    if (*p == 'x' && !t->Cross)
    {
        t->Cross = 1;
        p++;
    }
    while (*p != '\0' && (Depth > 0 || (InGroup ?
        *p != ']' && !(*p == '/' && p[1] != '(') && !(IsDigit(*p) && (n == 0 || IsObject(t->Suffix[n - 1]))) :
        *p != ',' && *p != ')')))
    {
        if (n + 1 >= PASSING_MAX_SUFFIX)
            return 0;
        Depth += *p == '(' ? 1 : *p == ')' ? -1 : 0;
        t->Suffix[n++] = *p++;
    }
    t->Suffix[n] = '\0';
    if (Value % 2 != 0 || (t->Cross && Value == 0) || (InGroup && Value == 0))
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

int ParsePassing(const char* Site, PASSING_PATTERN* pPattern)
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

/* PassingToSite, also handing back the site's throws when pOut is given */
static char* BuildSite(const PASSING_PATTERN* pPattern, PASSING_LAYOUT* pLayout, SITE_THROWS* pOut)
{
    int J = pPattern->Jugglers;
    int N = 1, Len, j, k, m;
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
    Len = N * J;

    memset(pLayout, 0, sizeof(*pLayout));
    pLayout->Jugglers = J;
    pLayout->Formation = pPattern->Formation;
    pLayout->Feeder = pPattern->Feeder;

    /* Juggler j's k-th throw is made at time k * J + Offset[j]; it goes in
     * slot (k + Index[j]) * J + j.  Index[j] is even, so every juggler makes
     * its first throw with the right hand, and leaves the hand's shift in
     * [0, 2J). */
    for (j = 0; j < J; j++)
    {
        pLayout->Index[j] = 2 * FloorDiv(pPattern->Offset[j] - j, 2 * J);
        pLayout->HandShift[j] = pLayout->HandShift[j + J] = pPattern->Offset[j] - j - pLayout->Index[j] * J;
    }

    InitSiteThrows(&Site, Len);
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
                int Receiver = pThrow->To == PASSING_SELF ? j : pThrow->To == PASSING_NEXT ? (j + 1) % J : pThrow->To;
                int Land = k * J + pPattern->Offset[j] + pThrow->Slots - pPattern->Offset[Receiver];
                int Weight = (FloorDiv(Land, J) + pLayout->Index[Receiver]) * J + Receiver - Slot;

                /* "pN" naming the thrower itself, or a throw that does not
                 * land on one of the receiver's beats */
                if ((pThrow->To >= 0 && Receiver == j) ||
                    Land % J != 0 || Weight < 0 || Weight > MAX_SLOT_VALUE || (Weight == 0) != (pThrow->Slots == 0))
                {
                    FreeSiteThrows(&Site);
                    return NULL;
                }
                AddSiteThrow(&Site, ((Slot % Len) + Len) % Len, Weight, pThrow);
            }
        }
    }

    pSite = SpellSite(J, &Site);
    if (pOut != NULL)
        *pOut = Site;
    else
        FreeSiteThrows(&Site);
    return pSite;
}

char* PassingToSite(const PASSING_PATTERN* pPattern, PASSING_LAYOUT* pLayout)
{
    return BuildSite(pPattern, pLayout, NULL);
}
