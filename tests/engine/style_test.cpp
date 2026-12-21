// JuggleMaster styles in the JuggleSaver engine
#include "library_json.h"
#include "jugglesaver.h"
#include "js_validator.h"
#include "jmlib.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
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

typedef std::vector<signed char> Style;

// a JuggleMaster style unit in JuggleSaver units, across and up (engine.cpp)
static const float Unit = 0.24f, UnitY = 0.34f;

struct Pattern {
    PATTERN_INFO info;
    bool ok;
    Pattern(const char* site, const Style& style) {
        int len = 0;
        PASSING_LAYOUT layout;
        EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
        ok = ext != NULL;
        if (!ok) return;
        SetJugglingStyle(style.empty() ? NULL : style.data(), (int)style.size() / 4);
        srand(1);
        InitPatternInfoEx(&info, NULL, ext, len, &layout);
        SetJugglingStyle(NULL, 0);
        free(ext);
    }
    ~Pattern() { if (ok) ReleasePatternInfo(&info); }
};

static float dist(const POS& a, const POS& b) {
    return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

// Throws leave and land where the style's row for that beat puts the hand (rows per juggler, own frame)
static void testPositions(const char* site, const Style& style) {
    Pattern p(site, style);
    CHECK(p.ok, "%s parses", site);
    if (!p.ok) return;
    int J = p.info.Jugglers, rows = (int)style.size() / 4;
    CHECK(p.info.ThrowLen % (J * rows) == 0, "%s: %d throws are whole style cycles of %d", site,
          p.info.ThrowLen, J * rows);
    // in sync patterns JuggleMaster gives each pair's second throw the first row
    bool sync = false;
    for (int h = 0; h < 2 * J; h++) sync |= p.info.HandShift[h] != 0;
    auto row = [&](int slot) { return ((sync ? (slot / J) ^ 1 : slot / J) % rows) * 4; };
    for (int s = 0; s < p.info.ThrowLen; s++) {
        const THROW_INFO* t = &p.info.pThrowInfo[s];
        if (t->TimeInAir == 0) continue;
        int side = (s % (2 * J)) / J, land = s + t->TimeInAir, landSide = (land % (2 * J)) / J;
        const signed char* from = &style[row(s) + 2];
        const signed char* to = &style[row(land)];
        POS f = t->FromPos, c = t->ToPos;
        if (J > 1) {
            WorldToJuggler(&p.info, s % J, &f, &f);
            WorldToJuggler(&p.info, land % J, &c, &c);
        }
        float fx = (side ? 1.0f : -1.0f) * Unit * from[0], cx = (landSide ? 1.0f : -1.0f) * Unit * to[0];
        // passes keep to the thrower's right and are spread apart a little
        float slack = J > 1 ? 0.6f : 0.01f;
        CHECK(fabsf(f.x - fx) < slack && fabsf(f.y - UnitY * from[1]) < 0.01f, "%s: throw %d leaves from %g,%g, not %g,%g",
              site, s, f.x, f.y, fx, UnitY * from[1]);
        CHECK(fabsf(c.x - cx) < slack && fabsf(c.y - (UnitY * to[1] - 0.5f)) < 0.01f, "%s: throw %d lands at %g,%g, not %g,%g",
              site, s, c.x, c.y, cx, UnitY * to[1] - 0.5f);
    }
}

// A hand that holds on a beat (a 2) goes through the style's places for it too: where the beat's row
// throws, then where the next row catches (or where the site places the hold, without a style).
// Returns the number of holds.
static int testHolds(const char* site, const Style& style) {
    Pattern p(site, style);
    if (!p.ok || p.info.Jugglers != 1) return 0;
    // a multiplex keeps its holds within its carries
    if (p.info.Throws != p.info.ThrowLen) return 0;
    int holds = 0;
    const float cycle = 20.0f * p.info.ThrowLen;
    for (int s = 0; s < p.info.ThrowLen; s++) {
        const THROW_INFO* t = &p.info.pThrowInfo[s];
        if (t->TimeInAir != 2) continue;
        holds++;
        // sync hands throw off the beat
        float at = cycle + s + p.info.HandShift[s % 2];
        POS start, end;
        GetHandPositionEx(&p.info, s % 2, at, &start);
        GetHandPositionEx(&p.info, s % 2, at + 2 - p.info.CarryTime, &end);
        CHECK(dist(start, t->FromPos) < 0.01f, "%s: the hold on %d starts at %g,%g, not %g,%g", site, s, start.x,
              start.y, t->FromPos.x, t->FromPos.y);
        CHECK(dist(end, t->ToPos) < 0.01f, "%s: the hold on %d ends at %g,%g, not %g,%g", site, s, end.x, end.y,
              t->ToPos.x, t->ToPos.y);
    }
    return holds;
}

// Hands and objects move without jumps, and a style keeps the same objects as JuggleSaver's own throws
static float worstJump(const char* site, const Style& style) {
    Pattern p(site, style), plain(site, Style());
    if (!p.ok) return 1e9f;
    CHECK(p.info.Objects == plain.info.Objects, "%s: %d objects with the style, %d without", site,
          p.info.Objects, plain.info.Objects);
    const float dt = 0.002f;
    const int steps = (int)(p.info.ThrowLen * 2 / dt);
    float worst = 0.0f;
    for (int h = 0; h < 2 * p.info.Jugglers; h++) {
        POS prev;
        GetHandPositionEx(&p.info, h, 50.0f, &prev);
        for (int k = 1; k < steps; k++) {
            POS pos;
            GetHandPositionEx(&p.info, h, 50.0f + k * dt, &pos);
            worst = fmaxf(worst, dist(pos, prev));
            prev = pos;
        }
    }
    for (int i = 0; i < p.info.Objects; i++) {
        POS prev;
        GetObjectPosition(&p.info, i, 50.0f, 0.0f, &prev);
        for (int k = 1; k < steps; k++) {
            POS pos;
            GetObjectPosition(&p.info, i, 50.0f + k * dt, 0.0f, &pos);
            CHECK(isfinite(pos.x) && isfinite(pos.y) && isfinite(pos.z), "%s: object %d is not placed", site, i);
            worst = fmaxf(worst, dist(pos, prev));
            prev = pos;
        }
    }
    return worst;
}

// A pattern file's styles by name (the first definition counts, as in JuggleMaster) and patterns
struct StyledSites {
    std::map<std::string, Style> styles;
    std::vector<std::pair<std::string, std::string>> patterns;  // site, style
};

// The library's JuggleMaster versions with their styles
static StyledSites styledSites(const Library& lib) {
    StyledSites out;
    for (const std::string& e : lib.errors) CHECK(false, "library: %s", e.c_str());
    for (const auto& s : lib.styles) out.styles[s.first] = Style(s.second.begin(), s.second.end());
    for (const LibraryPattern& p : lib.patterns)
        if (p.hasJm) out.patterns.push_back({p.jm.site, p.jm.style});
    return out;
}

static Style named(const char* name) {
    // the built-in styles of jmlib.cpp
    static const std::map<std::string, Style> builtIn = {
        {"Reverse", {4, 0, 13, 0}},
        {"Shower", {5, 0, 10, 0, 10, 0, 5, 0}},
        {"Mills Mess", {-1, 0, -12, 0, 0, 0, 12, 0, 1, 0, -12, 0}},
        {"Center", {13, 0, 0, 0}},
        {"Windmill", {10, 0, -8, 0, -8, 0, 10, 0}},
    };
    return builtIn.at(name);
}

// The library's JuggleSaver sites, with the sites for one object type
static std::vector<std::string> juggleSaverSites(const Library& lib) {
    std::vector<std::string> sites;
    for (const LibraryPattern& p : lib.patterns) {
        if (!p.hasJs) continue;
        sites.push_back(p.js.site);
        for (const auto& s : p.js.sites) sites.push_back(s.second);
    }
    return sites;
}

// A solo JuggleSaver site in JuggleMaster: the plain siteswap JuggleMaster takes, with the same objects,
// and the style made from the site's throws puts them back where the site does
static bool testInJuggleMaster(const char* site, JMLib* jm) {
    char* plain = JSValidator::juggleMasterSite(site);
    if (!plain) return false;
    bool taken = strlen(plain) <= JML_MAX_SITELEN && jm->setPattern("", plain);
    signed char rows[255 * 4];
    int count = taken ? JugglingStyleOf(site, rows, 255) : 0;
    if (count > 0) {
        // the style replaces the positions the site gives
        Pattern original(site, Style()), converted(site, Style(rows, rows + count * 4));
        CHECK(jm->numBalls() == original.info.Objects, "%s: %d objects in JuggleMaster (%s), %d in JuggleSaver",
              site, jm->numBalls(), plain, original.info.Objects);
        // within rounding to whole style units
        float worstX = 0.0f, worstY = 0.0f;
        for (int s = 0; s < original.info.ThrowLen && s < converted.info.ThrowLen; s++) {
            const THROW_INFO* a = &original.info.pThrowInfo[s];
            const THROW_INFO* b = &converted.info.pThrowInfo[s];
            if (a->TimeInAir == 0) continue;
            worstX = fmaxf(worstX, fmaxf(fabsf(a->FromPos.x - b->FromPos.x), fabsf(a->ToPos.x - b->ToPos.x)));
            worstY = fmaxf(worstY, fmaxf(fabsf(a->FromPos.y - b->FromPos.y), fabsf(a->ToPos.y - b->ToPos.y)));
        }
        CHECK(worstX <= Unit / 2 + 0.01f && worstY <= UnitY / 2 + 0.01f, "%s: its style moves a throw by %g, %g", site,
              worstX, worstY);
    }
    delete[] plain;
    return count > 0;
}

int main(int argc, char** argv) {
    if (argc < 2) { printf("usage: %s <library dir>\n", argv[0]); return 2; }
    Library library = readLibrary(argv[1]);

    // The built-in styles on solo, sync, multiplex and passing sites
    const char* names[] = {"Reverse", "Shower", "Mills Mess", "Center", "Windmill"};
    const char* sites[] = {"3", "531", "423", "(4x,4x)", "[54]24", "<3p 3 3|3p 3 3>", "J2:966", "<4p|3>"};
    for (const char* n : names)
        for (const char* s : sites) {
            testPositions(s, named(n));
            float jump = worstJump(s, named(n));
            CHECK(jump < 0.3f, "%s in %s: something jumps %g", s, n, jump);
        }

    {
        Pattern styled("423", named("Mills Mess")), quick("531", named("Reverse")), plain("423", Style());
        CHECK(fabsf(styled.info.CarryTime - 0.8f) < 1e-5f, "styled dwell");
        CHECK(quick.info.CarryTime == styled.info.CarryTime && quick.info.CarryTime < 1.0f, "a zip has time to fly");
        CHECK(plain.info.CarryTime == CARRY_TIME, "standard carries keep their timing");
    }

    {
        ball club{};
        float elev, rot;
        club.st = OBJECT_MOVE | OBJECT_UNDER;
        club.chand = 1;
        club.bh = 3;
        club.getClubAngles(&elev, &rot, 2);
        CHECK(elev == 0 && rot == ball::catchRot(1), "club moves in the grip before a hold");
        club.st = OBJECT_MOVE;
        club.bh = 2;
        club.getClubAngles(&elev, &rot, 3);
        CHECK(elev == 0 && rot == ball::catchRot(1), "club turns during a styled hold");
        club.bh = -4;
        club.getClubAngles(&elev, &rot, 3);
        CHECK(elev == 180, "4x at mid-flight has turned %g degrees", elev);
    }

    // Burke's Barrage: the hand carries the held ball over the top
    CHECK(testHolds("423", {12, 12, -6, -2, -6, 5, -6, 12, 0, 5, 0, 5}) == 2, "423 in Burke's Barrage: two holds");

    // A solo site that places its holds: the hand goes there; one that does not keeps them in its carries
    CHECK(testHolds("5b@(-0.5,0)>(1.5,0) 8b@(3,0)>(1.5,0) 2b@(-2,0)>(-2.5,0) 5b@(0.5,0)>(-1.5,0) "
                    "8b@(-3,0)>(-1.5,0) 2b@(2,0)>(2.5,0)", Style()) == 2, "852 with placed holds: two holds");
    {
        Pattern placed("4b@(2,0)>(-1,0) 2b@(-1,0)>(-2,0) 3b", Style()), plain("423", Style());
        CHECK(placed.ok && plain.ok && placed.info.HoldsMove && !plain.info.HoldsMove,
              "only placed holds move the hand");
    }

    // Box: the 4s go straight up from the outside, the 2xs straight across from the inside
    {
        Pattern p("(2x,4)(4,2x)", {10, 0, 10, 0, 10, 0, 2, 0, 10, 0, 2, 0, 10, 0, 10, 0});
        for (int s = 0; s < p.info.ThrowLen; s++) {
            const THROW_INFO* t = &p.info.pThrowInfo[s];
            float from = fabsf(t->FromPos.x), to = fabsf(t->ToPos.x);
            if (t->TimeInAir == 4)
                CHECK(fabsf(from - 2.4f) < 0.01f && fabsf(to - 2.4f) < 0.01f, "Box: a 4 goes %g to %g", from, to);
            else
                CHECK(fabsf(from - 0.48f) < 0.01f, "Box: a 2x leaves from %g", from);
        }
    }

    // The library's patterns with their own styles, where JuggleSaver juggles the site
    StyledSites lib = styledSites(library);
    static const Style normal = {13, 0, 4, 0};
    int count = 0, holds = 0;
    for (const auto& pattern : lib.patterns) {
        auto style = lib.styles.find(pattern.second);
        if (style == lib.styles.end() || style->second.empty() || style->second == normal) continue;
        const char* site = pattern.first.c_str();
        if (!JSValidator::validateJSPattern(const_cast<char*>(site))) continue;
        testPositions(site, style->second);
        holds += testHolds(site, style->second);
        float jump = worstJump(site, style->second);
        CHECK(jump < 0.3f, "%s in %s: something jumps %g", site, pattern.second.c_str(), jump);
        count++;
    }
    CHECK(count > 100, "only %d library patterns with their own styles", count);
    CHECK(holds > 50, "only %d holds in library patterns with their own styles", holds);

    // The solo JuggleSaver library patterns in JuggleMaster
    JMLib* jm = JMLib::alloc_JuggleMaster();
    int solo = 0, converted = 0;
    for (const std::string& site : juggleSaverSites(library)) {
        if (!JSValidator::validateJSPattern(const_cast<char*>(site.c_str())) ||
            JSValidator::jugglerCount(site.c_str()) != 1)
            continue;
        solo++;
        if (testInJuggleMaster(site.c_str(), jm)) converted++;
        else if (getenv("SHOW_SKIPPED")) printf("  not in JuggleMaster: %s\n", site.c_str());
    }
    CHECK(converted > 300, "only %d of %d solo JuggleSaver library patterns in JuggleMaster", converted, solo);

    printf("style tests: %d library patterns with their own styles (%d holds), %d of %d solo JuggleSaver patterns "
           "in JuggleMaster, %d failure(s)\n", count, holds, converted, solo, failures);
    return failures ? 1 : 0;
}
