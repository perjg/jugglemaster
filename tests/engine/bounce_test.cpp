// Bounce throws bounce as often as juggled, stay above the floor and reach their catch without a jump
#include "library_json.h"
#include "jugglesaver.h"
#include "js_validator.h"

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

static float dist(const POS& a, const POS& b) {
    return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

static const char* kStyles[] = {"L", "F", "HL", "HF"};

// What a site's bounce throws are juggled as: every one with Bounces (-1: as written) in Style (-1: any)
struct Expected {
    const char* site;
    int bounces, style;
};

static void testSite(const Expected& want, bool verbose) {
    const char* site = want.site;
    CHECK(JSValidator::validateJSPattern(const_cast<char*>(site)), "%s is valid", site);
    int len = 0;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
    CHECK(ext != NULL, "%s parses", site);
    if (ext == NULL) return;
    PATTERN_INFO p;
    srand(1);
    InitPatternInfoEx(&p, NULL, ext, len, &layout);

    if (!strcmp(site, "4BB") || !strcmp(site, "6BB"))
        CHECK(p.Tempo > 0.0f && p.Tempo < 1.0f, "%s needs longer beats", site);
    // every throw written with bounces is juggled with at least one
    int asked = 0, bounces = 0;
    for (int s = 0; s < p.ThrowLen; s++) {
        const EXT_SITE_INFO& e = ext[s % len];
        const THROW_INFO& t = p.pThrowInfo[s];
        if ((e.Flags & HAS_BOUNCE) == 0) continue;
        asked++;
        bounces += t.Bounces;
        int bounces = want.bounces < 0 ? e.Bounces : want.bounces;
        CHECK(t.Bounces == bounces, "%s: throw %d bounces %d times, not %d", site, s, t.Bounces, bounces);
        CHECK(want.style < 0 || t.BounceStyle == want.style, "%s: throw %d bounces as %s, not %s", site, s,
              kStyles[t.BounceStyle & 3], kStyles[want.style & 3]);
        // the path meets the catch where and when the hand catches it: its last arc rises (or falls) at
        // ToVelocity.y, so its end is (Up - ToVelocity.y) / (2 Alpha) after the last bounce
        if (t.Bounces > 0) {
            float up = t.BounceUp[t.Bounces - 1];
            float after = (up - t.ToVelocity.y) / (2.0f * p.Alpha);
            float y = BOUNCE_Y + up * after - p.Alpha * after * after;
            CHECK(after > 0.0f && fabsf(y - t.ToPos.y) < 0.01f, "%s: throw %d ends at %g, caught at %g", site, s, y,
                  t.ToPos.y);
        }
        if (verbose)
            printf("  %s throw %d: %dB%s as %dB%s\n", site, s, e.Bounces, kStyles[e.BounceStyle & 3], t.Bounces,
                   kStyles[t.BounceStyle & 3]);
    }
    CHECK(asked > 0 && p.Bounces, "%s: no bounce", site);

    // one period of every object and hand, sampled
    const float dt = 0.002f * fminf(1.0f, p.Tempo), start = 50.0f;
    const int steps = (int)(p.ThrowLen / dt);
    int touches = 0;
    float lowest = 1e9f, worst = 0.0f;
    for (int i = 0; i < p.Objects; i++) {
        std::vector<float> y;
        POS prev;
        GetObjectPosition(&p, i, start - dt, 0.0f, &prev);
        y.push_back(prev.y);
        for (int k = 0; k <= steps; k++) {
            POS pos;
            GetObjectPosition(&p, i, start + k * dt, 0.0f, &pos);
            worst = fmaxf(worst, dist(pos, prev));
            lowest = fminf(lowest, pos.y);
            y.push_back(pos.y);
            prev = pos;
        }
        for (size_t k = 1; k + 1 < y.size(); k++)
            if (y[k] < BOUNCE_Y + 0.02f && y[k] <= y[k - 1] && y[k] < y[k + 1]) touches++;
    }
    for (int h = 0; h < 2 * p.Jugglers; h++) {
        POS prev;
        GetHandPositionEx(&p, h, start, &prev);
        for (int k = 1; k <= steps; k++) {
            POS pos;
            GetHandPositionEx(&p, h, start + k * dt, &pos);
            worst = fmaxf(worst, dist(pos, prev));
            prev = pos;
        }
    }
    CHECK(lowest > BOUNCE_Y - 0.01f, "%s: an object goes down to %g, below %g", site, lowest, BOUNCE_Y);
    CHECK(touches == bounces, "%s: %d bounces on the floor in a period, %d juggled", site, touches, bounces);
    CHECK(worst < 0.05f, "%s: something jumps %g", site, worst);

    ReleasePatternInfo(&p);
    free(ext);
}

int main(int argc, char** argv) {
    if (argc < 2) { printf("usage: %s <library dir>\n", argv[0]); return 2; }
    bool verbose = getenv("SHOW_BOUNCES") != NULL;

    // Juggling Lab's styles and counts, solo, sync and passing, and what the flight times allow: a lift
    // needs more time than a drop takes to come back, a force less; past that a ball thrown down is caught
    // falling (hyperforce), and short multiple bounces need a slower tempo
    const Expected sites[] = {
        {"3B", 1, BOUNCE_HYPERFORCE}, {"4B", 1, BOUNCE_LIFT}, {"4BF", 1, BOUNCE_HYPERFORCE},
        {"5B", 1, BOUNCE_LIFT}, {"5BF", 1, BOUNCE_HYPERFORCE}, {"4BB", 2, BOUNCE_LIFT},
        {"6BB", 2, BOUNCE_LIFT}, {"4BBB", 3, BOUNCE_LIFT}, {"4BBBB", 4, BOUNCE_LIFT}, {"7BB", 2, BOUNCE_FORCE}, {"4BHL", 1, BOUNCE_HYPERLIFT},
        {"5BHF", 1, BOUNCE_HYPERFORCE}, {"4B4B1", 1, BOUNCE_LIFT}, {"4B23", 1, BOUNCE_LIFT},
        {"(4B,4B)", 1, BOUNCE_LIFT}, {"(4xB,4xB)", 1, BOUNCE_LIFT}, {"<3pB 3|3pB 3>", 1, BOUNCE_HYPERFORCE},
        {"<3pB|3pB>", 1, BOUNCE_HYPERFORCE}, {"<4pB 3|3 4pB>", 1, BOUNCE_LIFT},
        {"<4pBF 3|3 4pBF>", 1, BOUNCE_HYPERFORCE}, {"<(2p3,4xBL)|(2xp3,4p1BL)|(2xp2,4xp2BL)>", 1, -1},
        {"4b@(1,0)>(-1,-0.5) 4B@(-1,0)>(1,-0.5)", 1, -1},
    };
    for (const Expected& e : sites) testSite(e, verbose);

    // A plain throw does not bounce
    {
        int len = 0;
        PASSING_LAYOUT layout;
        EXT_SITE_INFO* ext = ParsePatternEx("531", &len, &layout);
        PATTERN_INFO p;
        InitPatternInfoEx(&p, NULL, ext, len, &layout);
        CHECK(!p.Bounces, "531 bounces");
        ReleasePatternInfo(&p);
        free(ext);
    }

    // The library's bounce patterns
    Library library = readLibrary(argv[1]);
    for (const std::string& e : library.errors) CHECK(false, "library: %s", e.c_str());
    int count = 0;
    for (const LibraryPattern& p : library.patterns) {
        if (!library.inCategory(p, "bounce") || !p.hasJs) continue;
        // as many bounces as written, at its height
        SetHeightScale((float)(p.js.hr / 0.17));
        testSite({p.js.site.c_str(), -1, -1}, verbose);
        SetHeightScale(1.0f);
        count++;
    }

    printf("bounce tests: %zu sites and %d library patterns, %d failure(s)\n", sizeof(sites) / sizeof(sites[0]),
           count, failures);
    return failures ? 1 : 0;
}
