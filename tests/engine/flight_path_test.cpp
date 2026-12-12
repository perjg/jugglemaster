// The trails' paths pass through the objects, and asking for them leaves the objects as they are
#include "jugglesaver.h"
#include "js_validator.h"
#include "jmlib.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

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

// Where a path is Done of the way along, between its points
static POS along(const FLIGHT_PATH& path) {
    float at = path.Done * (path.Points - 1);
    int k = (int)at;
    if (k >= path.Points - 1) return path.At[path.Points - 1];
    float u = at - k;
    const POS& a = path.At[k];
    const POS& b = path.At[k + 1];
    POS p = a;
    p.x += u * (b.x - a.x);
    p.y += u * (b.y - a.y);
    p.z += u * (b.z - a.z);
    return p;
}

static bool init(PATTERN_INFO* p, const char* site) {
    int len = 0;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
    if (ext == NULL) return false;
    srand(1);
    InitPatternInfoEx(p, NULL, ext, len, &layout);
    return true;
}

static void testJuggleSaver(const char* site, float handleLen, int whole) {
    PATTERN_INFO asked, plain;
    CHECK(JSValidator::validateJSPattern(const_cast<char*>(site)), "%s is valid", site);
    if (!init(&asked, site) || !init(&plain, site)) {
        CHECK(false, "%s parses", site);
        return;
    }
    int flying = 0;
    for (int step = 0; step < 4000; step++) {
        float t = 0.01f * step;
        for (int i = 0; i < asked.Objects; i++) {
            FLIGHT_PATH path;
            GetFlightPath(&asked, i, t, handleLen, whole, &path);
            POS a, b;
            GetObjectPosition(&asked, i, t, handleLen, &a);
            GetObjectPosition(&plain, i, t, handleLen, &b);
            CHECK(dist(a, b) < 1e-5f, "%s: object %d at %g moved by asking for its flight", site, i, t);
            if (path.Points == 0) continue;
            flying++;
            CHECK(path.Points == FLIGHT_SAMPLES && path.Done >= 0.0f && path.Done <= 1.0f,
                  "%s: object %d at %g: %d points, %g flown", site, i, t, path.Points, path.Done);
            POS on = along(path);
            // a bounce's sharp turn falls between two points
            CHECK(dist(on, a) < 0.2f, "%s: object %d at %g is %g from its flight", site, i, t, dist(on, a));
        }
    }
    CHECK(flying > 0, "%s: never in the air", site);
    ReleasePatternInfo(&asked);
    ReleasePatternInfo(&plain);
}

static void testJuggleMaster(JuggleMaster* jm, const char* site, bool whole) {
    CHECK(jm->setPattern(site), "%s is valid", site);
    jm->startJuggle();
    int flying = 0;
    for (int frame = 0; frame < 2000; frame++) {
        jm->doJuggleEx();
        for (int i = 0; i < jm->numBalls(); i++) {
            float xs[FLIGHT_SAMPLES], ys[FLIGHT_SAMPLES], done;
            int n = jm->getFlightPath(i, xs, ys, FLIGHT_SAMPLES, whole, &done);
            if (n == 0) continue;
            flying++;
            FLIGHT_PATH path;
            path.Points = n;
            path.Done = done;
            for (int k = 0; k < n; k++) path.At[k] = {xs[k], ys[k], 0.0f, 0.0f, 0.0f};
            POS on = along(path), ball = {(float)jm->b[i].gx, (float)jm->b[i].gy, 0.0f, 0.0f, 0.0f};
            // the ball's place is rounded to whole pixels
            CHECK(dist(on, ball) < 4.0f, "JuggleMaster %s: ball %d in frame %d is %g from its flight", site, i, frame,
                  dist(on, ball));
        }
    }
    CHECK(flying > 0, "JuggleMaster %s: never in the air", site);
}

int main() {
    const char* sites[] = {"3", "531", "441", "(4,4)", "(4x,2x)", "<3p 3|3p 3>", "<3p 3 3|3p 3 3>", "4B"};
    for (const char* site : sites) {
        for (int whole = 0; whole <= 1; whole++) {
            testJuggleSaver(site, 0.0f, whole);
            testJuggleSaver(site, 1.0f, whole);
        }
    }
    JuggleMaster* jm = static_cast<JuggleMaster*>(JMLib::alloc_JuggleMaster());
    const char* jmSites[] = {"3", "531", "97531", "(4,4)", "(6x,4)(4,6x)", "[54]24", "75751"};
    for (const char* site : jmSites) {
        testJuggleMaster(jm, site, false);
        testJuggleMaster(jm, site, true);
    }
    delete jm;
    printf("flight path tests: %d JuggleSaver and %d JuggleMaster sites, %d failure(s)\n",
           (int)(sizeof(sites) / sizeof(sites[0])), (int)(sizeof(jmSites) / sizeof(jmSites[0])), failures);
    return failures == 0 ? 0 : 1;
}
