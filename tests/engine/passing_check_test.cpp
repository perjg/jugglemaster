// The passing checker (passing_check.h, jm_check_passing) against the library, the generator and the engines.
#include "jm_capi.h"
#include "generator.h"
#include "library_json.h"
#include "passing_check.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond, ...)                                     \
    do {                                                     \
        if (!(cond)) {                                       \
            printf("FAIL ");                                 \
            printf(__VA_ARGS__);                             \
            printf("\n");                                    \
            failures++;                                      \
        }                                                    \
    } while (0)

static PassingCheck check(const std::string& site) {
    PassingCheck c;
    CheckPassing(site.c_str(), &c);
    return c;
}

static bool passes(const std::string& site) {
    PassingCheck c = check(site);
    return c.readable && c.problems.empty();
}

static bool has(const PassingCheck& c, const char* kind, int juggler, int beat) {
    for (const PassingProblem& p : c.problems)
        if (p.kind == kind && p.juggler == juggler && p.beat == beat) return true;
    return false;
}

static std::string describe(const PassingCheck& c) {
    std::string s;
    for (const PassingProblem& p : c.problems)
        s += " " + p.kind + "(" + std::to_string(p.juggler) + "," + std::to_string(p.beat) + ")";
    return s.empty() ? " none" : s;
}

// The site with the single throw at [start, stop) given a value, a pass and a cross ("3pc" -> "4xpc")
static std::string rewrite(const std::string& site, const PassingCheckBeat& beat, int value, bool pass, bool cross) {
    std::string text = site.substr(beat.start, beat.stop - beat.start);
    size_t i = 0;
    if (i < text.size() && isupper((unsigned char)text[i])) i++;
    else
        while (i < text.size() && isdigit((unsigned char)text[i])) i++;
    if (i < text.size() && text[i] == 'x') i++;
    std::string target;
    if (i < text.size() && text[i] == 'p') {
        size_t at = ++i;
        while (i < text.size() && isdigit((unsigned char)text[i])) i++;
        target = text.substr(at, i - at);
    }
    std::string out(1, (char)(value < 10 ? '0' + value : 'A' + value - 10));
    if (cross) out += "x";
    if (pass) out += "p" + target;
    out += text.substr(i);
    return site.substr(0, beat.start) + out + site.substr(beat.stop);
}

// Single throws changed by a beat, a pass or a cross: the checks never refuse what an engine juggles
static void changedThrows(const std::string& site, int* tried, int* missed) {
    PassingCheck c = check(site);
    for (const PassingCheckRow& row : c.rows) {
        if (row.sync) continue;
        for (const PassingCheckBeat& beat : row.beats) {
            std::string text = site.substr(beat.start, beat.stop - beat.start);
            if (text[0] == '[') continue;
            int value = beat.throws.empty() ? 0 : beat.throws[0].value;
            bool pass = text.find('p') != std::string::npos, cross = text.find('x') != std::string::npos;
            std::vector<std::string> variants = {rewrite(site, beat, value + 1, pass, cross),
                                                 rewrite(site, beat, value, !pass, cross),
                                                 rewrite(site, beat, value, pass, !cross)};
            if (value > 0) variants.push_back(rewrite(site, beat, value - 1, pass, cross));
            for (const std::string& v : variants) {
                PassingCheck changed = check(v);
                if (!changed.readable) continue;
                bool ok = changed.problems.empty(), valid = jm_is_valid_pattern(v.c_str()) != 0;
                (*tried)++;
                // the checks miss what only the engine's layout refuses; they must never refuse what it juggles
                CHECK(ok || !valid, "%s juggles, but the checks say%s", v.c_str(), describe(changed).c_str());
                if (ok && !valid) {
                    (*missed)++;
                    if (*missed <= 10) printf("note: the checks pass %s, which no engine juggles\n", v.c_str());
                }
            }
        }
    }
}

// A "J<n>:" site with each single throw a slot longer or shorter: the checks agree with the engine
static void changedSlots(const std::string& site, int* tried) {
    PassingCheck c = check(site);
    for (const PassingCheckRow& row : c.rows) {
        for (const PassingCheckBeat& beat : row.beats) {
            if (site[beat.start] == '[') continue;
            int value = beat.throws.empty() ? 0 : beat.throws[0].value;
            for (int v : {value - 1, value + 1}) {
                if (v < 0 || v > 35) continue;
                std::string changed = site.substr(0, beat.start) + (char)(v < 10 ? '0' + v : 'A' + v - 10) +
                                      site.substr(beat.start + 1);
                PassingCheck cc = check(changed);
                if (!cc.readable) continue;
                (*tried)++;
                bool ok = cc.problems.empty(), valid = jm_is_valid_pattern(changed.c_str()) != 0;
                CHECK(ok == valid, "%s: the checks say%s, the engine %s", changed.c_str(), describe(cc).c_str(),
                      valid ? "juggles it" : "does not");
            }
        }
    }
}

static void library(const std::string& dir) {
    Library lib = readLibrary(dir);
    int sites = 0, tried = 0, missed = 0, interleaved = 0, slotsTried = 0;
    for (const LibraryPattern& p : lib.patterns) {
        if (!p.hasJs) continue;
        std::vector<std::string> all = {p.js.site};
        for (const auto& s : p.js.sites) all.push_back(s.second);
        for (const std::string& site : all) {
            PassingCheck c = check(site);
            if (c.interleaved) {
                interleaved++;
                CHECK(c.readable && c.problems.empty(), "%s: %s fails:%s", p.id.c_str(), site.c_str(),
                      describe(c).c_str());
                CHECK((int)(c.objects + 0.5) == jm_get_object_count(site.c_str()),
                      "%s: %s has %g objects, the engine counts %d", p.id.c_str(), site.c_str(), c.objects,
                      jm_get_object_count(site.c_str()));
                changedSlots(site, &slotsTried);
                continue;
            }
            if (!c.bars) continue;
            sites++;
            CHECK(c.readable && c.problems.empty(), "%s: %s fails:%s", p.id.c_str(), site.c_str(),
                  describe(c).c_str());
            CHECK((int)(c.objects + 0.5) == jm_get_object_count(site.c_str()), "%s: %s has %g objects, the engine counts %d",
                  p.id.c_str(), site.c_str(), c.objects, jm_get_object_count(site.c_str()));
            changedThrows(site, &tried, &missed);
        }
    }
    CHECK(sites > 20, "only %d bars sites in the library", sites);
    CHECK(interleaved > 10, "only %d J<n>: sites in the library", interleaved);
    printf("passing_check: %d library sites, %d changed throws, %d passed that no engine juggles; %d J<n>: sites, "
           "%d changed throws\n", sites, tried, missed, interleaved, slotsTried);
    CHECK(missed * 50 <= tried, "the checks pass too many patterns no engine juggles: %d of %d", missed, tried);
}

static void generated() {
    for (int objects = 4; objects <= 6; objects++) {
        std::string json = jm_generate(GEN_PASSING, objects, 3, 6, 1, GEN_BOUNCE_NONE, GEN_PRIME, 1000);
        const char* tag = "\"site\":\"";
        int count = 0;
        for (size_t at = json.find(tag); at != std::string::npos; at = json.find(tag, at)) {
            at += strlen(tag);
            std::string site = json.substr(at, json.find('"', at) - at);
            PassingCheck c = check(site);
            CHECK(c.readable && c.problems.empty(), "generated %s fails:%s", site.c_str(), describe(c).c_str());
            count++;
        }
        CHECK(count > 0, "no passing patterns for %d objects", objects);
    }
}

static void examples() {
    CHECK(has(check("<2pB|3pB>"), "bounce", 0, 0), "short bounce from A");
    CHECK(has(check("<3pB|2pB>"), "bounce", 1, 0), "short bounce from B");
    CHECK(check("<3pB|3pB>").problems.empty(), "three beats allow a bounce");
    PassingCheck c = check("<3p 3 3|3p 3 3>");
    CHECK(c.readable && c.problems.empty() && c.jugglers == 2 && c.objects == 6, "<3p 3 3|3p 3 3>:%s",
          describe(c).c_str());
    CHECK(c.rows[0].beats[0].throws[0].to == 1 && c.rows[0].beats[0].throws[0].landBeat == 0 &&
              c.rows[0].beats[0].throws[0].landHand == 1,
          "the first pass lands in B's left hand on beat 3, which is B's first beat again");

    // A passes on beat 1, B keeps its object: two land in B's left hand on beat 4, none in A's
    c = check("<3p 3|3 3>");
    CHECK(has(c, "collide", 1, 1) && has(c, "empty", 0, 1), "<3p 3|3 3>:%s", describe(c).c_str());

    c = check("<6xp 3 3|3p 3 3>");
    const PassingCheckThrow& crossed = c.rows[0].beats[0].throws[0];
    CHECK(!crossed.caught && crossed.landHand == 1 && crossed.landBeat == 0,
          "6xp from A's right arrives at B's left on B's first beat, when B's right throws");

    c = check("<3xp 3|3xp 3>");
    CHECK(has(c, "offbeat", 0, 0) && has(c, "offbeat", 1, 0), "<3xp 3|3xp 3>:%s", describe(c).c_str());

    c = check("<3p1 3|3p 3>");
    CHECK(has(c, "self", 0, 0), "<3p1 3|3p 3>:%s", describe(c).c_str());

    c = check("<3p 3 3|Ip 3 3>");
    CHECK(c.problems.empty() && jm_is_valid_pattern("<3p 3 3|Ip 3 3>"), "a long pass the engine juggles:%s",
          describe(c).c_str());
    CHECK(has(check("<I 3 3|3 3 3>"), "high", 0, 0), "a self throw too long for the engine");

    c = check("<4p 0p 2|3 3 3>");
    CHECK(has(c, "zero", 0, 1), "<4p 0p 2|3 3 3>:%s", describe(c).c_str());

    c = check("<3p 1p 2|3 3 3>");
    CHECK(has(c, "short", 0, 1), "<3p 1p 2|3 3 3>:%s", describe(c).c_str());
    CHECK(!check("<3p 3|3p 3> x4 > <3p|3p> x8").bars, "a routine has no grid");

    c = check("<R3p 3 L3|3p 3 3>");
    CHECK(has(c, "hands", 0, -1), "<R3p 3 L3|3p 3 3>:%s", describe(c).c_str());

    c = check("<3p 3|3p 3> @line");
    CHECK(c.readable && c.problems.empty(), "a formation after the bars:%s", describe(c).c_str());

    c = check("<3p3 3|3p 3>");
    CHECK(c.bars && !c.readable, "a pass to a juggler who is not there cannot be read");
    CHECK(!check("4.5p 3 3").bars && !check("531").bars, "only the bars notation has a grid");

    // J2:633: A throws 6 3 3 on slots 0 2 4, B 3 6 3 on slots 1 3 5; odd throws are passes
    c = check("J2:633");
    CHECK(c.interleaved && c.readable && c.problems.empty() && c.jugglers == 2 && c.period == 3 && c.objects == 4,
          "J2:633:%s", describe(c).c_str());
    CHECK(c.rows[1].beats[1].throws[0].value == 6 && c.rows[1].beats[1].start == 3 && c.rows[0].beats[1].start == 5,
          "J2:633: B's second beat is the 6, A's the last 3");
    const PassingCheckThrow& pass = c.rows[0].beats[1].throws[0];
    CHECK(pass.to == 1 && pass.landBeat == 2 && pass.landHand == 0 && pass.caught,
          "J2:633: A's 3 from slot 2 lands on slot 5, B's third beat, in B's right hand");
    c = check("J2:9c6c6c");
    CHECK(c.interleaved && c.problems.empty() && c.rows[0].beats[0].stop == 5, "J2:9c6c6c:%s", describe(c).c_str());
    c = check("J2:634");
    CHECK(c.interleaved && has(c, "collide", 1, 1), "J2:634:%s", describe(c).c_str());
    // A's 7 lands on slot 7 with A's 3 from slot 4, in B's left hand: the problem names the hand the throw lands in
    c = check("J2:733633");
    CHECK(c.problems.size() == 2 && has(c, "collide", 1, 0) && c.problems[0].hand == 1 &&
              c.rows[0].beats[0].throws[0].landHand == 1,
          "J2:733633:%s", describe(c).c_str());
    CHECK(!check("J1:3").readable && !check("J2:3 x").readable, "J1: and unreadable sites have no grid");

    std::string json = jm_check_passing("<3p 3|3 3>");
    CHECK(json.find("\"kind\":\"collide\"") != std::string::npos, "jm_check_passing: %s", json.c_str());
}

int main(int argc, char** argv) {
    examples();
    generated();
    if (argc > 1) library(argv[1]);
    if (failures) {
        printf("passing_check_test: %d failures\n", failures);
        return 1;
    }
    printf("passing_check_test: ok\n");
    return 0;
}
