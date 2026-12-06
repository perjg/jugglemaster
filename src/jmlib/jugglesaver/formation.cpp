/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

/* A pattern's formation, written after its throws:
 *
 *   <3p 3|3p 3|3p 3> @line
 *   <3p 3|3p 3> @body=(90).|(270,-125).
 *
 * "@" and a name (any case): circle, feed, line, Y, W, back-to-back,
 * side-by-side or weave (FORMATION_XX in jugglesaver.h), or "body=" and Juggling Lab's
 * body positions: for each juggler ('|' or '!' between them) the beats of
 * their period ('.' after each), each beat none or more (angle, x, y, z)
 * positions spread evenly over it, in degrees and centimetres (a juggler at
 * angle 0 faces the viewer, along y, with x on their right; z is up), or '-' for
 * one to fill in.  Missing values are 0 (z 100), "(a)^n" repeats a, and "<>" or
 * "{}" around it are allowed.  Jugglers past the last given take the given in
 * turn. */

#include "jugglesaver.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#define CM_PER_UNIT (40.0f / 1.9f)  /* METRES_PER_UNIT */
#define BODY_TO_HANDS 1.7f          /* from the middle of the body forward to the hands (ShoulderPos) */

int FormationStart(const char* Site)
{
    const char* p;
    for (p = Site; *p != '\0'; p++)
    {
        /* "@(" places a throw (JuggleSaver's site) */
        if (*p == '@' && isalpha((unsigned char) p[1]))
            return (int) (p - Site);
    }
    return (int) (p - Site);
}

namespace {

/* Text with each "(a)^n" written out n times */
bool ExpandRepeats(const std::string& Text, std::string* pOut)
{
    size_t i = 0;
    while (i < Text.size())
    {
        if (Text[i] == '(')
        {
            int Depth = 0;
            size_t Close = i;
            for (; Close < Text.size(); Close++)
            {
                Depth += Text[Close] == '(' ? 1 : Text[Close] == ')' ? -1 : 0;
                if (Depth == 0)
                    break;
            }
            if (Close >= Text.size())
                return false;
            size_t After = Close + 1;
            while (After < Text.size() && Text[After] == ' ')
                After++;
            if (After < Text.size() && Text[After] == '^')
            {
                size_t Digits = After + 1;
                while (Digits < Text.size() && Text[Digits] == ' ')
                    Digits++;
                size_t End = Digits;
                while (End < Text.size() && isdigit((unsigned char) Text[End]))
                    End++;
                if (End == Digits)
                    return false;
                int Count = atoi(Text.substr(Digits, End - Digits).c_str());
                std::string Inner;
                if (!ExpandRepeats(Text.substr(i + 1, Close - i - 1), &Inner))
                    return false;
                for (int k = 0; k < Count; k++)
                    *pOut += Inner;
                i = End;
                continue;
            }
        }
        *pOut += Text[i++];
    }
    return true;
}

/* Text split at each Separator outside parentheses; one at the very end ends
 * the last part instead of starting another */
std::vector<std::string> SplitOutside(const std::string& Text, const char* Separators)
{
    std::vector<std::string> Parts;
    int Depth = 0;
    size_t Last = 0;
    for (size_t i = 0; i < Text.size(); i++)
    {
        if (Text[i] == '(')
            Depth++;
        else if (Text[i] == ')')
            Depth--;
        else if (Depth == 0 && strchr(Separators, Text[i]) != NULL)
        {
            Parts.push_back(Text.substr(Last, i - Last));
            Last = i + 1;
        }
    }
    Parts.push_back(Text.substr(Last));
    if (Parts.size() > 1 && Parts.back().empty() && Last == Text.size())
        Parts.pop_back();
    return Parts;
}

/* A Juggling Lab position: angle, x, y, z */
bool ReadPosition(const std::string& Text, float* pValues)
{
    const char* p = Text.c_str();
    int n = 0;
    pValues[0] = pValues[1] = pValues[2] = 0.0f;
    pValues[3] = 100.0f;
    while (true)
    {
        char* End;
        while (*p == ' ')
            p++;
        if (n == 4)
            return false;
        pValues[n++] = strtof(p, &End);
        if (End == p)
            return false;
        p = End;
        while (*p == ' ')
            p++;
        if (*p == '\0')
            return true;
        if (*p++ != ',')
            return false;
    }
}

/* The place a Juggling Lab position puts a juggler, seen from the same side:
 * its x is our -x, its y our z, its angle our facing; the place is where the
 * hands are, in front of the body */
JUGGLER_PLACEMENT PlaceOf(const float* pValues)
{
    JUGGLER_PLACEMENT Place;
    float a = pValues[0] * PI / 180.0f;
    Place.Facing = pValues[0];
    Place.x = -pValues[1] / CM_PER_UNIT + BODY_TO_HANDS * sinf(a);
    Place.z = pValues[2] / CM_PER_UNIT + BODY_TO_HANDS * cosf(a);
    return Place;
}

bool ReadBody(const std::string& Written, int Jugglers, JUGGLER_TRACK* pTrack)
{
    std::string Text, Clean;
    if (!ExpandRepeats(Written, &Text))
        return false;
    for (char c : Text)
    {
        if (strchr("<>{}", c) == NULL)
            Clean += c;
    }
    std::vector<std::string> Bodies = SplitOutside(Clean, "|!");
    memset(pTrack, 0, sizeof(*pTrack));
    for (int j = 0; j < Jugglers; j++)
    {
        std::vector<std::string> Beats = SplitOutside(Bodies[j % Bodies.size()], ".");
        int Keys = 0;
        for (size_t b = 0; b < Beats.size(); b++)
        {
            std::vector<JUGGLER_PLACEMENT> Places;
            std::vector<bool> Given;
            const std::string& Beat = Beats[b];
            for (size_t i = 0; i < Beat.size(); i++)
            {
                if (Beat[i] == ' ')
                    continue;
                if (Beat[i] == '-')
                {
                    Places.push_back(JUGGLER_PLACEMENT());
                    Given.push_back(false);
                    continue;
                }
                size_t Close = Beat.find(')', i);
                float Values[4];
                if (Beat[i] != '(' || Close == std::string::npos ||
                    !ReadPosition(Beat.substr(i + 1, Close - i - 1), Values))
                    return false;
                Places.push_back(PlaceOf(Values));
                Given.push_back(true);
                i = Close;
            }
            for (size_t k = 0; k < Places.size(); k++)
            {
                if (!Given[k])
                    continue;
                if (Keys == JS_MAX_KEYS)
                    return false;
                pTrack->Key[j][Keys].Beat = b + (float) k / Places.size();
                pTrack->Key[j][Keys++].Place = Places[k];
            }
        }
        pTrack->Keys[j] = Keys;
        pTrack->Beats[j] = (int) Beats.size();
    }
    return true;
}

struct Named
{
    const char* Name;
    int Formation;
    int Fewest;  /* jugglers it needs */
};

const Named kNamed[] = {
    {"circle", FORMATION_CIRCLE, 3},
    {"feed", FORMATION_FEED, 3},
    {"line", FORMATION_LINE, 2},
    {"y", FORMATION_Y, 3},
    {"w", FORMATION_W, 3},
    {"back-to-back", FORMATION_BACK_TO_BACK, 2},
    {"side-by-side", FORMATION_SIDE_BY_SIDE, 2},
    {"weave", FORMATION_WEAVE, 4},
};

}  // namespace

int ReadFormation(const char* Text, int Jugglers, PASSING_LAYOUT* pLayout)
{
    std::string t(Text);
    size_t End = t.find_last_not_of(" \t\r\n");
    if (t.empty() || t[0] != '@' || End == std::string::npos || Jugglers < 2)
        return 0;
    t = t.substr(1, End);
    std::string Lower;
    for (char c : t)
        Lower += (char) tolower((unsigned char) c);
    if (Lower.compare(0, 5, "body=") == 0)
    {
        if (!ReadBody(t.substr(5), Jugglers, &pLayout->Track))
            return 0;
        pLayout->Formation = FORMATION_BODY;
        return 1;
    }
    for (const Named& n : kNamed)
    {
        if (Lower == n.Name)
        {
            if (Jugglers < n.Fewest)
                return 0;
            pLayout->Formation = n.Formation;
            if (n.Formation == FORMATION_FEED && pLayout->Feeder < 0)
                pLayout->Feeder = 0;
            return 1;
        }
    }
    return 0;
}
