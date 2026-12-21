// Throws from behind the back ("3~"): which sites take them, and that the hands, the whole objects and the
// arms keep out of the body while the hands go round it; the library's patterns keep their arms
#include "jugglesaver.h"
#include "js_validator.h"
#include "render_common.h"
#include "juggler_shape.h"
#include "library_json.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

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

// How far a limb from a to b, its radius going from ra to rb, is outside the body at its closest
static float limbOutside(const POS& a, const POS& b, float ra, float rb, bool bar) {
    float best = 1e9f;
    for (int k = 0; k <= 16; k++) {
        float u = k / 16.0f;
        POS p = a;
        p.x += u * (b.x - a.x);
        p.y += u * (b.y - a.y);
        p.z += u * (b.z - a.z);
        best = fminf(best, outsideBody(p, bar) - (ra + u * (rb - ra)));
    }
    return best;
}

// Objects the site gives no letter are Object's (OBJECT_DEFAULT leaves them to the engine, which picks at random)
static bool init(PATTERN_INFO* p, const char* site, int object = OBJECT_DEFAULT) {
    int len = 0;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
    if (ext == NULL) return false;
    for (int i = 0; i < len && object != OBJECT_DEFAULT; i++)
        if (ext[i].ObjectType == OBJECT_DEFAULT) ext[i].ObjectType = object;
    srand(1);
    InitPatternInfoEx(p, NULL, ext, len, &layout);
    free(ext);
    return true;
}

static bool valid(const char* site) { return JSValidator::validateJSPattern(const_cast<char*>(site)); }

static void testSite(const char* site, int object = OBJECT_BALL) {
    CHECK(valid(site), "%s is valid", site);
    char* jm = JSValidator::juggleMasterSite(site);
    CHECK(jm == NULL, "%s stays with JuggleSaver", site);
    delete[] jm;
    PATTERN_INFO p;
    if (!init(&p, site, object)) {
        CHECK(false, "%s parses", site);
        return;
    }
    int behind = 0;
    for (int k = 0; k < p.Throws; k++) {
        if (!p.pThrowInfo[k].Behind) continue;
        behind++;
        POS from;
        WorldToJuggler(&p, k % p.Jugglers == 0 ? 0 : p.pThrowInfo[k].Slot % p.Jugglers, &p.pThrowInfo[k].FromPos, &from);
        CHECK(from.z < -ShoulderPos[2] - 0.5f, "%s: throw %d leaves behind the back (z %.2f)", site, k, from.z);
    }
    CHECK(behind > 0, "%s has a throw from behind the back", site);

    // Clearances a ball's radius and a bit: an arm is 0.3 thick, a hand's object 0.34
    float hands = 1e9f, objects = 1e9f, arms = 1e9f, step = 0.0f, worstT = 0.0f;
    POS worstArm = {0}, worstElbow = {0}, worstObject = {0};
    float worstObjectT = 0.0f;
    int worstJuggler = 0;
    POS last[2 * JS_MAX_JUGGLERS];
    for (int s = 0; s <= 2400; s++) {
        float t = 20.0f + 0.005f * s;
        for (int j = 0; j < p.Jugglers; j++) {
            for (int side = 0; side < 2; side++) {
                int h = JugglerHand(&p, j, side);
                POS w, hand;
                GetHandPositionEx(&p, h, t, &w);
                WorldToJuggler(&p, j, &w, &hand);
                hands = fminf(hands, outsideBody(hand) - 0.34f);
                POS sh = shoulder(side);
                POS e = elbow(hand, side);
                // the upper arm from halfway, out of the shoulder, which is inside the torso
                POS from = sh;
                from.x += 0.5f * (e.x - sh.x);
                from.y += 0.5f * (e.y - sh.y);
                from.z += 0.5f * (e.z - sh.z);
                // the forearm tapers to half the upper arm's width (DrawForearm)
                float arm = fminf(limbOutside(from, e, 0.3f, 0.3f, false), limbOutside(e, hand, 0.3f, 0.15f, true));
                if (arm < arms) { arms = arm; worstArm = hand; worstElbow = e; worstT = t; }
                if (s > 0) {
                    float dx = w.x - last[h].x, dy = w.y - last[h].y, dz = w.z - last[h].z;
                    step = fmaxf(step, sqrtf(dx * dx + dy * dy + dz * dz));
                }
                last[h] = w;
            }
        }
        // the whole object, a club's length too, out of the torso, the head, the shoulders and the legs
        POS legs[JS_MAX_JUGGLERS][2][LEG_POINTS];
        for (int j = 0; j < p.Jugglers; j++)
            for (int side = 0; side < 2; side++) {
                float stepAt[3];
                FootStep(&p, j, side, stepAt);
                LegPoints(0.0f, HIP_Y, -ShoulderPos[2], side, stepAt, legs[j][side]);
            }
        for (int o = 0; o < p.Objects; o++) {
            Ball balls[OBJECT_BALLS];
            int n = objectBalls(&p, o, t, ObjectShape(p.pObjectInfo[o].ObjectType), balls);
            for (int j = 0; j < p.Jugglers; j++) {
                for (int b = 0; b < n; b++) {
                    POS local;
                    WorldToJuggler(&p, j, &balls[b].c, &local);
                    float out = outsideBody(local);
                    for (int side = 0; side < 2; side++)
                        for (int k = 0; k + 1 < LEG_POINTS; k++)
                            out = fminf(out, outsideLimb(local, legs[j][side][k], legs[j][side][k + 1], LegRadius[k], LegRadius[k + 1]));
                    out -= balls[b].r;
                    if (out < objects) { objects = out; worstObject = local; worstObjectT = t; worstJuggler = j; }
                }
            }
        }
    }
    CHECK(hands > 0.0f, "%s: the hands' objects keep out of the body (%.2f)", site, hands);
    CHECK(objects > 0.0f, "%s%s: the objects keep out of the bodies (%.2f at %.2f: %.2f %.2f %.2f from juggler %d)", site,
          object == OBJECT_CLUB ? " (clubs)" : "", objects, worstObjectT, worstObject.x, worstObject.y, worstObject.z,
          worstJuggler);
    CHECK(arms > -0.05f, "%s: the arms keep out of the body (%.2f at %.2f: hand %.2f %.2f %.2f, elbow %.2f %.2f %.2f)", site,
          arms, worstT, worstArm.x, worstArm.y, worstArm.z, worstElbow.x, worstElbow.y, worstElbow.z);
    CHECK(step < 0.25f, "%s: the hands go smoothly (%.2f in a step)", site, step);
    ReleasePatternInfo(&p);
}

// A ring from behind the back keeps its rim out of the body, and in the air out of the arms
static void testRings(const char* site) {
    PATTERN_INFO p;
    if (!init(&p, site)) {
        CHECK(false, "%s parses", site);
        return;
    }
    float body = 1e9f, arms = 1e9f;
    for (int s = 0; s <= 2400; s++) {
        float t = 20.0f + 0.005f * s;
        POS hand[2], el[2], sh[2];
        for (int side = 0; side < 2; side++) {
            POS w;
            GetHandPositionEx(&p, JugglerHand(&p, 0, side), t, &w);
            WorldToJuggler(&p, 0, &w, &hand[side]);
            el[side] = elbow(hand[side], side);
            sh[side] = shoulder(side);
        }
        for (int o = 0; o < p.Objects; o++) {
            POS w, c;
            GetObjectPosition(&p, o, t, 1.0f, &w);
            WorldToJuggler(&p, 0, &w, &c);
            float r = c.Rot * (float)M_PI / 180.0f, e = c.Elev * (float)M_PI / 180.0f;
            // the rim, through the point it is held by and the far side across
            POS along = {0}, up = {0}, held = c;
            along.x = sinf(r) * cosf(e); along.y = sinf(e); along.z = cosf(r) * cosf(e);
            up.x = -sinf(r) * sinf(e); up.y = cosf(e); up.z = -cosf(r) * sinf(e);
            held.x -= along.x; held.y -= along.y; held.z -= along.z;
            bool flying = distance(held, hand[0]) > 0.3f && distance(held, hand[1]) > 0.3f;
            for (int k = 0; k < 48; k++) {
                float a = k * 2.0f * (float)M_PI / 48.0f;
                POS q = c;
                q.x += cosf(a) * along.x + sinf(a) * up.x;
                q.y += cosf(a) * along.y + sinf(a) * up.y;
                q.z += cosf(a) * along.z + sinf(a) * up.z;
                body = fminf(body, outsideBody(q) - 0.1f);
                if (!flying) continue;
                // just thrown, it leaves the hand by the forearm
                for (int side = 0; side < 2; side++)
                    if (distance(q, hand[side]) > 0.8f)
                        arms = fminf(arms, fminf(outsideLimb(q, sh[side], el[side], 0.35f, 0.35f), outsideLimb(q, el[side], hand[side], 0.25f, 0.25f)));
            }
        }
    }
    CHECK(body > 0.0f, "%s: the rings keep out of the body (%.2f)", site, body);
    CHECK(arms > 0.0f, "%s: the rings in the air keep out of the arms (%.2f)", site, arms);
    ReleasePatternInfo(&p);
}

// A hand in front of the body turns the arm by asinf, with the elbow down and out
static void testFront() {
    for (float x = -4.0f; x <= 4.0f; x += 0.25f) {
        for (float y = -4.0f; y <= 2.0f; y += 0.5f) {
            for (float dz = 0.9f; dz <= 4.0f; dz += 0.25f) {
                for (int side = 0; side < 2; side++) {
                    float o = side ? 1.0f : -1.0f, yaw, roll;
                    ArmTurn(x, y, dz, o, &yaw, &roll);
                    CHECK(yaw == asinf(x / sqrtf(x * x + dz * dz)), "yaw at %.2f %.2f", x, dz);
                    CHECK(roll == 20.0f * o, "roll at %.2f %.2f %.2f side %d: %.1f", x, y, dz, side, roll);
                }
            }
        }
    }
}

int main(int argc, char** argv) {
    if (argc < 2) { printf("usage: %s <library dir>\n", argv[0]); return 2; }

    SetStage(STAGE_THEATRE);
    SetFloor(SCENE_OFF);
    CHECK(StageIsPlace() && !ShowsFloor(nullptr) && !ShowsShadows(nullptr), "floor off leaves the set");
    SetShadows(SCENE_ON);
    CHECK(ShowsShadows(nullptr), "explicit shadow preference");
    SetFloor(SCENE_AUTO);
    SetShadows(SCENE_AUTO);
    SetStage(0);
    for (const char* site : {"3r!", "3r!*-1", "3r!*2", "3r"}) {
        PATTERN_INFO p;
        if (!init(&p, site)) { CHECK(false, "%s parses", site); continue; }
        const bool flat = strchr(site, '!');
        const int turns = strchr(site, '-') ? -1 : strchr(site, '2') ? 2 : 1;
        POS pos;
        float start = PatternStartTime(&p);
        GetObjectPosition(&p, 0, start, 1, &pos);
        float at = p.pObjectInfo[0].TimeOffset + 3;
        for (int step = 0; step <= 4; step++) {
            float time = at + (3 - p.CarryTime) * step / 4;
            GetObjectPosition(&p, 0, time, 1, &pos);
            CHECK(RingTilt(&p, 0, time) == (flat ? 90 : 0), "%s plane at step %d", site, step);
            if (flat) CHECK(fabsf(remainderf(pos.Elev - turns * step * 90, 360)) < 0.01f,
                            "%s step %d has elevation %g", site, step, pos.Elev);
        }
        ReleasePatternInfo(&p);
    }
    for (const char* site : {"([4r!4r],4)", "([4r! 4r],4)", "3r! 3r 3r"})
        CHECK(valid(site), "%s should be valid", site);
    for (const char* site : {"3b!", "3c!", "2r!", "3r!^B", "3r!!"})
        CHECK(!valid(site), "%s should be invalid", site);

    const char* good[] = {"3~33", "3~", "5~", "4~4", "b~", "53~1", "3c~", "3~c", "7~3", "<3p~ 3|3p 3>",
                          "<3p 3~|3p 3>", "3~B 3B", "4~B 4B", "4BF~ 4BF"};
    const char* bad[] = {"2~", "0~", "1~", "3~~", "~3", "3~33~2~"};
    for (const char* s : bad) CHECK(!valid(s), "%s is not valid", s);
    for (const char* s : good) {
        testSite(s);
        // and as clubs, as the apps' object choice shows them, which do not bounce
        if (strchr(s, 'B') == NULL) testSite(s, OBJECT_CLUB);
    }
    testFront();
    const char* rings[] = {"3r~ 3r 3r 3r", "4r~ 4r 4r 4r", "5r~ 5r 5r 5r 5r", "3r~@(,,90,0)>(,,360,0) 3r@(,,0,0)>(,,-360,0)",
                           "3r~@(,,90,0)>(,,1080,0) 3r@(,,90,0)>(,,-90,0)", "5r~@(,,90,0)>(,,90,0) 5r~@(,,-90,0)>(,,-90,0)"};
    for (const char* s : rings) testRings(s);

    // The library's own patterns keep the arm they always had: no hand comes as near the body
    Library library = readLibrary(argv[1]);
    for (const std::string& e : library.errors) CHECK(false, "library: %s", e.c_str());
    int count = 0, behind = 0;
    for (const LibraryPattern& lp : library.patterns) {
        if (!library.inCategory(lp, "behind-the-back")) continue;
        CHECK(lp.hasJs, "%s has a JuggleSaver site", lp.name.c_str());
        // a routine's parts on their own ("3c x6 > 3c~ 3c x4")
        std::string rest = lp.js.site;
        while (!rest.empty()) {
            size_t next = rest.find(" > ");
            std::string part = rest.substr(0, next);
            rest = next == std::string::npos ? "" : rest.substr(next + 3);
            size_t times = part.rfind(" x");
            if (times != std::string::npos && part.find_first_not_of("0123456789", times + 2) == std::string::npos)
                part.resize(times);
            int object = objectType(lp.js.object);
            if (part.find('~') != std::string::npos) testSite(part.c_str(), object == OBJECT_DEFAULT ? OBJECT_BALL : object);
        }
        behind++;
    }
    CHECK(behind > 0, "the library has behind-the-back patterns");
    for (const LibraryPattern& lp : library.patterns) {
        PATTERN_INFO p;
        if (library.inCategory(lp, "behind-the-back") || !lp.hasJs || !init(&p, lp.js.site.c_str())) continue;
        if (p.Moves) {
            ReleasePatternInfo(&p);
            continue;
        }
        float nearest = 1e9f;
        for (int s = 0; s < 800; s++) {
            for (int j = 0; j < p.Jugglers; j++) {
                for (int side = 0; side < 2; side++) {
                    POS w, hand;
                    GetHandPositionEx(&p, JugglerHand(&p, j, side), 20.0f + 0.01f * s, &w);
                    WorldToJuggler(&p, j, &w, &hand);
                    nearest = fminf(nearest, ShoulderPos[2] + hand.z);
                }
            }
        }
        CHECK(nearest >= 0.9f, "%s (%s): a hand comes %.2f in front of the shoulders", lp.name.c_str(), lp.js.site.c_str(),
              nearest);
        ReleasePatternInfo(&p);
        count++;
    }

    printf("behind the back tests: %zu sites, %d behind-the-back and %d other library patterns, %d failure(s)\n",
           sizeof(good) / sizeof(good[0]), behind, count, failures);
    return failures ? 1 : 0;
}
