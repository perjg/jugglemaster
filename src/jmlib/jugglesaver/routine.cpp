/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#include "routine.h"

#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <functional>
#include <map>

#include "../validator.h"
#include "js_passing.h"
#include "js_validator.h"

namespace {

/* How long an expanded routine may be: a style row a beat, and a passing row's tokens */
const int MAX_SOLO_BEATS = 2000;
/* How many states the search for a transition looks at before giving up */
const size_t MAX_SEARCH = 200000;
/* How many beats of throws it tries before it takes the quick transition instead */
const size_t MAX_SEARCH_BEATS = 2000;

enum Kind { KIND_SOLO, KIND_BARS, KIND_SOLO_SYNC };

struct Throw
{
    int Beats;
    int To;  /* the juggler who catches it */
};

/* A segment's pattern: each juggler's throws and their text on each of its N beats */
struct Model
{
    Kind kind = KIND_SOLO;
    int J = 1;
    int N = 0;
    std::vector<std::vector<std::vector<Throw>>> Throws;  /* [juggler][beat] */
    std::vector<std::vector<std::string>> Tokens;         /* [juggler][beat] */
    std::vector<std::vector<std::pair<int, int>>> Spans;  /* [juggler][beat]: each token in the site */
    bool Rotatable = true;
    int MaxBeats = 0;
    int Objects = 0;
};

struct Segment
{
    std::string Site;
    int Count = 0;  /* 0: once, as written */
    std::string Style;
    int TextStart = 0, TextStop = 0;  /* the segment in the routine's text */
    int SiteStart = 0;                /* where Site starts in it */
    int SepStart = 0, SepStop = 0;    /* the '>' before it, empty for none */
    Model M;
};

/* A run of the expanded site: a segment's cycles or a transition */
struct Chunk
{
    std::vector<std::vector<std::string>> Tokens;  /* [juggler][beat] */
    RoutinePart Part;
    const Segment* Seg;      /* the segment, or the one a transition leads into */
    int StyleBeat;           /* the beat of Seg's cycle its first beat takes its style row from */
};

typedef std::vector<int> State;  /* objects landing on each juggler d beats ahead: [j * H + d] */

std::map<std::string, std::vector<signed char>>& Styles()
{
    static std::map<std::string, std::vector<signed char>> styles;
    return styles;
}

/* jugglesaver.h defines max as a macro */
int Larger(int a, int b) { return a > b ? a : b; }

bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

void Trim(const std::string& t, int* pStart, int* pStop)
{
    while (*pStart < *pStop && IsSpace(t[*pStart]))
        (*pStart)++;
    while (*pStop > *pStart && IsSpace(t[*pStop - 1]))
        (*pStop)--;
}

std::string Quote(const std::string& s) { return "\"" + s + "\""; }

/* Each character of t: '>' between segments ('S'), outside every bracket of a pattern ('T'), or
 * inside one ('I'); an opening bracket counts as outside when it opens from outside, a closing one
 * when it closes back to it.  A position's '>' ("@(1,0)>(2,0)") is inside.  Empty when the brackets
 * do not match. */
std::string Classify(const std::string& t)
{
    std::string kinds(t.size(), 'T');
    std::vector<bool> parenAt;
    int paren = 0, square = 0, brace = 0, angle = 0;
    bool lastAt = false;
    char prev = 0;
    for (size_t i = 0; i < t.size(); i++)
    {
        char c = t[i];
        bool before = paren == 0 && square == 0 && brace == 0 && angle == 0;
        bool after = before;
        bool separator = false;
        switch (c)
        {
        case '(':
            parenAt.push_back(prev == '@');
            paren++;
            break;
        case ')':
            if (paren == 0)
                return "";
            paren--;
            lastAt = parenAt.back();
            parenAt.pop_back();
            after = paren == 0 && square == 0 && brace == 0 && angle == 0;
            break;
        case '[':
            square++;
            break;
        case ']':
            if (square == 0)
                return "";
            square--;
            after = paren == 0 && square == 0 && brace == 0 && angle == 0;
            break;
        case '{':
            brace++;
            break;
        case '}':
            if (brace == 0)
                return "";
            brace--;
            after = paren == 0 && square == 0 && brace == 0 && angle == 0;
            break;
        case '<':
            if (paren == 0 && square == 0 && brace == 0)
                angle++;
            break;
        case '>':
            if (paren == 0 && square == 0 && brace == 0 && !(prev == ')' && lastAt))
            {
                if (angle > 0)
                {
                    angle--;
                    after = angle == 0;
                }
                else
                    separator = true;
            }
            break;
        }
        kinds[i] = separator ? 'S' : (c == ')' || c == ']' || c == '}' || c == '>') ? (after ? 'T' : 'I')
                                                                                    : (before ? 'T' : 'I');
        if (!IsSpace(c))
            prev = c;
    }
    if (paren != 0 || square != 0 || brace != 0 || angle != 0)
        return "";
    return kinds;
}

/* A Juggling Lab repeat "(<site>^<n>)" from t[open] to its ')' at *pClose: its site and count */
bool ReadRepeat(const std::string& t, const std::string& kinds, int open, int* pClose, int* pSiteStop, int* pCount)
{
    int close = open + 1;
    while (close < (int) t.size() && !(t[close] == ')' && kinds[close] == 'T'))
        close++;
    if (close >= (int) t.size())
        return false;
    int end = close;
    while (end > open && IsSpace(t[end - 1]))
        end--;
    int digits = end;
    while (digits > open && t[digits - 1] >= '0' && t[digits - 1] <= '9')
        digits--;
    if (digits == end || digits - 1 <= open || t[digits - 1] != '^')
        return false;
    *pClose = close;
    *pSiteStop = digits - 1;
    *pCount = atoi(t.substr(digits, end - digits).c_str());
    return true;
}

bool HasRepeat(const std::string& t, const std::string& kinds, int start, int stop)
{
    for (int i = start; i < stop; i++)
    {
        int close, siteStop, count;
        if (t[i] == '(' && kinds[i] == 'T' && ReadRepeat(t, kinds, i, &close, &siteStop, &count))
            return true;
    }
    return false;
}

/* A count " x<n>" ending t[start, stop): where it starts, -1 for none */
int CountStart(const std::string& t, int start, int stop)
{
    int digits = stop;
    while (digits > start && t[digits - 1] >= '0' && t[digits - 1] <= '9')
        digits--;
    if (digits == stop || digits - 1 <= start || t[digits - 1] != 'x' || !IsSpace(t[digits - 2]))
        return -1;
    return digits - 1;
}

int Gcd(int a, int b)
{
    while (b != 0)
    {
        int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

std::string ThrowText(int Beats)
{
    if (Beats < 10)
        return std::string(1, (char) ('0' + Beats));
    return std::string(1, (char) ('A' + Beats - 10));
}

bool SoloModel(const std::string& site, Model* m, std::string* pError)
{
    int len;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(site.c_str(), &len, &layout);
    bool shifted = false;
    for (int h = 0; h < JS_MAX_HANDS; h++)
        shifted = shifted || layout.HandShift[h] != 0;
    if (ext == NULL || len == 0)
    {
        free(ext);
        *pError = Quote(site) + " is not a pattern";
        return false;
    }
    if (layout.Jugglers != 1 || shifted)
    {
        free(ext);
        *pError = "write " + Quote(site) + " in bars, <…|…>, to use it in a routine";
        return false;
    }
    std::vector<int> starts(len + 1);
    if (SiteBeatStarts(site.c_str(), starts.data(), len) != len)
    {
        free(ext);
        *pError = Quote(site) + " is not a pattern";
        return false;
    }
    starts[len] = (int) site.size();

    m->kind = KIND_SOLO;
    m->J = 1;
    m->N = len;
    m->Throws.assign(1, std::vector<std::vector<Throw>>(len));
    m->Tokens.assign(1, std::vector<std::string>(len));
    m->Spans.assign(1, std::vector<std::pair<int, int>>(len));
    int total = 0;
    for (int k = 0; k < len; k++)
    {
        int a = starts[k], b = starts[k + 1];
        Trim(site, &a, &b);
        m->Tokens[0][k] = site.substr(a, b - a);
        m->Spans[0][k] = {a, b};
        for (int i = k; i >= 0; i = ext[i].NextMember)
        {
            if (ext[i].Weight == 0)
                continue;
            m->Throws[0][k].push_back({ext[i].Weight, 0});
            m->MaxBeats = Larger(m->MaxBeats, ext[i].Weight);
            total += ext[i].Weight;
        }
    }
    free(ext);
    m->Objects = total % len == 0 ? total / len : -1;
    return true;
}

bool BarsModel(const std::string& site, const PASSING_PATTERN* pp, Model* m, std::string* pError)
{
    int J = pp->Jugglers, N = 1;
    for (int j = 0; j < J; j++)
    {
        if (pp->Rows[j].Sync || pp->Offset[j] != 0)
        {
            *pError = Quote(site) + " has jugglers throwing at different times, which routines cannot join yet";
            return false;
        }
        N = N / Gcd(N, pp->Rows[j].Count) * pp->Rows[j].Count;
        if (N > PASSING_MAX_TOKENS)
        {
            *pError = Quote(site) + " is too long";
            return false;
        }
    }

    m->kind = KIND_BARS;
    m->J = J;
    m->N = N;
    m->Throws.assign(J, std::vector<std::vector<Throw>>(N));
    m->Tokens.assign(J, std::vector<std::string>(N));
    m->Spans.assign(J, std::vector<std::pair<int, int>>(N));
    int total = 0;
    for (int j = 0; j < J; j++)
    {
        const PASSING_ROW* row = &pp->Rows[j];
        for (int k = 0; k < N; k++)
        {
            int i = k % row->Count;
            const PASSING_TOKEN* token = &row->Tokens[i];
            int a = row->TextStart + (i == 0 ? 0 : row->Tokens[i - 1].Stop);
            int b = row->TextStart + token->Stop;
            Trim(site, &a, &b);
            m->Tokens[j][k] = site.substr(a, b - a);
            m->Spans[j][k] = {a, b};
            m->Rotatable = m->Rotatable && token->Hand < 0;
            for (int t = 0; t < token->Members; t++)
            {
                const PASSING_THROW* pThrow = &token->Throw[t];
                if (pThrow->Slots % J != 0)
                {
                    *pError = Quote(site) + " is not a pattern";
                    return false;
                }
                int beats = pThrow->Slots / J;
                if (beats == 0)
                    continue;
                int to = pThrow->To == PASSING_SELF ? j : pThrow->To == PASSING_NEXT ? (j + 1) % J : pThrow->To;
                m->Throws[j][k].push_back({beats, to});
                m->MaxBeats = Larger(m->MaxBeats, beats);
                total += beats;
            }
        }
    }
    m->Objects = total % N == 0 ? total / N : -1;
    return true;
}

bool SoloSyncModel(const std::string& site, const PASSING_PATTERN* pp, Model* m)
{
    int len;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(site.c_str(), &len, &layout);
    if (ext == NULL || len == 0)
    {
        free(ext);
        return false;
    }
    int total = 0;
    for (int k = 0; k < len; k++)
    {
        for (int i = k; i >= 0; i = ext[i].NextMember)
            total += ext[i].Weight;
    }
    free(ext);
    m->kind = KIND_SOLO_SYNC;
    m->J = 1;
    m->N = pp->Rows[0].Count;
    m->Spans.assign(1, std::vector<std::pair<int, int>>(m->N));
    for (int k = 0; k < m->N; k++)
    {
        int a = pp->Rows[0].TextStart + (k == 0 ? 0 : pp->Rows[0].Tokens[k - 1].Stop);
        int b = pp->Rows[0].TextStart + pp->Rows[0].Tokens[k].Stop;
        Trim(site, &a, &b);
        /* a pair's throws are both in its first token */
        m->Spans[0][k] = k % 2 == 1 ? m->Spans[0][k - 1] : std::make_pair(a, b);
    }
    m->Rotatable = false;
    m->Objects = total % len == 0 ? total / len : -1;
    return true;
}

bool BuildModel(const std::string& written, Model* m, std::string* pError)
{
    /* shorthand ("(6x,4)*", "<3p|3p><3|3>") written out */
    JML_CHAR* longForm = JMSiteValidator::expandShorthand(written.c_str());
    std::string site = longForm != NULL ? longForm : written;
    delete[] longForm;
    PASSING_PATTERN* pp = (PASSING_PATTERN*) malloc(sizeof(PASSING_PATTERN));
    bool ok;
    if (!ParsePassing(site.c_str(), pp))
        ok = SoloModel(site, m, pError);
    else if (pp->Jugglers == 0)
    {
        *pError = Quote(site) + " is not a pattern";
        ok = false;
    }
    else if (pp->Notation == PASSING_SOLO_SYNC)
    {
        ok = SoloSyncModel(site, pp, m);
        if (!ok)
            *pError = Quote(site) + " is not a pattern";
    }
    else
        ok = BarsModel(site, pp, m, pError);
    free(pp);
    /* the spans are in the long form, which is not the text */
    if (site != written)
        m->Spans.clear();
    return ok;
}

/* The objects in the air when a segment juggled round and round reaches its beat p */
State PhaseState(const Model& m, int p, int H)
{
    State s(m.J * H, 0);
    for (int back = 1; back <= m.MaxBeats; back++)
    {
        int k = ((p - back) % m.N + m.N) % m.N;
        for (int j = 0; j < m.J; j++)
        {
            for (const Throw& t : m.Throws[j][k])
            {
                if (t.Beats >= back)
                    s[t.To * H + t.Beats - back]++;
            }
        }
    }
    return s;
}

/* Makes a beat's throws (one list a juggler) from state s: false when they do not throw the
 * objects that land */
bool ApplyBeat(State* s, const std::vector<std::vector<Throw>>& throws, int J, int H)
{
    for (int j = 0; j < J; j++)
    {
        if ((int) throws[j].size() != (*s)[j * H])
            return false;
    }
    for (int j = 0; j < J; j++)
    {
        for (int d = 0; d + 1 < H; d++)
            (*s)[j * H + d] = (*s)[j * H + d + 1];
        (*s)[j * H + H - 1] = 0;
    }
    for (int j = 0; j < J; j++)
    {
        for (const Throw& t : throws[j])
        {
            if (t.Beats < 1 || t.Beats > H)
                return false;
            (*s)[t.To * H + t.Beats - 1]++;
        }
    }
    return true;
}

std::vector<std::vector<Throw>> BeatThrows(const Model& m, int k)
{
    std::vector<std::vector<Throw>> throws(m.J);
    for (int j = 0; j < m.J; j++)
        throws[j] = m.Throws[j][k % m.N];
    return throws;
}

/* Whether the segment is a pattern of its own: juggled round from its own state, it comes back */
bool Periodic(const Model& m, int H)
{
    if (m.Objects < 0)
        return false;
    State s = PhaseState(m, 0, H);
    State start = s;
    for (int k = 0; k < m.N; k++)
    {
        if (!ApplyBeat(&s, BeatThrows(m, k), m.J, H))
            return false;
    }
    return s == start;
}

struct Node
{
    State s;
    int Parent;
    std::vector<std::vector<Throw>> Throws;
};

/* Every way juggler j can throw c objects, at most Most beats high: a pass at least 2 */
std::vector<std::vector<Throw>> Choices(int j, int c, int J, int Most)
{
    std::vector<Throw> one;
    for (int t = 1; t <= Most; t++)
    {
        for (int r = 0; r < J; r++)
        {
            int to = (j + r) % J;
            if (to != j && t < 2)
                continue;
            one.push_back({t, to});
        }
    }
    std::vector<std::vector<Throw>> out;
    if (c == 0)
    {
        out.push_back({});
        return out;
    }
    std::vector<int> pick(c, 0);
    for (;;)
    {
        std::vector<Throw> throws;
        for (int i : pick)
            throws.push_back(one[i]);
        out.push_back(throws);
        int i = c - 1;
        while (i >= 0 && pick[i] == (int) one.size() - 1)
            i--;
        if (i < 0)
            break;
        pick[i]++;
        for (int k = i + 1; k < c; k++)
            pick[k] = pick[i];
    }
    return out;
}

/* Whether each of the objects landing (their beat and juggler) can be thrown into a slot (juggler and
 * beat after the transition), each slot taking one: Kuhn's augmenting paths */
bool MatchSlots(const std::vector<std::pair<int, int>>& landings, const std::vector<std::pair<int, int>>& slots,
    int L, int Most, std::vector<int>* pSlotOf)
{
    auto fits = [&](int e, int k) {
        int t = L + slots[k].second - landings[e].first;
        return t >= (slots[k].first == landings[e].second ? 1 : 2) && t <= Most;
    };
    std::vector<int> landingIn(slots.size(), -1);
    std::function<bool(int, std::vector<bool>&)> place = [&](int e, std::vector<bool>& tried) {
        for (size_t k = 0; k < slots.size(); k++)
        {
            if (tried[k] || !fits(e, (int) k))
                continue;
            tried[k] = true;
            if (landingIn[k] < 0 || place(landingIn[k], tried))
            {
                landingIn[k] = e;
                return true;
            }
        }
        return false;
    };
    for (size_t e = 0; e < landings.size(); e++)
    {
        std::vector<bool> tried(slots.size(), false);
        if (!place((int) e, tried))
            return false;
    }
    pSlotOf->assign(landings.size(), -1);
    for (size_t k = 0; k < slots.size(); k++)
        (*pSlotOf)[landingIn[k]] = (int) k;
    return true;
}

/* A transition found without searching, as Bridge's: the fewest beats in which every object that
 * lands is thrown straight into the goal, so none is caught twice on the way */
bool QuickBridge(const State& s, const std::vector<std::pair<State, int>>& goals, int J, int H, int Most,
    std::vector<std::vector<std::vector<Throw>>>* pBeats, int* pPhase, int Parity)
{
    Most = Most < H ? Most : H;
    std::vector<std::pair<State, int>> byPhase = goals;
    std::stable_sort(byPhase.begin(), byPhase.end(),
        [](const std::pair<State, int>& a, const std::pair<State, int>& b) { return a.second < b.second; });
    for (int L = 1; L <= H + Most; L++)
    {
        for (const auto& g : byPhase)
        {
            if (Parity >= 0 && (Parity + L - g.second) % 2 != 0)
                continue;
            /* what is still in the air after L beats must be where the goal has it */
            std::vector<std::pair<int, int>> landings, slots;
            bool fits = true;
            for (int j = 0; j < J && fits; j++)
            {
                for (int d = 0; d < H && fits; d++)
                {
                    int left = L + d < H ? s[j * H + L + d] : 0;
                    fits = left <= g.first[j * H + d];
                    for (int n = left; n < g.first[j * H + d]; n++)
                        slots.push_back({j, d});
                }
                for (int i = 0; i < L && i < H; i++)
                {
                    for (int n = 0; n < s[j * H + i]; n++)
                        landings.push_back({i, j});
                }
            }
            std::vector<int> slotOf;
            if (!fits || landings.size() != slots.size() || !MatchSlots(landings, slots, L, Most, &slotOf))
                continue;
            pBeats->assign(L, std::vector<std::vector<Throw>>(J));
            for (size_t e = 0; e < landings.size(); e++)
            {
                const std::pair<int, int>& slot = slots[slotOf[e]];
                (*pBeats)[landings[e].first][landings[e].second].push_back(
                    {L + slot.second - landings[e].first, slot.first});
            }
            for (auto& beat : *pBeats)
            {
                for (auto& throws : beat)
                    std::sort(throws.begin(), throws.end(),
                        [](const Throw& a, const Throw& b) { return a.Beats != b.Beats ? a.Beats < b.Beats : a.To < b.To; });
            }
            *pPhase = g.second;
            return true;
        }
    }
    return false;
}

/* The fewest beats of throws from s to one of Goals (a state and the beat of the segment it
 * starts), throws at most Most beats high; the lowest beat wins among the shortest.  With Parity
 * (the beats before them) at least 0, the segment's beats keep their hands.  Where that takes
 * too long to find, the quick transition. */
bool Bridge(const State& s, const std::vector<std::pair<State, int>>& goals, int J, int H, int Most,
    std::vector<std::vector<std::vector<Throw>>>* pBeats, int* pPhase, int Parity)
{
    std::map<State, int> goalPhase;
    for (const auto& g : goals)
    {
        if (!goalPhase.count(g.first))
            goalPhase[g.first] = g.second;
    }
    /* objects land together only where the patterns have them do so (a multiplex) */
    int together = 1;
    for (int v : s)
        together = Larger(together, v);
    for (const auto& g : goals)
    {
        for (int v : g.first)
            together = Larger(together, v);
    }
    std::vector<Node> nodes;
    std::map<State, int> seen;
    /* where the hands matter a state is reached on an odd or an even beat */
    auto key = [&](const State& state, int depth) {
        State k = state;
        if (Parity >= 0)
            k.push_back(depth % 2);
        return k;
    };
    nodes.push_back({s, -1, {}});
    seen[key(s, 0)] = 0;
    size_t levelStart = 0, tries = 0;
    auto quick = [&]() { return QuickBridge(s, goals, J, H, Most, pBeats, pPhase, Parity); };
    for (int depth = 1; depth <= 2 * Most + 2 && levelStart < nodes.size(); depth++)
    {
        size_t levelStop = nodes.size();
        int found = -1, foundPhase = 0;
        for (size_t n = levelStart; n < levelStop; n++)
        {
            State from = nodes[n].s;
            std::vector<std::vector<std::vector<Throw>>> choices(J);
            for (int j = 0; j < J; j++)
            {
                if (from[j * H] > 3)
                    return false;
                choices[j] = Choices(j, from[j * H], J, Most);
            }
            std::vector<size_t> pick(J, 0);
            for (;;)
            {
                std::vector<std::vector<Throw>> throws(J);
                for (int j = 0; j < J; j++)
                    throws[j] = choices[j][pick[j]];
                if (++tries > MAX_SEARCH_BEATS)
                    return quick();
                State to = from;
                if (ApplyBeat(&to, throws, J, H) && *std::max_element(to.begin(), to.end()) <= together &&
                    !seen.count(key(to, depth)))
                {
                    seen[key(to, depth)] = (int) nodes.size();
                    nodes.push_back({to, (int) n, throws});
                    auto g = goalPhase.find(to);
                    if (g != goalPhase.end() && (Parity < 0 || (Parity + depth - g->second) % 2 == 0) &&
                        (found < 0 || g->second < foundPhase))
                    {
                        found = (int) nodes.size() - 1;
                        foundPhase = g->second;
                    }
                    if (nodes.size() > MAX_SEARCH)
                        return quick();
                }
                int j = J - 1;
                while (j >= 0 && pick[j] + 1 == choices[j].size())
                    pick[j--] = 0;
                if (j < 0)
                    break;
                pick[j]++;
            }
        }
        if (found >= 0)
        {
            pBeats->clear();
            for (int n = found; nodes[n].Parent >= 0; n = nodes[n].Parent)
                pBeats->insert(pBeats->begin(), nodes[n].Throws);
            *pPhase = foundPhase;
            return true;
        }
        levelStart = levelStop;
    }
    return false;
}

/* A transition's text: a token a beat for each juggler */
std::vector<std::vector<std::string>> TransitionTokens(const std::vector<std::vector<std::vector<Throw>>>& beats,
    Kind kind, int J)
{
    std::vector<std::vector<std::string>> tokens(J);
    for (const auto& beat : beats)
    {
        for (int j = 0; j < J; j++)
        {
            std::vector<std::string> parts;
            for (const Throw& t : beat[j])
            {
                if (kind == KIND_SOLO)
                    parts.push_back(ThrowText(t.Beats));
                else
                {
                    std::string p = std::to_string(t.Beats);
                    if (t.To != j)
                        p += J == 2 ? "p" : "p" + std::to_string(t.To + 1);
                    parts.push_back(p);
                }
            }
            std::string token;
            if (parts.empty())
                token = "0";
            else if (parts.size() == 1)
                token = parts[0];
            else
            {
                token = "[";
                for (size_t i = 0; i < parts.size(); i++)
                    token += (i > 0 && kind == KIND_BARS ? "/" : "") + parts[i];
                token += "]";
            }
            tokens[j].push_back(token);
        }
    }
    return tokens;
}

bool StyleRows(const Segment& seg, std::vector<signed char>* pRows, std::string* pError)
{
    if (!seg.Style.empty() && seg.Style != "Normal")
    {
        auto style = Styles().find(seg.Style);
        if (style == Styles().end())
        {
            *pError = "there is no style " + Quote(seg.Style);
            return false;
        }
        *pRows = style->second;
        return true;
    }
    signed char rows[4 * 255];
    int count = JugglingStyleOf(seg.Site.c_str(), rows, 255);
    if (count <= 0)
    {
        /* a written transition that is no pattern of its own: JuggleSaver's own positions */
        static const signed char normal[] = {13, 0, 4, 0};
        pRows->assign(normal, normal + 4);
        return true;
    }
    pRows->assign(rows, rows + count * 4);
    return true;
}

/* Lays the segments out round the loop from the first, at beat AnchorPhase of its cycle, with
 * the transitions they need; with KeepHands each segment's beats fall on the hands they do when it
 * is juggled on its own */
bool Plan(std::vector<Segment>& segs, int AnchorPhase, bool KeepHands, Routine* pOut)
{
    Kind kind = segs[0].M.kind;
    int J = segs[0].M.J, H = 2;
    for (const Segment& seg : segs)
    {
        if (seg.M.kind != kind || seg.M.J != J)
        {
            pOut->Error = Quote(segs[0].Site) + " and " + Quote(seg.Site) + " cannot be juggled one after the other";
            return false;
        }
        H = Larger(H, seg.M.MaxBeats + 3);
    }
    pOut->Jugglers = J;

    bool styled = false;
    for (const Segment& seg : segs)
        styled = styled || !seg.Style.empty();
    if (styled && kind != KIND_SOLO)
    {
        pOut->Error = "styles are for solo routines";
        return false;
    }

    for (const Segment& seg : segs)
    {
        if ((seg.Count > 0 || kind == KIND_SOLO_SYNC) && seg.M.Objects != segs[0].M.Objects)
        {
            pOut->Error = Quote(segs[0].Site) + " has " + std::to_string(segs[0].M.Objects) + " objects and " +
                Quote(seg.Site) + " " + std::to_string(seg.M.Objects);
            return false;
        }
    }

    std::vector<Chunk> chunks;
    if (kind == KIND_SOLO_SYNC)
    {
        /* as written, one after the other */
        for (const Segment& seg : segs)
        {
            int reps = Larger(seg.Count, 1);
            Chunk c;
            c.Tokens.assign(1, std::vector<std::string>());
            for (int r = 0; r < reps; r++)
                c.Tokens[0].push_back(seg.Site);
            c.Part = {0, seg.M.N * reps, seg.TextStart, seg.TextStop, false, 0};
            c.Seg = &seg;
            c.StyleBeat = 0;
            chunks.push_back(c);
        }
    }
    else
    {
        Segment& anchor = segs[0];
        if (anchor.Count == 0)
            anchor.Count = 1;
        if (!Periodic(anchor.M, H))
        {
            pOut->Error = Quote(anchor.Site) + " is not a pattern";
            return false;
        }
        if (AnchorPhase != 0 && !anchor.M.Rotatable)
        {
            pOut->Error = Quote(anchor.Site) + " cannot start part way";
            return false;
        }

        State s = PhaseState(anchor.M, AnchorPhase, H);
        const Segment* prev = NULL;
        int beats = 0;
        for (size_t i = 0; i <= segs.size(); i++)
        {
            bool closing = i == segs.size();
            Segment& seg = closing ? segs[0] : segs[i];
            if (!closing && seg.Count == 0)
            {
                State next = s;
                bool follows = true;
                for (int k = 0; k < seg.M.N && follows; k++)
                    follows = ApplyBeat(&next, BeatThrows(seg.M, k), J, H);
                if (follows)
                {
                    Chunk c;
                    c.Tokens = seg.M.Tokens;
                    c.Part = {0, seg.M.N, seg.TextStart, seg.TextStop, false, 0};
                    c.Seg = &seg;
                    c.StyleBeat = 0;
                    chunks.push_back(c);
                    beats += seg.M.N;
                    s = next;
                    prev = &seg;
                    continue;
                }
                if (!Periodic(seg.M, H))
                {
                    pOut->Error = Quote(seg.Site) + " does not follow on from what comes before it";
                    return false;
                }
                seg.Count = 1;
            }

            std::vector<std::pair<State, int>> goals;
            if (closing)
                goals.push_back({PhaseState(seg.M, AnchorPhase, H), AnchorPhase});
            else
            {
                for (int p = 0; p < (seg.M.Rotatable ? seg.M.N : 1); p++)
                    goals.push_back({PhaseState(seg.M, p, H), p});
            }
            /* the hands matter where the segment's period is even, which a whole number of cycles
             * cannot put right */
            int parity = KeepHands && !closing && seg.M.N % 2 == 0 ? beats : -1;
            int phase = -1;
            for (const auto& g : goals)
            {
                if (g.first == s && (parity < 0 || (parity - g.second) % 2 == 0) && (phase < 0 || g.second < phase))
                    phase = g.second;
            }
            if (phase < 0)
            {
                std::vector<std::vector<std::vector<Throw>>> bridge;
                int most = Larger(seg.M.MaxBeats, prev != NULL ? prev->M.MaxBeats : 0);
                bool found = false;
                for (int extra = 0; extra <= 2 && !found; extra++)
                    found = most + extra < H && Bridge(s, goals, J, H, most + extra, &bridge, &phase, parity);
                if (!found)
                {
                    pOut->Error = "no throws found from " + Quote(prev != NULL ? prev->Site : seg.Site) + " into " +
                        Quote(seg.Site);
                    return false;
                }
                Chunk c;
                c.Tokens = TransitionTokens(bridge, kind, J);
                bool between = !closing && seg.SepStop > seg.SepStart;
                c.Part = {0, (int) bridge.size(), between ? seg.SepStart : seg.TextStart,
                    between ? seg.SepStop : seg.TextStart, true, 0};
                c.Seg = &seg;
                c.StyleBeat = phase - (int) bridge.size();
                chunks.push_back(c);
                beats += (int) bridge.size();
            }
            if (closing)
                break;

            Chunk c;
            c.Tokens.assign(J, std::vector<std::string>());
            for (int r = 0; r < seg.Count; r++)
            {
                for (int k = 0; k < seg.M.N; k++)
                {
                    for (int j = 0; j < J; j++)
                        c.Tokens[j].push_back(seg.M.Tokens[j][(phase + k) % seg.M.N]);
                }
            }
            c.Part = {0, seg.M.N * seg.Count, seg.TextStart, seg.TextStop, false, phase};
            c.Seg = &seg;
            c.StyleBeat = phase;
            chunks.push_back(c);
            beats += seg.M.N * seg.Count;
            s = PhaseState(seg.M, phase, H);
            prev = &seg;
        }
    }

    /* the text and where each part is */
    int beat = 0;
    std::vector<std::string> rows(J);
    for (Chunk& c : chunks)
    {
        c.Part.Beat = beat;
        if (kind != KIND_SOLO_SYNC)
            c.Part.Beats = (int) c.Tokens[0].size();
        if (!c.Part.Transition)
        {
            c.Part.Throws = c.Seg->M.Spans;
            for (auto& row : c.Part.Throws)
            {
                for (auto& span : row)
                    span = {c.Seg->SiteStart + span.first, c.Seg->SiteStart + span.second};
            }
        }
        beat += c.Part.Beats;
        pOut->Parts.push_back(c.Part);
        for (int j = 0; j < J; j++)
        {
            for (const std::string& token : c.Tokens[j])
            {
                if (!rows[j].empty() && kind != KIND_SOLO_SYNC)
                    rows[j] += ' ';
                rows[j] += token;
            }
        }
    }
    pOut->Beats = beat;
    if ((kind == KIND_BARS && beat > PASSING_MAX_TOKENS) || beat > MAX_SOLO_BEATS)
    {
        pOut->Error = "the routine is too long";
        return false;
    }
    if (kind == KIND_BARS)
    {
        pOut->Site = "<";
        for (int j = 0; j < J; j++)
            pOut->Site += (j > 0 ? "|" : "") + rows[j];
        pOut->Site += ">";
    }
    else
        pOut->Site = rows[0];

    std::vector<char> text(pOut->Site.begin(), pOut->Site.end());
    text.push_back('\0');
    if (!JSValidator::validateJSPattern(text.data()))
    {
        pOut->Error = "the routine does not juggle as written";
        return false;
    }

    if (styled)
    {
        for (const Chunk& c : chunks)
        {
            std::vector<signed char> rowsOf;
            if (!StyleRows(*c.Seg, &rowsOf, &pOut->Error))
                return false;
            int n = (int) rowsOf.size() / 4;
            for (int k = 0; k < c.Part.Beats; k++)
            {
                int r = ((c.StyleBeat + k) % n + n) % n;
                pOut->Style.insert(pOut->Style.end(), rowsOf.begin() + r * 4, rowsOf.begin() + r * 4 + 4);
            }
        }
    }
    return true;
}

/* The segments of t[start, stop): its site with any Juggling Lab repeats split out, its style and
 * count */
bool ReadSegment(const std::string& t, const std::string& kinds, int start, int stop, int sepStart, int sepStop,
    std::vector<Segment>* pSegs, std::string* pError)
{
    Trim(t, &start, &stop);
    if (start == stop)
    {
        *pError = "a '>' needs a pattern on each side";
        return false;
    }
    int siteStop = stop, count = 0;
    int c = CountStart(t, start, stop);
    if (c >= 0)
    {
        count = atoi(t.substr(c + 1, stop - c - 1).c_str());
        if (count < 1 || count > 999)
        {
            *pError = "a count is from x1 to x999";
            return false;
        }
        siteStop = c;
        Trim(t, &start, &siteStop);
    }
    std::string style;
    for (int i = start; i < siteStop; i++)
    {
        if (t[i] != '{' && t[i] != '}')
            continue;
        int close = (int) t.find('}', i);
        if (t[i] == '}' || kinds[i] != 'T' || !style.empty() || close >= siteStop)
        {
            *pError = "a style goes in braces after the pattern: 3 {Mills Mess} x4";
            return false;
        }
        int a = i + 1, b = close;
        Trim(t, &a, &b);
        style = t.substr(a, b - a);
        int rest = close + 1;
        Trim(t, &rest, &siteStop);
        if (rest != siteStop || style.empty())
        {
            *pError = "a style goes in braces after the pattern: 3 {Mills Mess} x4";
            return false;
        }
        siteStop = i;
        Trim(t, &start, &siteStop);
        break;
    }
    if (start == siteStop)
    {
        *pError = "a count or style needs a pattern";
        return false;
    }

    if (!HasRepeat(t, kinds, start, siteStop))
    {
        Segment seg;
        seg.Site = t.substr(start, siteStop - start);
        seg.Count = count;
        seg.Style = style;
        seg.TextStart = start;
        seg.TextStop = stop;
        seg.SiteStart = start;
        seg.SepStart = sepStart;
        seg.SepStop = sepStop;
        pSegs->push_back(seg);
        return true;
    }
    if (count > 0)
    {
        *pError = "a segment with (…^n) repeats takes no count";
        return false;
    }
    /* runs of throws as written, and the repeats */
    int i = start, runStart = start;
    bool first = true;
    auto addRun = [&](int a, int b, int n) {
        Trim(t, &a, &b);
        if (a == b)
            return;
        Segment seg;
        seg.Site = t.substr(a, b - a);
        seg.Count = n;
        seg.Style = style;
        seg.TextStart = a;
        seg.TextStop = b;
        seg.SiteStart = a;
        seg.SepStart = first ? sepStart : a;
        seg.SepStop = first ? sepStop : a;
        pSegs->push_back(seg);
        first = false;
    };
    while (i < siteStop)
    {
        int close, repeatStop, n;
        if (t[i] == '(' && kinds[i] == 'T' && ReadRepeat(t, kinds, i, &close, &repeatStop, &n))
        {
            addRun(runStart, i, 0);
            int a = i + 1, b = repeatStop;
            Trim(t, &a, &b);
            if (a == b || n < 1 || n > 999)
            {
                *pError = "a repeat is (<pattern>^<n>), n from 1 to 999";
                return false;
            }
            Segment seg;
            seg.Site = t.substr(a, b - a);
            seg.Count = n;
            seg.Style = style;
            seg.TextStart = i;
            seg.TextStop = close + 1;
            seg.SiteStart = a;
            seg.SepStart = first ? sepStart : i;
            seg.SepStop = first ? sepStop : i;
            pSegs->push_back(seg);
            first = false;
            i = close + 1;
            runStart = i;
        }
        else
            i++;
    }
    addRun(runStart, siteStop, 0);
    return true;
}

bool ReadSegments(const std::string& t, std::vector<Segment>* pSegs, std::string* pError)
{
    std::string kinds = Classify(t);
    if (kinds.empty())
    {
        *pError = "the brackets do not match";
        return false;
    }
    int start = 0, sepStart = 0, sepStop = 0;
    for (int i = 0; i <= (int) t.size(); i++)
    {
        if (i < (int) t.size() && kinds[i] != 'S')
            continue;
        if (!ReadSegment(t, kinds, start, i, sepStart, sepStop, pSegs, pError))
            return false;
        start = i + 1;
        sepStart = i;
        sepStop = i + 1;
    }
    for (Segment& seg : *pSegs)
    {
        if (!BuildModel(seg.Site, &seg.M, pError))
            return false;
    }
    return true;
}

/* The formation after Text's throws, from its '@' to its last character ("" for none) */
std::string FormationOf(const std::string& Text)
{
    size_t At = FormationStart(Text.c_str()), Stop = Text.find_last_not_of(" \t\r\n");
    return At < Text.size() ? Text.substr(At, Stop + 1 - At) : std::string();
}

/* Text's throws, without the formation after them */
std::string ThrowsOf(const std::string& Text)
{
    return Text.substr(0, FormationStart(Text.c_str()));
}

}  // namespace

bool PartThrow(const RoutinePart& Part, int Beat, int J, int* pStart, int* pStop)
{
    if (Beat < Part.Beat || Beat >= Part.Beat + Part.Beats || J < 0 || J >= (int) Part.Throws.size() ||
        Part.Throws[J].empty())
        return false;
    int n = (int) Part.Throws[J].size();
    const std::pair<int, int>& span = Part.Throws[J][(Beat - Part.Beat + Part.Phase) % n];
    *pStart = span.first;
    *pStop = span.second;
    return true;
}

bool IsRoutine(const char* Text)
{
    if (Text == NULL)
        return false;
    std::string t = ThrowsOf(Text);
    std::string kinds = Classify(t);
    if (kinds.empty())
        return t.find('{') != std::string::npos || t.find('}') != std::string::npos;
    for (size_t i = 0; i < t.size(); i++)
    {
        if (kinds[i] == 'S' || t[i] == '{' || t[i] == '}')
            return true;
    }
    int start = 0, stop = (int) t.size();
    Trim(t, &start, &stop);
    return CountStart(t, start, stop) >= 0 || HasRepeat(t, kinds, start, stop);
}

bool ExpandRoutine(const char* Text, Routine* pOut)
{
    *pOut = Routine();
    std::vector<Segment> segs;
    if (Text == NULL || !ReadSegments(ThrowsOf(Text), &segs, &pOut->Error))
        return false;

    /* the loop starts with the first segment juggled round, or one of its own if none is */
    size_t anchor = 0;
    while (anchor < segs.size() && segs[anchor].Count == 0)
        anchor++;
    if (anchor == segs.size())
    {
        int H = 2;
        for (const Segment& seg : segs)
            H = Larger(H, seg.M.MaxBeats + 3);
        anchor = 0;
        while (anchor < segs.size() && (segs[anchor].M.kind == KIND_SOLO_SYNC || !Periodic(segs[anchor].M, H)))
            anchor++;
        if (anchor == segs.size())
            anchor = 0;
    }
    std::rotate(segs.begin(), segs.begin() + anchor, segs.end());
    if (!Plan(segs, 0, false, pOut))
        return false;
    std::string formation = FormationOf(Text);
    if (!formation.empty())
        pOut->Site += " " + formation;
    return true;
}

bool ExpandChange(const char* From, int FromBeat, const char* To, Routine* pOut)
{
    *pOut = Routine();
    std::vector<Segment> segs(2);
    std::string formation = FormationOf(To);
    if (FormationOf(From) != formation)
    {
        pOut->Error = "the jugglers stand elsewhere";
        return false;
    }
    if (!formation.empty())
    {
        /* jugglers on the move are somewhere else on every beat */
        int len, moves = 0;
        PASSING_LAYOUT layout;
        EXT_SITE_INFO* ext = ParsePatternEx(To, &len, &layout);
        for (int j = 0; ext != NULL && j < layout.Jugglers; j++)
            moves |= layout.Track.Keys[j] > 1;
        free(ext);
        if (moves)
        {
            pOut->Error = "the jugglers move";
            return false;
        }
    }
    segs[0].Site = ThrowsOf(From);
    segs[1].Site = ThrowsOf(To);
    for (Segment& seg : segs)
    {
        seg.TextStop = (int) seg.Site.size();
        if (!BuildModel(seg.Site, &seg.M, &pOut->Error))
            return false;
        if (seg.M.kind == KIND_SOLO_SYNC)
        {
            pOut->Error = "sync patterns are juggled as written";
            return false;
        }
        /* round often enough for everything in the air to be its own throws, and once more */
        int cycles = (seg.M.MaxBeats + seg.M.N) / seg.M.N + 1;
        seg.Count = &seg == &segs[0] ? 2 * ((cycles + 1) / 2) : cycles;
    }
    const Model& to = segs[1].M;
    if (!Plan(segs, FromBeat % segs[0].M.N, true, pOut))
        return false;
    if (!formation.empty())
        pOut->Site += " " + formation;
    for (const RoutinePart& part : pOut->Parts)
    {
        if (!part.Transition && part.Beat > 0)
        {
            int settle = (to.MaxBeats + to.N) / to.N;
            pOut->Started = part.Beat;
            pOut->Settled = part.Beat + settle * to.N;
            pOut->SettledBeat = part.Phase;
            pOut->SettledPeriod = to.N;
            break;
        }
    }
    return pOut->Settled >= 0;
}

bool ChangeStyle(const Routine& Change, const std::vector<signed char>& From, int FromShift,
    const std::vector<signed char>& To, int ToShift, std::vector<signed char>* pRows)
{
    std::vector<signed char> own(JS_STYLE_MAX_ROWS * 4);
    if (JugglingStyleOf(Change.Site.c_str(), own.data(), JS_STYLE_MAX_ROWS) < Change.Beats)
        return false;
    pRows->assign(own.begin(), own.begin() + Change.Beats * 4);
    for (size_t i = 0; i < Change.Parts.size(); i++)
    {
        const RoutinePart& part = Change.Parts[i];
        bool from = i == 0;
        const std::vector<signed char>& rows = from ? From : To;
        int n = (int) rows.size() / 4, shift = from ? FromShift : ToShift;
        if ((!from && part.Transition) || n == 0)
            continue;
        for (int b = part.Beat; b < part.Beat + part.Beats; b++)
        {
            int r = ((b + shift) % n + n) % n;
            std::copy(rows.begin() + r * 4, rows.begin() + r * 4 + 4, pRows->begin() + b * 4);
        }
    }
    return true;
}

void SetRoutineStyle(const char* Name, const signed char* Data, int Rows)
{
    if (Name == NULL || Data == NULL || Rows <= 0)
        return;
    Styles()[Name].assign(Data, Data + Rows * 4);
}
