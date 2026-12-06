// Routines: no pattern reads as a routine and no routine as a pattern, routines expand with the throws between
// their segments, and changes from one pattern into another keep the hands
#include "library_json.h"
#include "routine.h"
#include "jugglesaver.h"
#include "js_validator.h"
#include "validator.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond, ...)                                    \
    do {                                                    \
        if (!(cond)) {                                      \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);     \
            printf(__VA_ARGS__);                            \
            printf("\n");                                   \
            failures++;                                     \
        }                                                   \
    } while (0)

static PATTERN_INFO* juggle(const std::string& site, const std::vector<signed char>& style) {
    int len;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(site.c_str(), &len, &layout);
    PATTERN_INFO* p = new PATTERN_INFO;
    SetJugglingStyle(style.data(), (int) style.size() / 4);
    InitPatternInfoEx(p, NULL, ext, len, &layout);
    SetJugglingStyle(NULL, 0);
    free(ext);
    return p;
}

// How far apart the hands of two patterns are at most, over [aFrom, aFrom + slots) in a and the same in b from bFrom
static float handsApart(PATTERN_INFO* a, float aFrom, PATTERN_INFO* b, float bFrom, float slots) {
    float most = 0.0f;
    for (float t = 0.0f; t < slots; t += 0.125f) {
        for (int h = 0; h < 2; h++) {
            POS p, q;
            GetHandPositionEx(a, h, aFrom + t, &p);
            GetHandPositionEx(b, h, bFrom + t, &q);
            float d = sqrtf((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y) + (p.z - q.z) * (p.z - q.z));
            if (d > most) most = d;
        }
    }
    return most;
}

static bool isPattern(const std::string& site) {
    std::vector<char> text(site.begin(), site.end());
    text.push_back('\0');
    JML_CHAR* expanded = JMSiteValidator::expandShorthand(text.data());
    char* s = expanded != NULL ? expanded : text.data();
    bool ok = JMSiteValidator::validateSite(s) || JSValidator::validateJSPattern(s);
    delete[] expanded;
    return ok;
}

// A routine and what it expands to ("" when it is not a valid one)
struct Expansion {
    const char* text;
    const char* site;
};

static const Expansion kExpansions[] = {
    {"3 x4 > 441 x2", "3 3 3 3 4 4 1 4 4 1"},
    {"3 x3 > 51 x2", "3 3 3 4 5 1 5 1 2"},
    {"(3^4)(531^2)", "3 3 3 3 5 3 1 5 3 1"},
    {"3 x2 > 3B x2", "3 3 3B 3B"},
    {"5c*2 x2 > 5c*0 x2", "5c*2 5c*2 5c*0 5c*0"},
    {"<3p 3|3p 3> x2 > <3p 3 3 3|3p 3 3 3>", "<3p 3 3p 3 3p 3 3 3|3p 3 3p 3 3p 3 3 3>"},
    {"(4,4) x2 > (4x,4x) x2", "(4,4)(4,4)(4x,4x)(4x,4x)"},
    {"3 x4 > 5 x2", ""},       // different objects
    {"3 x4 >", ""},            // nothing after the '>'
    {"3 {Nothing} x4", ""},    // no such style
    {"3 x4 > <3p 3|3p 3>", ""},  // solo and passing
};

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: routine_test <library dir>\n");
        return 2;
    }
    Library library = readLibrary(argv[1]);
    for (const auto& style : library.styles)
        SetRoutineStyle(style.first.c_str(), style.second.data(), (int) style.second.size() / 4);
    for (const std::string& error : library.errors) CHECK(false, "%s", error.c_str());
    int sites = 0, routines = 0;
    for (const LibraryPattern& p : library.patterns) {
        for (const LibraryVersion* v : {&p.jm, &p.js}) {
            if (v->site.empty()) continue;
            if (IsRoutine(v->site.c_str())) {
                Routine r;
                routines++;
                CHECK(ExpandRoutine(v->site.c_str(), &r), "%s: %s does not expand: %s", p.id.c_str(), v->site.c_str(),
                      r.Error.c_str());
                CHECK(!isPattern(v->site), "%s: the routine %s reads as a pattern", p.id.c_str(), v->site.c_str());
            } else {
                sites++;
                CHECK(isPattern(v->site), "%s: %s is not a pattern", p.id.c_str(), v->site.c_str());
            }
        }
    }

    for (const Expansion& e : kExpansions) {
        Routine r;
        bool ok = IsRoutine(e.text) && ExpandRoutine(e.text, &r);
        if (*e.site == '\0')
            CHECK(!ok, "%s expands to %s", e.text, r.Site.c_str());
        else
            CHECK(ok && r.Site == e.site, "%s expands to %s, not %s (%s)", e.text, r.Site.c_str(), e.site, r.Error.c_str());
    }
    {
        Routine r;
        CHECK(ExpandRoutine("3 x6 > 3 {Mills Mess} x6", &r) && r.Style.size() == 12 * 4,
              "a styled routine has a style row a beat");
    }

    // A formation is the whole routine's, and a change keeps the jugglers where they stand
    {
        Routine r;
        const char* text = "<3p 3|3p 3> x2 > <3p 3 3 3|3p 3 3 3> @line";
        CHECK(IsRoutine(text) && ExpandRoutine(text, &r) && r.Site == "<3p 3 3p 3 3p 3 3 3|3p 3 3p 3 3p 3 3 3> @line",
              "%s expands to %s", text, r.Site.c_str());
        CHECK(!IsRoutine("<3p 3|3p 3> @line"), "a pattern in a formation is not a routine");
        CHECK(ExpandChange("<3p 3|3p 3> @line", 0, "<3p 3 3 3|3p 3 3 3> @line", &r) &&
                  r.Site.size() > 6 && r.Site.compare(r.Site.size() - 6, 6, " @line") == 0,
              "a change in one formation stays in it: %s", r.Site.c_str());
        CHECK(!ExpandChange("<3p 3|3p 3>", 0, "<3p 3 3 3|3p 3 3 3> @line", &r), "a change into another formation");
        const char* moving = "<3p 3|3p 3> @body=(90).|(270,-125)...(270,-200)...";
        CHECK(!ExpandChange(moving, 0, moving, &r), "a change while the jugglers move");
    }

    // A change starts with the old pattern on the right hand and lands on the new one's own hands
    const char* changes[][2] = {{"3", "441"}, {"531", "51"}, {"441", "3"}, {"<3p 3|3p 3>", "<3p 3 3 3|3p 3 3 3>"}};
    for (auto& c : changes) {
        for (int beat = 0; beat < 12; beat += 2) {
            Routine r;
            bool ok = ExpandChange(c[0], beat, c[1], &r);
            CHECK(ok, "no change from %s at %d into %s: %s", c[0], beat, c[1], r.Error.c_str());
            if (!ok) continue;
            CHECK(r.Parts[0].Beats % 2 == 0, "%s into %s: the old pattern takes an odd number of beats", c[0], c[1]);
            CHECK(r.Settled > 0 && r.Settled < r.Beats, "%s into %s: settles at %d of %d", c[0], c[1], r.Settled,
                  r.Beats);
            CHECK(r.SettledPeriod % 2 != 0 || (r.Settled - r.SettledBeat) % 2 == 0,
                  "%s into %s: the new pattern's beats are on the other hands", c[0], c[1]);
        }
    }

    // Juggling into a styled pattern, the change ends juggling it as it is on its own: its style rows
    // on its beats, and an odd change on the hands it is juggled with in both its cycles
    const char* styled[][2] = {{"3", "3 x6 > 3 {Mills Mess} x6"}, {"51", "3 x6 > 3 {Mills Mess} x6"},
                               {"51", "3 x4 > 3 {Shower} x3"}};
    for (auto& c : styled) {
        Routine to;
        if (!ExpandRoutine(c[1], &to)) {
            CHECK(false, "%s does not expand", c[1]);
            continue;
        }
        for (int start = 8; start < 12; start += 2) {
            Routine change;
            if (!ExpandChange(c[0], start, to.Site.c_str(), &change)) {
                CHECK(false, "no change from %s into %s", c[0], c[1]);
                continue;
            }
            int beat = change.SettledBeat;
            PATTERN_INFO* toInfo = juggle(to.Site, to.Style);
            while (beat < PatternStartTime(toInfo) || (beat - change.Settled) % 2 != 0) beat += change.SettledPeriod;
            std::vector<signed char> rows;
            CHECK(ChangeStyle(change, std::vector<signed char>(), start - change.Parts[0].Beats, to.Style,
                              beat - change.Settled, &rows) && (int) rows.size() == change.Beats * 4,
                  "%s into %s: no style rows for the change", c[0], c[1]);
            PATTERN_INFO* through = juggle(change.Site, rows);
            // the last beats before it settles, as it is first juggled and a hand cycle (two of its own) on
            for (int cycle = 0; cycle < 2; cycle++) {
                float at = (float) (change.Settled - 3 + 2 * cycle * change.Beats);
                PATTERN_INFO* own = juggle(to.Site, to.Style);
                float apart = handsApart(through, at, own, (float) (beat - 3), 3.0f);
                ReleasePatternInfo(own);
                delete own;
                CHECK(apart < 0.01f, "%s into %s from %d: the hands are %.2f apart in cycle %d", c[0], c[1], start,
                      apart, cycle);
            }
            ReleasePatternInfo(through);
            delete through;
            ReleasePatternInfo(toInfo);
            delete toInfo;
        }
    }

    printf("routine tests: %d library sites, %d library routines, %d failure(s)\n", sites, routines, failures);
    return failures == 0 ? 0 : 1;
}
