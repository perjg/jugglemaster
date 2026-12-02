// JuggleMaster styles in the JuggleSaver engine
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

static const float Unit = 0.24f;  // a JuggleMaster style unit in JuggleSaver units (engine.cpp)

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
        CHECK(fabsf(f.x - fx) < slack && fabsf(f.y - Unit * from[1]) < 0.01f, "%s: throw %d leaves from %g,%g, not %g,%g",
              site, s, f.x, f.y, fx, Unit * from[1]);
        CHECK(fabsf(c.x - cx) < slack && fabsf(c.y - (Unit * to[1] - 0.5f)) < 0.01f, "%s: throw %d lands at %g,%g, not %g,%g",
              site, s, c.x, c.y, cx, Unit * to[1] - 0.5f);
    }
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
struct Library {
    std::map<std::string, Style> styles;
    std::vector<std::pair<std::string, std::string>> patterns;  // site, style
};

static std::string trim(const char* s) {
    std::string t(s);
    while (!t.empty() && strchr(" \t\r\n", t.back())) t.pop_back();
    size_t i = 0;
    while (i < t.size() && strchr(" \t", t[i])) i++;
    return t.substr(i);
}

static Library readLibrary(const char* path) {
    Library lib;
    FILE* f = fopen(path, "r");
    if (!f) { printf("FAIL cannot open %s\n", path); failures++; return lib; }
    char line[1024];
    std::string current = "Normal";
    Style* defining = NULL;
    while (fgets(line, sizeof line, f)) {
        std::string l = trim(line);
        if (l.empty()) continue;
        if (l.compare(0, 2, "/[") == 0) { current = "Normal"; defining = NULL; continue; }
        if (l[0] == '%') {
            current = trim(l.c_str() + 1);
            if (current.empty()) current = "Normal";
            defining = lib.styles.count(current) ? NULL : &lib.styles[current];
            continue;
        }
        if (l[0] == '{') {
            int x1, y1, x2, y2;
            if (sscanf(l.c_str(), "{%d,%d}{%d,%d}", &x1, &y1, &x2, &y2) != 4) {
                if (sscanf(l.c_str(), "{%d,%d}", &x1, &y1) != 2) continue;
                x2 = x1, y2 = y1;
            }
            if (defining) {
                defining->push_back((signed char)x1);
                defining->push_back((signed char)y1);
                defining->push_back((signed char)x2);
                defining->push_back((signed char)y2);
            }
            continue;
        }
        if (!isalnum((unsigned char)l[0]) && l[0] != '[' && l[0] != '(') continue;
        size_t end = l.find_first_of(" \t");
        lib.patterns.push_back({l.substr(0, end), current});
    }
    fclose(f);
    return lib;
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

// The sites of a JuggleSaver pattern file ("name" site;), which may run over several lines
static std::vector<std::string> readJuggleSaverSites(const char* path) {
    std::vector<std::string> sites;
    FILE* f = fopen(path, "r");
    if (!f) { printf("FAIL cannot open %s\n", path); failures++; return sites; }
    char line[2048];
    std::string site;
    bool inEntry = false;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = '\0';
        const char* p = line;
        if (!inEntry) {
            if (line[0] != '"') continue;
            const char* close = strchr(line + 1, '"');
            if (!close) continue;
            p = close + 1;
            site.clear();
            inEntry = true;
        }
        const char* end = strchr(p, ';');
        site += std::string(p, end ? end : p + strlen(p)) + " ";
        if (end) {
            size_t a = site.find_first_not_of(' '), b = site.find_last_not_of(' ');
            sites.push_back(a == std::string::npos ? "" : site.substr(a, b - a + 1));
            inEntry = false;
        }
    }
    fclose(f);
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
        float worst = 0.0f;
        for (int s = 0; s < original.info.ThrowLen && s < converted.info.ThrowLen; s++) {
            const THROW_INFO* a = &original.info.pThrowInfo[s];
            const THROW_INFO* b = &converted.info.pThrowInfo[s];
            if (a->TimeInAir == 0) continue;
            worst = fmaxf(worst, fmaxf(fabsf(a->FromPos.x - b->FromPos.x), fabsf(a->FromPos.y - b->FromPos.y)));
            worst = fmaxf(worst, fmaxf(fabsf(a->ToPos.x - b->ToPos.x), fabsf(a->ToPos.y - b->ToPos.y)));
        }
        CHECK(worst <= 0.13f, "%s: its style moves a throw by %g", site, worst);
    }
    delete[] plain;
    return count > 0;
}

int main(int argc, char** argv) {
    if (argc < 3) { printf("usage: %s patterns.jm moresites.txt\n", argv[0]); return 2; }

    // The built-in styles on solo, sync, multiplex and passing sites
    const char* names[] = {"Reverse", "Shower", "Mills Mess", "Center", "Windmill"};
    const char* sites[] = {"3", "531", "423", "(4x,4x)", "[54]24", "<3p 3 3|3p 3 3>", "J2:966", "<4p|3>"};
    for (const char* n : names)
        for (const char* s : sites) {
            testPositions(s, named(n));
            float jump = worstJump(s, named(n));
            CHECK(jump < 0.3f, "%s in %s: something jumps %g", s, n, jump);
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
    Library lib = readLibrary(argv[1]);
    static const Style normal = {13, 0, 4, 0};
    int count = 0;
    for (const auto& pattern : lib.patterns) {
        auto style = lib.styles.find(pattern.second);
        if (style == lib.styles.end() || style->second.empty() || style->second == normal) continue;
        const char* site = pattern.first.c_str();
        if (!JSValidator::validateJSPattern(const_cast<char*>(site))) continue;
        testPositions(site, style->second);
        float jump = worstJump(site, style->second);
        CHECK(jump < 0.3f, "%s in %s: something jumps %g", site, pattern.second.c_str(), jump);
        count++;
    }
    CHECK(count > 100, "only %d library patterns with their own styles", count);

    // The solo JuggleSaver library patterns in JuggleMaster
    JMLib* jm = JMLib::alloc_JuggleMaster();
    int solo = 0, converted = 0;
    for (const std::string& site : readJuggleSaverSites(argv[2])) {
        if (!JSValidator::validateJSPattern(const_cast<char*>(site.c_str())) ||
            JSValidator::jugglerCount(site.c_str()) != 1)
            continue;
        solo++;
        if (testInJuggleMaster(site.c_str(), jm)) converted++;
        else if (getenv("SHOW_SKIPPED")) printf("  not in JuggleMaster: %s\n", site.c_str());
    }
    CHECK(converted > 300, "only %d of %d solo JuggleSaver library patterns in JuggleMaster", converted, solo);

    printf("style tests: %d library patterns with their own styles, %d of %d solo JuggleSaver patterns in "
           "JuggleMaster, %d failure(s)\n", count, converted, solo, failures);
    return failures ? 1 : 0;
}
