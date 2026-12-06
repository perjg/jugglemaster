// Engine tests for several jugglers sharing one site (J<n>: prefix).
#include "library_json.h"
#include "jugglesaver.h"
#include "js_validator.h"
#include "js_passing.h"
#include "validator.h"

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

struct Pattern {
    PATTERN_INFO info;
    explicit Pattern(const char* site) {
        int len = 0;
        PASSING_LAYOUT layout;
        EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
        if (!ext) { printf("FAIL cannot parse %s\n", site); exit(1); }
        srand(1);
        InitPatternInfoEx(&info, NULL, ext, len, &layout);
        free(ext);
    }
    ~Pattern() { ReleasePatternInfo(&info); }
};

static float NormaliseRot(float a) {
    while (a > 180.0f) a -= 360.0f;
    while (a <= -180.0f) a += 360.0f;
    return a;
}

static float dist(const POS& a, const POS& b) {
    return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

static void axis(const POS& p, float* v) {
    float r = p.Rot * PI / 180.0f, e = p.Elev * PI / 180.0f;
    v[0] = sinf(r) * cosf(e);
    v[1] = sinf(e);
    v[2] = cosf(r) * cosf(e);
}

static int shiftOf(const PATTERN_INFO* p, int slot) {
    return p->HandShift[slot % (2 * p->Jugglers)];
}

static bool inFlight(const PATTERN_INFO* p, int obj, float t) {
    const OBJECT_POSITION* o = &p->pObjectInfo[obj];
    const THROW_INFO* th = &p->pThrowInfo[o->ThrowIndex];
    if (th->TimeInAir == 0 || th->TimeInAir == 2 * p->Jugglers) return false;
    int shiftFrom = shiftOf(p, o->TimeOffset);
    int flight = th->TimeInAir + shiftOf(p, o->TimeOffset + th->TimeInAir) - shiftFrom;
    // before its first throw an object waits in the hand
    float since = t - (o->TimeOffset + shiftFrom);
    return since >= 0.0f && since < flight - p->CarryTime;
}

static void testValidator() {
    const char* valid[] = {"J2:966", "J2:7", "J2:7c", "J2:6", "J2:86277", "J2:786", "J2:975", "J3:8", "J1:3"};
    for (const char* s : valid)
        CHECK(JSValidator::validateJSPattern(const_cast<char*>(s)), "%s should be valid", s);
    const char* invalid[] = {"J2:965", "J2:31", "J9:3", "J0:3", "J2:", "J2:9x", "J3:2"};
    for (const char* s : invalid)
        CHECK(!JSValidator::validateJSPattern(const_cast<char*>(s)), "%s should be invalid", s);
    CHECK(JSValidator::jugglerCount("J3:8") == 3, "J3:8 has 3 jugglers");
    CHECK(JSValidator::jugglerCount("5c") == 1, "5c has 1 juggler");

    int len;
    CHECK(ParsePattern("J2:966", &len) == NULL, "ParsePattern rejects passing sites");
    PASSING_LAYOUT layout;
    free(ParsePatternEx("J2:9c6c6c", &len, &layout));
    char* site = GetCurrentSite();
    CHECK(strcmp(site, "966") == 0 && layout.Jugglers == 2 && len == 3, "J2:9c6c6c strips to 966");
    free(site);
}

static void testStructure() {
    struct { const char* site; int objects; } counts[] = {
        {"J2:966", 7}, {"J2:7", 7}, {"J2:6", 6}, {"J2:86277", 6}, {"J2:786", 7}, {"J2:975", 7}, {"J3:8", 8}};
    for (const auto& c : counts) {
        Pattern p(c.site);
        CHECK(p.info.Objects == c.objects, "%s has %d objects, not %d", c.site, p.info.Objects, c.objects);
        CHECK(p.info.ThrowLen % (2 * p.info.Jugglers) == 0, "%s: whole hand cycles", c.site);
        for (int s = 0; s < p.info.ThrowLen; s++) {
            const THROW_INFO* t = &p.info.pThrowInfo[s];
            CHECK(t->IsPass == (t->TimeInAir % p.info.Jugglers != 0), "%s slot %d pass flag", c.site, s);
        }
    }

    Pattern seven("J2:7");
    for (int s = 0; s < seven.info.ThrowLen; s++)
        CHECK(seven.info.pThrowInfo[s].IsPass, "every throw of J2:7 is a pass");

    // Two cascades side by side: each juggler's objects stay on its side
    Pattern six("J2:6");
    for (int k = 0; k < 600; k++) {
        float t = 50.0f + k * 0.05f;
        for (int i = 0; i < six.info.Objects; i++) {
            POS pos;
            GetObjectPosition(&six.info, i, t, 0.0f, &pos);
            int side = six.info.pObjectInfo[i].TimeOffset % 2;  // slot parity is the juggler
            CHECK(side == 0 ? pos.x < 0.0f : pos.x > 0.0f, "J2:6 object %d crossed over at %g", i, t);
        }
    }

    // Each juggler's hands stay on their own side of the formation
    Pattern three("J3:8");
    for (int k = 0; k < 400; k++) {
        float t = 50.0f + k * 0.05f;
        for (int h = 0; h < 6; h++) {
            POS pos, local;
            int j = h % 3;
            GetHandPositionEx(&three.info, h, t, &pos);
            WorldToJuggler(&three.info, j, &pos, &local);
            CHECK(fabsf(local.x) < 4.0f && local.z > -1.0f && local.z < 2.5f,
                  "J3:8 hand %d strays from its juggler at %g (%g, %g)", h, t, local.x, local.z);
        }
    }
}

// Hands and objects move smoothly (a looser limit where solo patterns with the
// same high throws, such as 8c4c, already jump 0.22 at the throw)
static void testContinuity(const char* site, float limit = 0.15f) {
    Pattern p(site);
    const float start = PatternStartTime(&p.info);
    const float dt = 0.002f;
    const int steps = (int)(p.info.ThrowLen * 2 / dt);
    float maxHand = 0.0f, maxObj = 0.0f, minDot = 1.0f;

    for (int h = 0; h < 2 * p.info.Jugglers; h++) {
        POS prev;
        GetHandPositionEx(&p.info, h, start, &prev);
        for (int k = 1; k < steps; k++) {
            POS pos;
            GetHandPositionEx(&p.info, h, start + k * dt, &pos);
            maxHand = fmaxf(maxHand, dist(pos, prev));
            prev = pos;
        }
    }
    for (int i = 0; i < p.info.Objects; i++) {
        POS prev;
        float handle = p.info.pObjectInfo[i].ObjectType == OBJECT_BALL ? 0.0f : 1.0f;
        GetObjectPosition(&p.info, i, start, handle, &prev);
        for (int k = 1; k < steps; k++) {
            POS pos;
            GetObjectPosition(&p.info, i, start + k * dt, handle, &pos);
            maxObj = fmaxf(maxObj, dist(pos, prev));
            if (handle > 0.0f) {
                float a[3], b[3];
                axis(prev, a);
                axis(pos, b);
                minDot = fminf(minDot, a[0] * b[0] + a[1] * b[1] + a[2] * b[2]);
            }
            prev = pos;
        }
    }
    CHECK(maxHand < limit, "%s: hand jumps %g", site, maxHand);
    CHECK(maxObj < limit, "%s: object jumps %g", site, maxObj);
    CHECK(minDot > 0.95f, "%s: club orientation jumps (dot %g)", site, minDot);
}

// Every hand stays within arm's reach of its shoulder (plus slack: solo
// patterns as old as 5c already overreach by 0.1)
static void testReach(const char* site, float slack = 0.05f) {
    Pattern p(site);
    const float start = PatternStartTime(&p.info);
    const float reach = 1.9f + 2.3f + slack;
    float worst = 0.0f;
    for (int h = 0; h < 2 * p.info.Jugglers; h++) {
        int j = h % p.info.Jugglers, side = h / p.info.Jugglers;
        for (int k = 0; k < p.info.ThrowLen * 50; k++) {
            POS pos, local;
            GetHandPositionEx(&p.info, h, start + k * 0.02f, &pos);
            PlaceJugglers(&p.info, start + k * 0.02f);
            WorldToJuggler(&p.info, j, &pos, &local);
            float dx = local.x - (side ? 0.95f : -0.95f), dy = local.y - 2.1f, dz = local.z + 1.7f;
            worst = fmaxf(worst, sqrtf(dx * dx + dy * dy + dz * dz));
        }
    }
    CHECK(worst <= reach, "%s: a hand is %g from its shoulder", site, worst);
}

// Two objects of a multiplex at t, just thrown together or about to be caught together by one hand, within a
// carry of the hand
static bool together(const PATTERN_INFO* p, int a, int b, float t) {
    const OBJECT_POSITION *oa = &p->pObjectInfo[a], *ob = &p->pObjectInfo[b];
    const THROW_INFO *ta = &p->pThrowInfo[oa->ThrowIndex], *tb = &p->pThrowInfo[ob->ThrowIndex];
    int from = oa->TimeOffset;
    float since = t - (from + shiftOf(p, from));
    float left = ta->TimeInAir + shiftOf(p, from + ta->TimeInAir) - shiftOf(p, from) - p->CarryTime - since;
    return (oa->TimeOffset == ob->TimeOffset && ta->Slot == tb->Slot && since < p->CarryTime) ||
           (oa->TimeOffset + ta->TimeInAir == ob->TimeOffset + tb->TimeInAir &&
            (ta->Slot + ta->TimeInAir) % p->ThrowLen == (tb->Slot + tb->TimeInAir) % p->ThrowLen && left < p->CarryTime);
}

// Objects in the air keep two ball radii apart (a near miss allowed for the hardest patterns), but a multiplex's
// objects near the hand go side by side
static void testSeparation(const char* site, float minimum = 0.68f) {
    Pattern p(site);
    float minDist = 1e9f;
    for (int k = 0; k < p.info.ThrowLen * 40; k++) {
        float t = PatternStartTime(&p.info) + k * 0.025f;
        POS pos[64];
        bool air[64];
        for (int i = 0; i < p.info.Objects; i++) {
            GetObjectPosition(&p.info, i, t, 0.0f, &pos[i]);
            air[i] = inFlight(&p.info, i, t);
        }
        for (int i = 0; i < p.info.Objects; i++)
            for (int j = i + 1; j < p.info.Objects; j++)
                if (air[i] && air[j] && !together(&p.info, i, j, t)) minDist = fminf(minDist, dist(pos[i], pos[j]));
    }
    CHECK(minDist >= minimum, "%s: objects in flight come %g apart", site, minDist);
}

// From the start the animation is given, every hand and object has a place, and no object goes above the
// height the pattern allows for or the highest it is measured to reach
static void testStart(const char* site) {
    Pattern p(site);
    const float start = PatternStartTime(&p.info);
    float top = 0.0f, high = 0.0f, reach = -1e9f;
    bool finite = true;
    for (int i = 0; i < p.info.ThrowLen; i++) top = fmaxf(top, p.info.pThrowInfo[i].FromPos.y);
    top += p.info.Height;
    for (int i = 0; i < p.info.Objects; i++) reach = fmaxf(reach, p.info.pObjectInfo[i].Top[SHAPE_BALL] - 0.34f);
    for (int k = 0; k < p.info.ThrowLen * 50; k++) {
        float t = start + k * 0.02f;
        for (int h = 0; h < 2 * p.info.Jugglers; h++) {
            POS pos;
            GetHandPositionEx(&p.info, h, t, &pos);
            finite = finite && isfinite(pos.x) && isfinite(pos.y) && isfinite(pos.z);
        }
        for (int i = 0; i < p.info.Objects; i++) {
            POS pos;
            GetObjectPosition(&p.info, i, t, 0.0f, &pos);
            finite = finite && isfinite(pos.x) && isfinite(pos.y) && isfinite(pos.z);
            high = fmaxf(high, pos.y);
        }
    }
    CHECK(finite, "%s: every hand and object has a place from %g", site, start);
    CHECK(high <= top * 1.05f, "%s: objects reach %g, above the %g allowed for", site, high, top);
    CHECK(high <= reach + 0.01f, "%s: objects reach %g, above the %g measured", site, high, reach);
}

// The interleaved site and hand shifts a passing notation becomes
static void expectSite(const char* text, const char* site, int jugglers, const int* shifts) {
    int len;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(text, &len, &layout);
    char* got = GetCurrentSite();
    CHECK(ext != NULL && strcmp(got, site) == 0 && layout.Jugglers == jugglers, "%s -> %s (%d jugglers), not %s",
          text, got, layout.Jugglers, site);
    for (int h = 0; shifts && h < 2 * jugglers; h++)
        CHECK(layout.HandShift[h] == shifts[h], "%s: hand %d shift %d, not %d", text, h, layout.HandShift[h], shifts[h]);
    free(got);
    free(ext);
}

static void testNotations() {
    // every juggler starts with the right hand, which may shift its throws
    const int none[16] = {0};
    const int half[4] = {0, 2, 0, 2};
    expectSite("3.5p", "77", 2, none);
    expectSite("4.5p 3 3", "7B6666", 2, half);
    expectSite("4.5pc 3c 3c", "7B6666", 2, half);
    expectSite("J2:3.5p", "77", 2, none);
    expectSite("3.33p", "AAA", 3, none);

    // the second juggler's throws are shifted so both throw together
    const int second[4] = {0, 1, 0, 1};
    // whole-beat Prechac that does not work staggered is read with everyone throwing together
    expectSite("3p 3p 3 3", "36366969", 2, (const int[4]){0, 3, 0, 3});
    const int sync[4] = {0, 3, 0, 3};
    expectSite("4p 3", "7966", 2, second);
    expectSite("<3p|3p>", "39", 2, sync);
    expectSite("<3p 3 3 3|3p 3 3 3>", "36666966", 2, sync);

    // solo sync: the left hand is shifted back to throw with the right
    const int left[2] = {0, -1};
    expectSite("(4c,4c)", "44", 1, left);
    expectSite("(4c,2cx)(2cx,4c)", "4134", 1, left);

    PASSING_PATTERN* p = (PASSING_PATTERN*) malloc(sizeof(PASSING_PATTERN));
    CHECK(ParsePassing("966", p) == 0, "plain sites are not passing notation");
    CHECK(ParsePassing("J2:966", p) == 0, "four-handed sites are not passing notation");
    CHECK(ParsePassing("3b@(-0.5,0)>(1.5,0) 3b@(0.5,0)>(-1.5,0)", p) == 0, "positions are not Prechac");
    CHECK(ParsePassing("3.5p", p) == 1 && p->Jugglers == 2 && p->Rows[0].Count == 1, "3.5p has 2 jugglers");
    CHECK(ParsePassing("3.33p 3 3", p) == 1 && p->Jugglers == 3, "3.33p means 3 jugglers");
    CHECK(ParsePassing("4.5p 3 3", p) == 1 && p->Rows[1].Tokens[1].Start == 5 && p->Rows[1].Tokens[1].Stop == 6,
          "token positions");
    CHECK(ParsePassing("<3p 3|3p 3 3 3>", p) == 1 && p->Rows[1].TextStart == 6 && p->Rows[1].TextStop == 14,
          "bar positions");
    CHECK(ParsePassing("<3p2 3p3|3p1 3|3 3p1>", p) == 1 && p->Formation == FORMATION_FEED && p->Feeder == 0,
          "a feed is recognised");
    CHECK(ParsePassing("4.5pc*2 3c 3c", p) == 1 && strcmp(p->Rows[0].Tokens[0].Throw[0].Suffix, "c*2") == 0,
          "throw syntax after the pass is kept");
    free(p);

    const char* valid[] = {"3.5p", "4.5p 3 3", "4.5pc 3c 3c", "3.67p 3", "4p 3", "<3p|3p>", "<3p 3|3p 3>",
                           "<3p 3 3 3|3p 3 3 3>", "<3p2 3p3|3p1 3|3 3p1>", "(4c,4c)", "(4c,2cx)(2cx,4c)",
                           "4.5pc*2 3c 3c", "4.5pc@(-1,0)>(1,0.5) 3c 3c",
                           "3p 3", "3p 3 3 3", "3p 3p 3 3", "3.5p 4.5p 2.5p"};
    for (const char* s : valid)
        CHECK(JSValidator::validateJSPattern(const_cast<char*>(s)), "%s should be valid", s);
    const char* invalid[] = {"3.5p 3.5p 3 3 3", "4.5 3 3", "<3p|3p 3 3>", "<3p>", "(3c,4c)", "(0x,4)",
                             "<3p9|3p>", "4.5pq 3 3"};
    for (const char* s : invalid)
        CHECK(!JSValidator::validateJSPattern(const_cast<char*>(s)), "%s should be invalid", s);
    CHECK(JSValidator::jugglerCount("<3p2 3p3|3p1 3|3 3p1>") == 3, "the feed has 3 jugglers");

    // solo sync takes throw syntax after the value and its x
    CHECK(JSValidator::validateJSPattern(const_cast<char*>("(4c@(-1,0)>(1,0),4c@(1,0)>(-1,0))")), "positions in sync");
    CHECK(JSValidator::validateJSPattern(const_cast<char*>("(4c*2,4c*2)")), "spins in sync");
    CHECK(JSValidator::validateJSPattern(const_cast<char*>("(4xc,2c)(2c,4xc)")), "x before the object");

    // jugglers who never pass are not a feed
    p = (PASSING_PATTERN*) malloc(sizeof(PASSING_PATTERN));
    CHECK(ParsePassing("<3|3|3>", p) == 1 && p->Formation == FORMATION_AUTO, "no passes, no feed");
    CHECK(ParsePassing("<3p2 3|3p1 3|3 3>", p) == 1 && p->Formation == FORMATION_AUTO, "a feeder feeds everyone");

    // a period too long to lay out is refused, not overflowed
    char longSync[2048] = "<";
    const int counts[] = {61, 59, 53, 47, 43, 41, 37, 31};
    for (int j = 0; j < 8; j++) {
        for (int k = 0; k < counts[j]; k++) strcat(longSync, k == 0 ? "3" : " 3");
        strcat(longSync, j < 7 ? "|" : ">");
    }
    CHECK(ParsePassing(longSync, p) == 1, "long sync parses");
    PASSING_LAYOUT layout;
    CHECK(PassingToSite(p, &layout) == NULL && PassingThrows(p) == -1, "long sync is refused");
    free(p);
    {
        int len;
        EXT_SITE_INFO* ext = ParsePatternEx(longSync, &len, &layout);
        CHECK(ext == NULL, "long sync is refused when juggled");
        free(ext);
    }

    // mirror-image sync throws look the same from either hand: in the box the
    // right 4 (slot 0) mirrors the left 4 (slot 3), the right 2x (2) the left 2x (1)
    struct { const char* site; int a, b; } mirrors[] = {
        {"(4cx,4cx)", 0, 1}, {"(4c,2cx)(2cx,4c)", 0, 3}, {"(4c,2cx)(2cx,4c)", 2, 1}};
    for (const auto& m : mirrors) {
        Pattern sync(m.site);
        const THROW_INFO* r = &sync.info.pThrowInfo[m.a];
        const THROW_INFO* l = &sync.info.pThrowInfo[m.b];
        CHECK(fabsf(r->FromPos.x + l->FromPos.x) < 1e-4f && fabsf(r->ToPos.x + l->ToPos.x) < 1e-4f &&
                  fabsf(r->ToPos.Elev - l->ToPos.Elev) < 0.01f,
              "%s: slots %d and %d are not mirror images", m.site, m.a, m.b);
    }
    CHECK(!JSValidator::validateJSPattern(const_cast<char*>("<3p1 3|3p2 3>")), "a pass to oneself is refused");
    CHECK(!JSValidator::validateJSPattern(const_cast<char*>("1e1p 3")), "only plain numbers");

    // passes of the same length get the same spins
    {
        Pattern every("<3pc|3pc>");
        float elev[2];
        for (int s = 0; s < 2; s++) {
            POS to;
            WorldToJuggler(&every.info, s % 2, &every.info.pThrowInfo[s].ToPos, &to);
            elev[s] = to.Elev;
        }
        CHECK(fabsf(elev[0] - elev[1]) < 0.01f, "<3p|3p> spins the same both ways (%g, %g)", elev[0], elev[1]);
    }
    CHECK(JSValidator::jugglerCount("(4c,4c)") == 1, "solo sync has 1 juggler");
}

// Shorthands are written out in full before anything parses them
static void expectExpansion(const char* text, const char* full) {
    JML_CHAR* got = JMSiteValidator::expandShorthand(text);
    if (full == NULL)
        CHECK(got == NULL, "%s has no shorthand, not %s", text, got);
    else
        CHECK(got != NULL && strcmp(got, full) == 0, "%s -> %s, not %s", text, full, got ? got : "(none)");
    delete[] got;
}

// Hands specifiers and crossing throws in the bars notation, as in Juggling Lab: a throw lands in the hand
// a self throw of its length reaches, "x" making it the other one, and the receiver must throw from that hand
static void testHands() {
    const int second[4] = {0, 1, 0, 1};
    // 2-count with 7: the second juggler starts with the left hand, which is Prechac's 4p 3
    expectSite("<R 4xp 3|L 3 4xp>", "7966", 2, second);
    expectSite("<R4xpc 3c|L3c 4xpc>", "7966", 2, second);
    // a specifier may follow a throw without a space
    expectSite("<4xp L3|L3 R4xp>", "7966", 2, second);
    expectSite("<4xpL3|L3R4xp>", "7966", 2, second);
    expectSite("<[4xp/2]L3|L3R[4xp/2]>", "[74][94]66", 2, second);
    expectSite("<L3p 3|L3p 3>", "6675", 2, (const int[4]){2, 1, 2, 1});
    // a later specifier must agree with a row starting from the right
    expectSite("<3 L3|3 3>", "6666", 2, (const int[4]){0, 3, 0, 3});
    // mirror images both work: short crossed passes between jugglers starting with opposite hands
    expectSite("<R2xp 2xp|L2xp 2xp>", "3535", 2, (const int[4]){0, 1, 0, 1});
    expectSite("<L2xp 2xp|R2xp 2xp>", "3535", 2, (const int[4]){2, 3, 2, 3});
    // passes too long for the first layout fit with a juggler laid out two throws earlier
    expectSite("<3 3|R6xp5 6xp5|3 3|3 3|L6xp2 6xp2>", "FSFFWFSFFW", 5, NULL);
    // ... or several throws earlier, one juggler further than the next
    expectSite("<R13xp2 13xp2|L13xp3 13xp3|R2p1 2p1>", "VVMVVM", 3, NULL);
    {
        int len;
        PASSING_LAYOUT layout;
        EXT_SITE_INFO* ext = ParsePatternEx("<3pc@(1e0,0)>(-1e0,0)|3pc>", &len, &layout);
        CHECK(ext != NULL && len == 2, "positions in a suffix may use exponents");
        free(ext);
        // spins and snatches without an object letter, and modifiers after a space
        for (const char* site : {"<3p*1|3p*1>", "<3p/(1,0)|3p/(1,0)>", "4.5p*1 3 3", "<R4xp*1 3|L3 4xp/(1,0)>",
                                 "(4c @(0,0)>(0,0),4c)", "(4 *2,4)", "<[3pc @(0,0)>(0,0)/3] 3 3|3p 3 3>",
                                 "([4c4c 4c],4c)", "([4c*1 4c/4c],4c)", "<R\t4xp 3|L\t3 4xp>",
                                 "([4c4c@(0,0)>(0,0)4c],4c)", "([4c/(1,0)4c/4c],4c)", "4.5p [3*1 /3] 3",
                                 "<3pc@(\t1,0)>(-1,0)|3pb>", "<R 4xp\n3|L 3\r\n4xp>",
                                 "\n<R4xp 3|L3 4xp>\r\n"}) {
            ext = ParsePatternEx(site, &len, &layout);
            CHECK(ext != NULL, "%s is juggled", site);
            // a multiplex stays one: its throws after the first are chained to it
            int members = 0;
            for (int i = 0; ext != NULL && i < len; i++)
                for (int m = ext[i].NextMember; m >= 0; m = ext[m].NextMember) members++;
            CHECK((strchr(site, '[') != NULL) == (members > 0), "%s: %d multiplex throws", site, members);
            free(ext);
        }
        {
            // positions and spins are read, not dropped
            ext = ParsePatternEx("([4c4c@(0,0)>(0,0)4c],4c)", &len, &layout);
            int given = 0;
            for (int i = 0; ext != NULL && i < len; i++)
                for (int m = i; m >= 0; m = ext[m].NextMember) given += (ext[m].Flags & HAS_TO_POS) != 0;
            CHECK(given > 0, "the sync multiplex keeps its positions");
            free(ext);
        }
        // a redundant hand leaves the positions a pass is given where they are
        {
            Pattern plain("<4pb@(-2,1)>(2,1) 3b|3b 4pb>"), handed("<R4pb@(-2,1)>(2,1) 3b|3b 4pb>");
            const THROW_INFO *a = &plain.info.pThrowInfo[0], *b = &handed.info.pThrowInfo[0];
            CHECK(dist(a->FromPos, b->FromPos) < 1e-4f && dist(a->ToPos, b->ToPos) < 1e-4f,
                  "R keeps the given positions: from %g, to %g", dist(a->FromPos, b->FromPos),
                  dist(a->ToPos, b->ToPos));
        }
        // ... and so does catching a multiplex together
        {
            Pattern given("<R[4xpb@(0.51,0.27)>(1.0,0.6)/4xpb] [6xpb/2b]|L[7b/5xpb] [7xpb/5xpb]>");
            bool found = false;
            for (int k = 0; k < given.info.Throws; k++) {
                POS local;
                WorldToJuggler(&given.info, 1, &given.info.pThrowInfo[k].ToPos, &local);
                found = found || (given.info.pThrowInfo[k].GivenCatch && fabsf(local.x - 1.0f) < 1e-4f &&
                                  fabsf(local.y - 0.6f) < 1e-4f);
            }
            CHECK(found, "the given multiplex catch stays at (1, 0.6)");
        }
        {
            // the hand goes for the catch the pattern gives, so it is there when the ball is
            Pattern given("<R[3xpb/3xpb@(-0.7,0)>(0.8,0.4)] 2b|L2b [3xpb/3xpb]>");
            int checked = 0;
            for (int k = 0; k < given.info.Throws; k++) {
                const THROW_INFO* t = &given.info.pThrowInfo[k];
                if (!t->GivenCatch) continue;
                const THROW_INFO* beat = &given.info.pThrowInfo[(t->Slot + t->TimeInAir) % given.info.ThrowLen];
                CHECK(beat->CatchFrom == k, "the hand catches throw %d, not %d", k, beat->CatchFrom);
                checked++;
            }
            CHECK(checked > 0, "a given multiplex catch is found");
        }
        // ... and so does keeping passes apart
        {
            Pattern given("<R7xpb@(-1.2,0)>(-1.2,-0.7) 2b|L6xpb 3b>");
            POS local;
            WorldToJuggler(&given.info, 1, &given.info.pThrowInfo[0].ToPos, &local);
            CHECK(fabsf(local.x + 1.2f) < 1e-4f && fabsf(local.y + 0.7f) < 1e-4f, "the given catch stays at (%g, %g)",
                  local.x, local.y);
        }
        // reading a pattern's suffixes leaves the site being juggled alone
        ext = ParsePatternEx("J2:39", &len, &layout);
        free(ext);
        PASSING_PATTERN* q = (PASSING_PATTERN*) malloc(sizeof(PASSING_PATTERN));
        ParsePassing("<3pc|3pc>", q);
        free(q);
        char* current = GetCurrentSite();
        CHECK(strcmp(current, "39") == 0, "the current site is still 39, not %s", current);
        free(current);
    }

    const char* rejected[] = {
        "<4xp 3|3 4xp>",    // a crossed pass to a juggler throwing from the other hand on that beat
        "<R 3 3x|3 3>",     // a crossing 3 that lands back in the throwing hand
        "<R3 3 3|3 3 3>",   // an odd bar starting each time with the right: the right hand throws twice in a row
        "<L3p|R3p>",        // the same with one throw a bar
        "<R3 R3|3 3>",      // two right-hand throws in a row
        "<3 R3|3 3>",       // the row starts with the right, so its second throw is from the left
        "<R1 2xpcR3|L2xp 1>", // a suffix running into another throw
        "<R4xp@(0,0)>(0,0)2 3|L3 4xp>",
        "<R[4xp@(0,0)>(0,0)4/2] [4xp/2]|L[4xp/2] [4xp/2]>",
        "<R5xpc*1[ 5xpc*1]|L4xp 4xp>",
        "(4c[,4c)(4c,4c])",
        "<0x 3 3|3 3 3>",   // nothing to cross
        "<3 3|L",           // a specifier with no throw after it
        "<3 3|3 L>",
    };
    for (const char* site : rejected) {
        int len;
        PASSING_LAYOUT layout;
        EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
        CHECK(ext == NULL, "%s is rejected", site);
        free(ext);
    }
    PASSING_PATTERN* p = (PASSING_PATTERN*) malloc(sizeof(PASSING_PATTERN));
    CHECK(ParsePassing("4xp 3", p) == 0, "Prechac has no crossing throws");
    {
        // ... but a wrong one is wrong, not a solo site
        char wrong[] = "2p 2c2", solo[] = "2x 3p 3 3 7";
        CHECK(!JSValidator::validateJSPattern(wrong), "2p 2c2 is not juggled");
        CHECK(JSValidator::validateJSPattern(solo), "2x 3p 3 3 7 is juggled as a solo site");
    }
    {
        int len;
        PASSING_LAYOUT layout;
        EXT_SITE_INFO* ext = ParsePatternEx("2x 3p 3 3 7", &len, &layout);
        CHECK(ext != NULL, "a crossing throw outside bars is left to the solo site");
        free(ext);
    }
    CHECK(ParsePassing("<R 4xp 3|L 3 4xp>", p) == 1 && p->Rows[1].Tokens[0].Hand == 1 &&
              p->Rows[1].Tokens[0].Start == 2 && p->Rows[0].Tokens[0].Throw[0].Cross == 1,
          "the bars keep the hands, crossings and where each throw is written");
    free(p);
}

// Juggling Lab's sync pairs in bars: the left hand's throw first, both thrown together every other beat
static void testSyncRows() {
    const int sync[4] = {0, 3, -2, 1};
    expectSite("<(4x,4xp)|(4x,4xp)>", "7D66", 2, sync);
    expectSite("<(4xpc,4xc)|(4xpc,4xc)>", "AA39", 2, sync);
    expectSite("<( 4x , 4xp )|(4x,4xp)>", "7D66", 2, sync);
    expectSite("<(4x,4xp2)|(4x,4xp1)>", "7D66", 2, sync);
    expectSite("<(4x,4xp)(4,4)|(4x,4xp) (4,4)>", "78688D86", 2, sync);
    expectSite("<([4xpc/2c],2xc)|([4xpc/2c],2xc)>", "66[34][94]", 2, sync);
    expectSite("<(4xc@(1,0)>(0,0),4xpc)|(4x,4xp)>", "7D66", 2, sync);
    expectSite("<(4xc @(1,0)>(0,0) ,4xpc )|(4x,4xp)>", "7D66", 2, sync);
    expectSite("<\t(4x,4xp)|\n(4x,4xp)\r\n>", "7D66", 2, sync);
    expectSite("<([4xpc/2c] ,2xc)|([4xpc/2c],2xc)>", "66[34][94]", 2, sync);
    expectSite("<(4x c,4xp c)|(4x,4xp)>", "7D66", 2, sync);
    expectSite("<([ 4xpc/ 2c],2xc)|([4xpc/2c],2xc)>", "66[34][94]", 2, sync);
    expectSite("<(4xc\t@(1,0)>(0,0),4xpc)|(4x,4xp)>", "7D66", 2, sync);
    // Juggling Lab's compact multiplex in a pair, each throw one character: "[44x]", "[4p23]" (4p2 and 3)
    expectSite("<([4xpc2c],2xc)|([4xpc 2c],2xc)>", "66[34][94]", 2, sync);
    expectSite("<(4p,2)(2x,[44x])|(4p,2)(2x,[44x])>", "4[8A]52[8A]42B", 2, sync);
    expectSite("<([4c*2A],2)|(2,2)>", "44[8K]4", 2, sync);
    expectSite("<([4c/ (1,0)/2c],2)|(2,2)>", "44[84]4", 2, sync);  // a snatch, then the next throw
    // ... elsewhere a multiplex keeps its '/', so a lone bracket is one throw
    expectSite("<[11]|[11]>", "MM", 2, NULL);
    expectSite("[4.5p] 3 3", "7B6666", 2, NULL);
    // one juggler sync, the other not: an odd pass lands on the other's beat
    expectSite("<(4,3p)|4p 3>", "3B86", 2, (const int[4]){0, 3, -2, 3});
    expectSite("<(4x,4xp)|(4x,4xp)|(4x,4xp)>", "AGJ999", 3, NULL);
    for (const char* site : {"<(4x,4xp)|(4x,4xp)>", "<(4,3p)|4p 3>", "<([4xpc/2c],2xc)|([4xpc/2c],2xc)>"})
        CHECK(JSValidator::validateJSPattern(const_cast<char*>(site)), "%s is valid", site);

    const char* rejected[] = {
        "<(4x,4xp) 3|3 3 3>",    // a bar is sync or not throughout
        "<3 (4x,4xp)|3 3 3>",
        "<R(4x,4xp)|(4x,4xp)>",  // a sync pair has its hands
        "<(L4x,4xp)|(4x,4xp)>",
        "<(4x,4xp)*|(4x,4xp)>",
        "<(4,4)!|(4,4)>",
        "<(4x,4xp)|(4x,4xp)",
        "<(4x,4xp|(4x,4xp)>",
        "<(4x,4xp,4)|(4x,4xp)>",
        "<(4x,4xp)|(4x,4xp)>x",
        "<(3p,4)|(3p,4)>",       // a pass landing between the receiver's beats
        "<(4x,4xp)|3 3>",        // ... or in the hand that does not throw then
        "<(4xp,4x)(4x,4xp)|(4x,4xp)(4xp,4x)>",
    };
    for (const char* site : rejected) {
        int len;
        PASSING_LAYOUT layout;
        EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
        CHECK(ext == NULL || !JSValidator::validateJSPattern(const_cast<char*>(site)), "%s is rejected", site);
        free(ext);
    }

    {
        // a multiplex thrown higher to miss the other hand's throw goes up together
        for (const char* site : {"<([4pb/4b],4pb)|([4pb/4b],4pb)>", "<([4pb/4b@(1,0)>(1,0)],4pb)|([4pb/4b],4pb)>"}) {
            Pattern lifted(site);
            for (int k = 0; k < lifted.info.ThrowLen; k++)
                for (int m = lifted.info.pThrowInfo[k].NextMember; m >= 0; m = lifted.info.pThrowInfo[m].NextMember)
                    CHECK(fabsf(lifted.info.pThrowInfo[m].FromPos.y - lifted.info.pThrowInfo[k].FromPos.y) < 1e-4f,
                          "%s: the multiplex at %d is thrown from one height", site, k);
        }
    }

    PASSING_PATTERN* p = (PASSING_PATTERN*) malloc(sizeof(PASSING_PATTERN));
    CHECK(ParsePassing("<(4x,4xp)|3p 3>", p) == 1 && p->Rows[0].Sync && !p->Rows[1].Sync &&
              p->Rows[0].Tokens[0].Throw[0].To != PASSING_SELF && p->Rows[0].Tokens[1].Throw[0].To == PASSING_SELF &&
              p->Rows[0].Tokens[0].Start == 0 && p->Rows[0].Tokens[1].Stop == 8,
          "a pair is the right hand's throw, then the left's, both where the pair is written");
    free(p);
}

static void testShorthands() {
    expectExpansion("(6x,4)*", "(6x,4)(4,6x)");
    expectExpansion(" (4,2x)(2x,4)* ", "(4,2x)(2x,4)(2x,4)(4,2x)");
    expectExpansion("([44x],2)*", "([44x],2)(2,[44x])");
    expectExpansion("(4c@(-1,0)>(1,0),2cx*2)*", "(4c@(-1,0)>(1,0),2cx*2)(2cx*2,4c@(-1,0)>(1,0))");
    expectExpansion("<3p|3p><3|3>", "<3p 3|3p 3>");
    expectExpansion("<3p2|3p1|3> <3p3|3|3p1>", "<3p2 3p3|3p1 3|3 3p1>");
    expectExpansion("<3p 3|3p 3><3|3>", "<3p 3 3|3p 3 3>");
    expectExpansion("<3pc@(1,0)>(-1,0)|3pc><3c|3c>", "<3pc@(1,0)>(-1,0) 3c|3pc 3c>");
    expectExpansion("<R|L><4xp|3><3|4xp>", "<R 4xp 3|L 3 4xp>");
    expectExpansion("<R|L>\t<4xp|3>\t<3|4xp>", "<R 4xp 3|L 3 4xp>");
    expectExpansion("<R|L>\n<4xp|3>\r\n<3|4xp>", "<R 4xp 3|L 3 4xp>");
    expectExpansion("<R|L><4xp 3|[3/2] 4xp>", "<R 4xp 3|L [3/2] 4xp>");
    expectExpansion("<(4x,4xp)|(4x,4xp)><(4,4)|(4,4)>", "<(4x,4xp) (4,4)|(4x,4xp) (4,4)>");
    expectExpansion("<(4,3p)|4p 3><(4x,4xc@(1,0)>(0,0))|4 4>", "<(4,3p) (4x,4xc@(1,0)>(0,0))|4p 3 4 4>");
    expectExpansion("<(4x,4xp)(4,4)|3 3 3 3><(4,4)|3 3>", "<(4x,4xp)(4,4) (4,4)|3 3 3 3 3 3>");
    expectExpansion("<(4x,4xp)|3><3|3>", NULL);
    expectExpansion("<(4x|(4x><,4xp)|,4xp)>", NULL);  // a pair split between groups
    expectExpansion("<(4,4)|3 [3><(4,4)|3] 3>", NULL);  // ... or a multiplex
    // Juggling Lab's hands-exchanged repeat for sync bars, after joining any beat groups
    expectExpansion("<(4x,2xp)|(4x,2xp)>*", "<(4x,2xp)(2xp,4x)|(4x,2xp)(2xp,4x)>");
    expectExpansion("<(4,2x)|(4,2x)><(4xp,4x)|(4xp,4x)>*",
                    "<(4,2x) (4xp,4x)(2x,4)(4x,4xp)|(4,2x) (4xp,4x)(2x,4)(4x,4xp)>");
    expectExpansion("<([4xp/2],2xc@(1,0)>(0,0))|(2,2)>*",
                    "<([4xp/2],2xc@(1,0)>(0,0))(2xc@(1,0)>(0,0),[4xp/2])|(2,2)(2,2)>");
    expectExpansion("<(4,4)|3 3>*", NULL);  // only sync bars
    {
        JML_CHAR* full = JMSiteValidator::expandShorthand("<(4,2xp)|(4,2xp)>*");
        CHECK(full != NULL && JSValidator::validateJSPattern(full), "<(4,2xp)|(4,2xp)>* is juggled");
        if (full != NULL) expectSite(full, "88317588", 2, NULL);
        delete[] full;
    }
    expectExpansion("<(4x,2xp)\n(2xp,4x)|(4x,2xp)\r\n(2xp,4x)>*",
                    "<(4x,2xp)\n(2xp,4x)(2xp,4x)(4x,2xp)|(4x,2xp)\r\n(2xp,4x)(2xp,4x)(4x,2xp)>");
    {
        JML_CHAR* full = JMSiteValidator::expandShorthand("<R|L><4xp\n3|3\n4xp>");
        int len;
        PASSING_LAYOUT layout;
        EXT_SITE_INFO* ext = full ? ParsePatternEx(full, &len, &layout) : NULL;
        CHECK(ext != NULL, "line breaks inside a group: %s", full ? full : "(none)");
        free(ext);
        delete[] full;
    }
    // every juggler takes as many beats in each group
    expectExpansion("<R|L3><4xp|R><3|4xp>", NULL);
    const char* none[] = {"531", "(4,4)", "(4,4)(4,4)", "<3p 3|3p 3>", "J2:966", "5c*2", "(4c*2,4c*2)",
                          "<3p|3p><3|3|3>", "<3p|3p><>", "<3p|3p> 3", "(6x,4", "(6x,4,2)*", "*", ""};
    for (const char* s : none) expectExpansion(s, NULL);

    // the long form is what gets juggled
    struct { const char* shorthand; const char* site; int jugglers; } same[] = {
        {"<3p|3p><3|3>", "3966", 2}, {"<3p2|3p1|3> <3p3|3|3p1>", "4E959D", 3}};
    for (const auto& c : same) {
        JML_CHAR* full = JMSiteValidator::expandShorthand(c.shorthand);
        CHECK(full != NULL && JSValidator::validateJSPattern(full), "%s is valid", c.shorthand);
        if (full != NULL) expectSite(full, c.site, c.jugglers, NULL);
        delete[] full;
    }
    JML_CHAR* sync = JMSiteValidator::expandShorthand("(6x,4)*");
    CHECK(sync != NULL && JMSiteValidator::validateSite(sync), "(6x,4)* is a valid sync site");
    delete[] sync;
}

// Throws of 10-35 as A-Z in the bars of "<...>"
static void testRowLetters() {
    const int sync[4] = {0, 3, 0, 3};
    expectSite("<A 2 3|A 2 3>", "K64K64", 2, NULL);
    CHECK(JSValidator::validateJSPattern(const_cast<char*>("<A 2 3|A 2 3>")), "<A 2 3|A 2 3> is valid");
    expectSite("<B|B>", "MM", 2, sync);
    const char* invalid[] = {"<a 3|3 a>", "<A3 3|3 A3>", "<A.5p|A.5p>"};
    for (const char* s : invalid)
        CHECK(!JSValidator::validateJSPattern(const_cast<char*>(s)), "%s should be invalid", s);
    PASSING_PATTERN* p = (PASSING_PATTERN*) malloc(sizeof(PASSING_PATTERN));
    CHECK(ParsePassing("Ap 3", p) == 0, "letters are not Prechac");
    free(p);
}

// In a J<n>: site, A-Z are always throws and objects are lower case
static void testPrefixedSites() {
    int len;
    PASSING_LAYOUT layout;
    CHECK(!JSValidator::validateJSPattern(const_cast<char*>("J2:a")), "J2:a is not a site");
    CHECK(!JSValidator::validateJSPattern(const_cast<char*>("J2:bb")), "J2:bb is not a site");
    CHECK(JSValidator::validateJSPattern(const_cast<char*>("J2:B6666B6666")), "J2:B6666B6666 is valid");
    EXT_SITE_INFO* ext = ParsePatternEx("J2:B6666B6666", &len, &layout);
    char* site = GetCurrentSite();
    CHECK(ext != NULL && len == 10 && strcmp(site, "B6666B6666") == 0, "J2:B6666B6666 has 10 throws, not %s", site);
    free(site);
    free(ext);
    const char* same[][2] = {{"J2:9c7c5c", "975"}, {"J2:Ac6c6c6c2c", "A6662"}, {"J2:7Bc", "7B"}};
    for (const auto& c : same) {
        ext = ParsePatternEx(c[0], &len, &layout);
        site = GetCurrentSite();
        CHECK(ext != NULL && strcmp(site, c[1]) == 0, "%s -> %s, not %s", c[0], c[1], site);
        free(site);
        free(ext);
    }
    // the legacy solo reading is unchanged: upper-case objects, lower-case throws
    ext = ParsePatternEx("5C3B4R", &len, &layout);
    CHECK(ext != NULL && len == 3 && ext[0].ObjectType == OBJECT_CLUB, "5C3B4R has clubs, balls and rings");
    free(ext);
    CHECK(JSValidator::validateJSPattern(const_cast<char*>("zc")), "zc is still valid");
}

// Fields a pattern leaves out come from each slot's own defaults, and a
// snatch is sideways for the catcher
static void testGivenPositions() {
    Pattern p("J2:6c@(0,0)>(0,0)/(5,0)");
    for (int s = 0; s < 4; s++) {
        const THROW_INFO* t = &p.info.pThrowInfo[s];
        POS from;
        WorldToJuggler(&p.info, s % 2, &t->FromPos, &from);
        float rot = NormaliseRot(from.Rot);
        CHECK(fabsf(rot - (s < 2 ? 27.0f : -27.0f)) < 0.01f, "slot %d keeps its side's rotation (%g)", s, rot);
        CHECK(fabsf(from.x) < 1e-4f, "slot %d throws from the given x", s);
        CHECK(fabsf(t->ToVelocity.x) < 1e-4f && fabsf(fabsf(t->ToVelocity.z) - 5.0f) < 1e-4f,
              "slot %d snatch turned with the catcher", s);
    }    // a pass's given catch stays where it is while passes are moved apart
    Pattern pass("J2:7b@(0,0)>(0,0)");
    for (int s = 0; s < pass.info.ThrowLen; s++) {
        const THROW_INFO* t = &pass.info.pThrowInfo[s];
        POS to;
        WorldToJuggler(&pass.info, (s + t->TimeInAir) % 2, &t->ToPos, &to);
        CHECK(fabsf(to.x) < 1e-4f, "J2:7b@(0,0)>(0,0): slot %d is caught at x %g, not 0", s, to.x);
    }
}

// Library patterns that do not yet keep to the limits below, each held where it is now so it gets no worse:
// the room passes keep in the air (at each feed width, for a feed; elsewhere only the default width counts),
// how far a hand reaches beyond the arm and how far it jumps
struct KnownLimits {
    const char* site;
    float separation[FEED_WIDTHS];
    float reach, jump;
};
static const KnownLimits kKnown[] = {
    {"J2:Ac4c7c", {0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f}, 0.17f, 0.15f},
};

// Every JuggleSaver site in the library's Passing and Synchronous categories juggles cleanly
static void testLibrary(const char* dir) {
    Library lib = readLibrary(dir);
    for (const std::string& e : lib.errors) CHECK(false, "library: %s", e.c_str());
    int passing = 0, sync = 0;
    for (const LibraryPattern& p : lib.patterns) {
        bool inPassing = lib.inCategory(p, "passing") || lib.inCategory(p, "bounce-passing");
        bool inSync = !inPassing && (lib.inCategory(p, "synchronous") || lib.inCategory(p, "bounce-sync"));
        if ((!inPassing && !inSync) || !p.hasJs) continue;
        std::vector<std::string> sites = {p.js.site};
        for (const auto& s : p.js.sites) sites.push_back(s.second);
        for (const std::string& text : sites) {
        char* site = const_cast<char*>(text.c_str());
        CHECK(JSValidator::validateJSPattern(site), "library pattern %s is valid", site);
        CHECK(inSync || JSValidator::jugglerCount(site) > 1, "library pattern %s has several jugglers", site);
        if (JSValidator::validateJSPattern(site)) {
            // library patterns may touch in the air and stretch as far as the
            // solo 5c does; the fixed test patterns above keep the strict limits
            KnownLimits limits = {site, {0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f}, inSync ? 0.25f : 0.15f,
                                  inSync ? 0.25f : 0.15f};
            for (const KnownLimits& k : kKnown)
                if (strcmp(k.site, site) == 0) limits = k;
            // a feed at every width the apps offer
            bool feed = Pattern(site).info.Formation == FORMATION_FEED;
            for (int width = feed ? 0 : FEED_WIDTH_DEFAULT; width < (feed ? FEED_WIDTHS : FEED_WIDTH_DEFAULT + 1);
                 width++) {
                SetFeedWidth(width);
                testContinuity(site, limits.jump);
                testReach(site, limits.reach);
                if (inPassing) testSeparation(site, limits.separation[width]);
            }
            SetFeedWidth(FEED_WIDTH_DEFAULT);
        }
        (inSync ? sync : passing)++;
        }
    }
    CHECK(passing > 0 && sync > 0, "the library's Passing (%d) and Synchronous (%d) patterns are checked", passing, sync);
}

// Feeds stand 6 to 8.5 units apart (about 1.3 m to 1.8 m) and keep their clubs apart at every width
static void testFeedWidths() {
    const char* feed = "<3p2c 3p3c 3p4c|3p1c 3c 3c|3c 3p1c 3c|3c 3c 3p1c>";
    CHECK(GetFeedWidth() == FEED_WIDTH_DEFAULT && fabsf(FeedWidthMetres(FEED_WIDTH_DEFAULT) - 1.58f) < 0.01f,
          "feeds start about 1.6 m apart");
    for (int width = 0; width < FEED_WIDTHS; width++) {
        SetFeedWidth(width);
        Pattern p(feed);
        CHECK(p.info.Formation == FORMATION_FEED, "the feed formation is used");
        float dx = p.info.Placement[1].x - p.info.Placement[2].x;
        float dz = p.info.Placement[1].z - p.info.Placement[2].z;
        float gap = sqrtf(dx * dx + dz * dz);
        CHECK(fabsf(gap - (6.0f + 0.5f * width)) < 0.01f, "width %d: neighbours %g apart", width, gap);
        CHECK(fabsf(FeedWidthMetres(width) - gap * 0.4f / 1.9f) < 0.01f, "width %d in metres", width);
        testSeparation(feed, 0.6f);
        testSeparation("<3p2c 3p3c|3p1c 3c|3c 3p1c>", 0.6f);
    }
    SetFeedWidth(-1);
    CHECK(GetFeedWidth() == 0, "widths below the narrowest clamp");
    SetFeedWidth(99);
    CHECK(GetFeedWidth() == FEED_WIDTHS - 1, "widths above the widest clamp");
    SetFeedWidth(FEED_WIDTH_DEFAULT);
}

// No object in flight comes within a ball and a head's width of a juggler's head
static void testHeads(const char* site) {
    Pattern p(site);
    float nearest = 1e9f;
    for (int k = 0; k < p.info.ThrowLen * 40; k++) {
        float t = PatternStartTime(&p.info) + k * 0.025f;
        for (int i = 0; i < p.info.Objects; i++) {
            POS pos;
            GetObjectPosition(&p.info, i, t, 0.0f, &pos);
            if (!inFlight(&p.info, i, t)) continue;
            PlaceJugglers(&p.info, t);
            for (int j = 0; j < p.info.Jugglers; j++) {
                POS local;
                WorldToJuggler(&p.info, j, &pos, &local);
                float dy = local.y - 3.35f, dz = local.z + 1.7f;
                nearest = fminf(nearest, sqrtf(local.x * local.x + dy * dy + dz * dz));
            }
        }
    }
    CHECK(nearest >= 0.95f, "%s: an object in flight comes %g from a head", site, nearest);
}

static float facingDot(const JUGGLER_PLACEMENT& from, const JUGGLER_PLACEMENT& to) {
    float dx = to.x - from.x, dz = to.z - from.z, d = sqrtf(dx * dx + dz * dz);
    return (dx * sinf(from.Facing * PI / 180.0f) + dz * cosf(from.Facing * PI / 180.0f)) / d;
}

static float apart(const JUGGLER_PLACEMENT& a, const JUGGLER_PLACEMENT& b) {
    return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z));
}

// Formations named after the throws: where each stands, and their passes juggle cleanly over the heads in
// the way
static void testFormations() {
    struct { const char* site; bool valid; } parsed[] = {
        {"<3p 3|3p 3> @line", true}, {"<3p 3|3p 3>@LINE", true}, {"<3p 3|3p 3> @back-to-back", true},
        {"<3p 3|3p 3> @side-by-side", true}, {"<3p2 3|3p1 3p3|3 3p2> @Y", true}, {"<3p2 3|3p1 3p3|3 3p2> @w", true},
        {"<3p2 3|3p1 3p3|3 3p2> @circle", true}, {"<3p2 3|3p1 3p3|3 3p2> @feed", true},
        {"<3p 3|3p 3> @body=(90).|(270,-125).", true}, {"<3p 3|3p 3> @body={(0,-30).|(180,30).}", true},
        {"<3p 3|3p 3> @Y", false}, {"<3p 3|3p 3> @nowhere", false}, {"3 @line", false}, {"<3p 3|3p 3> @", false},
        {"<3p 3|3p 3> @body=(90,x).|(270).", false}, {"<3p 3|3p 3> @body=(90).(0).|(270).", true},
        {"<3p2 3|3p1 3p3|3 3p2> @weave", false}, {"<3p 3|3p 3|3p 3|3p 3> @weave", false},
        {"8b@(0.5,0.5)>(-2.5,0.5) 8b@(-0.5,0.5)>(2.5,0.5)", true},
    };
    for (const auto& c : parsed) {
        bool valid = JSValidator::validateJSPattern(const_cast<char*>(c.site));
        CHECK(valid == c.valid, "%s is %s", c.site, c.valid ? "a pattern" : "not a pattern");
    }
    CHECK(JSValidator::jugglerCount("<3p2 3|3p1 3p3|3 3p2> @W") == 3, "a formation leaves the jugglers as they are");
    {
        Pattern p("<3p 3|3p 3|3p 3|3p 3|3p 3> @line");
        const JUGGLER_PLACEMENT* q = p.info.Placement;
        CHECK(fabsf(apart(q[0], q[1]) - 9.0f) < 0.01f && facingDot(q[0], q[1]) > 0.99f && facingDot(q[1], q[0]) > 0.99f,
              "a line's first two face each other a pass apart");
        CHECK(facingDot(q[2], q[0]) > 0.99f && facingDot(q[3], q[1]) > 0.99f && facingDot(q[4], q[1]) > 0.99f,
              "the rest of a line stand behind them, facing the other way along it");
    }
    {
        Pattern p("<3p 3|3p 3|3p 3|3p 3> @Y");
        const JUGGLER_PLACEMENT* q = p.info.Placement;
        CHECK(facingDot(q[2], q[0]) > 0.99f && facingDot(q[3], q[0]) > 0.99f && fabsf(apart(q[2], q[0]) - 9.0f) < 0.01f,
              "a Y's arms face the fork a pass away");
        CHECK(facingDot(q[1], q[0]) > 0.99f && facingDot(q[0], q[2]) > 0.8f, "a Y's stem faces its arms");
    }
    {
        Pattern p("<3p 3|3p 3|3p 3|3p 3|3p 3> @W");
        const JUGGLER_PLACEMENT* q = p.info.Placement;
        for (int j = 0; j + 1 < 5; j++)
            CHECK(fabsf(apart(q[j], q[j + 1]) - 9.0f) < 0.01f && facingDot(q[j], q[j + 1]) > 0.7f,
                  "a W's neighbours %d and %d face each other a pass apart", j, j + 1);
    }
    {
        Pattern p("<3p 3|3p 3|3p 3|3p 3> @back-to-back");
        for (int j = 0; j < 4; j++) {
            JUGGLER_PLACEMENT centre = {0.0f, 0.0f, 0.0f};
            CHECK(facingDot(p.info.Placement[j], centre) < -0.99f,
                  "back to back, %d faces out", j);
        }
    }
    {
        Pattern p("<3p 3|3p 3|3p 3> @side-by-side");
        const JUGGLER_PLACEMENT* q = p.info.Placement;
        CHECK(q[0].Facing == q[1].Facing && q[1].Facing == q[2].Facing && fabsf(facingDot(q[0], q[1])) < 0.01f,
              "side by side, all face the same way");
    }
    {
        // Juggling Lab's line: its first faces the second, from the same side
        Pattern p("<3p 3|3p 3> @body=(90).|(270,-125).");
        const JUGGLER_PLACEMENT* q = p.info.Placement;
        CHECK(facingDot(q[0], q[1]) > 0.99f && facingDot(q[1], q[0]) > 0.99f && q[1].x > q[0].x,
              "body positions face each other, the second on the right");
    }
    const char* sites[] = {"<3pc 3c|3pc 3c> @line", "<3p2c 3p3c|3p1c 3c|3c 3p1c> @line",
                           "<3p2c 3c|3p1c 3p3c|3c 3p2c> @line", "<3p2c 3p3c|3p1c 3c|3c 3p1c> @Y",
                           "<3p2c 3c|3p1c 3p3c|3c 3p2c> @W", "<3pc 3c|3pc 3c> @back-to-back",
                           "<3p2c 3p3c|3p1c 3c|3c 3p1c> @back-to-back", "<3pc 3c|3pc 3c> @side-by-side",
                           "<3p2c 3c|3p1c 3p3c|3c 3p2c> @side-by-side", "<3pc 3c|3pc 3c> @body=(90).|(270,-125)."};
    for (const char* s : sites) {
        testContinuity(s);
        testReach(s);
        // passes either way between jugglers side by side cross where they meet
        testSeparation(s, strstr(s, "side-by-side") ? 0.55f : 0.6f);
        testStart(s);
        testHeads(s);
    }
}

// Jugglers on the move: where they are between the places given, the site long enough for them to come
// round, the throws from and to where they are then, and the weave
static void testMoving() {
    {
        Pattern p("<3pc 3c|3pc 3c> @body=(90).|(270,-125)...(270,-200)...");
        CHECK(p.info.Moves && p.info.ThrowLen % 12 == 0, "a site repeats until the jugglers come round");
        JUGGLER_PLACEMENT a = PlacementAt(&p.info, 1, p.info.BeatStart[1]), b = PlacementAt(&p.info, 1, p.info.BeatStart[1] + 6.0f);
        JUGGLER_PLACEMENT c = PlacementAt(&p.info, 1, p.info.BeatStart[1] + 3.0f);
        CHECK(fabsf(b.x - a.x - 75.0f / (40.0f / 1.9f)) < 0.01f && c.x > a.x && c.x < b.x,
              "a juggler is where the body positions say on their beats, and between them in between");
        CHECK(PlacementAt(&p.info, 0, 5.0f).x == p.info.Placement[0].x, "a juggler with one place stands still");
        JUGGLER_PLACEMENT places[JS_MAX_JUGGLERS * FORMATION_SAMPLES];
        CHECK(FormationPlaces(&p.info, places, JS_MAX_JUGGLERS * FORMATION_SAMPLES) == 1 + FORMATION_SAMPLES,
              "every place a moving juggler takes is framed");
    }
    {
        // the weave: the feeder's passes go right, middle, left, middle while each weaver passes every six
        const char* weave = "<3p2c 3c 3p3c 3c 3p4c 3c|3p1c 3c 3c 3c 3c 3c|3c 3c 3p1c 3c 3c 3c|3c 3c 3c 3c 3p1c 3c> @weave";
        Pattern p(weave);
        CHECK(p.info.Moves && p.info.Track.Keys[0] == 1 && p.info.ThrowLen % 96 == 0, "the feeder stands, the weavers come round");
        float nearest = 1e9f;
        for (float t = 0.0f; t < p.info.ThrowLen; t += 0.05f)
            for (int a = 1; a < 4; a++)
                for (int b = a + 1; b < 4; b++) {
                    JUGGLER_PLACEMENT A = PlacementAt(&p.info, a, t), B = PlacementAt(&p.info, b, t);
                    nearest = fminf(nearest, hypotf(A.x - B.x, A.z - B.z));
                }
        CHECK(nearest > 4.0f, "the weavers keep %g apart", nearest);
    }
    const char* sites[] = {"<3pc 3c|3pc 3c> @body=(90).|(270,-125)...(270,-200)...",
                           "<3pc 3c|3pc 3c> @body=(90,0,0).(90,0,-30).|(270,-125).",
                           "<3p2c 3c 3p3c 3c 3p4c 3c|3p1c 3c 3c 3c 3c 3c|3c 3c 3p1c 3c 3c 3c|3c 3c 3c 3c 3p1c 3c> @weave"};
    for (const char* s : sites) {
        testContinuity(s);
        testReach(s);
        testSeparation(s, 0.6f);
        testStart(s);
        testHeads(s);
    }
}

int main(int argc, char** argv) {
    testValidator();
    if (argc > 1) testLibrary(argv[1]);
    testFeedWidths();
    testNotations();
    testHands();
    testSyncRows();
    testShorthands();
    testRowLetters();
    testPrefixedSites();
    testGivenPositions();
    testFormations();
    testMoving();
    testStructure();
    for (const char* s : {"<6p|6p|6p|6p|2p|2p|2p|2p>", "<R13xp2 13xp2|L13xp3 13xp3|R2p1 2p1>", "<R 4xp 3|L 3 4xp>",
                            "<R6xpb 3b|L3b 4xpb>", "<R[21xp/17] [21xp/17]|L[2xp/3] [2xp/3]>",
                            "<R8pb 3b|R3b 2pb>"})
        testStart(s);
    const char* sites[] = {"J2:966", "J2:9c6c6c", "J2:7", "J2:7c", "J2:6", "J2:86277", "J2:786c", "J2:975",
                           "J3:8", "J3:8c", "4.5p 3 3", "4.5pc 3c 3c", "3.5pc", "3.67p 3",
                           "J2:5", "J2:9", "J2:3", "J3:4",
                           "4p 3", "<3p|3p>", "<3p 3 3 3|3p 3 3 3>", "<3p2 3p3|3p1 3|3 3p1>",
                           "<R 4xp 3|L 3 4xp>", "<L3p 3|L3p 3>", "<3 3|R6xp5 6xp5|3 3|3 3|L6xp2 6xp2>",
                           "<R3xpb 3b|L3xpb 3b>", "<L3xpb 3b|R3xpb 3b>", "<R7xpb 2b|L6xpb 3b>",
                           "<R1b 3xpb|L2xpb 8b>", "<R7xpb 2b 7xpb 2b|L6xpb 3b 6xpb 3b>",
                           "<R7xpb 1b 7xpb 4b 6b 7xpb|L4b 4b 6b 3xpb 7xpb 4xpb>",
                           "<R4b 3xpb 6xpb 3xpb 9xpb 4b|L9b 4xpb 6xpb 9xpb 3xpb 6b>",
                           "(4c,4c)", "(4c,2cx)(2cx,4c)",
                           "<(4x,4xp)|(4x,4xp)>", "<(4xpc,2xc)|(4xpc,2xc)>", "<(4c,4pc)|(4c,4pc)>",
                           "<(2xc,4xpc)|(2xc,4xpc)>", "<(4c,3pc)|4pc 3c>", "<(3xpc,4xc)|4pc 3c>",
                           "<(2c,2pc)|3c 5pc>", "<(2pb,2pb)|(2pb,2pb)>", "<(4pb,4pb)|(4pb,4pb)>",
                           "<(4pb,4pb)(4xb,4xb)|(4pb,4pb)(4xb,4xb)>", "<(4pb,[4pb/4b])|(4pb,[4pb/4b])>",
                           "<([4pb/4b],4pb)|([4pb/4b],4pb)>", "<R[4pb/3b] 3b|3b 3pb>", "<[4pb/6b] 2b|[4pb/6b] 2b>",
                           "<(2b,[4b/4pb])|(2b,[4b/4pb])>", "<L[3pb/6b] 3b|L[3pb/6b] 3b>", "<(4pb,2b)(2xb,[44xb])|(4pb,2b)(2xb,[44xb])>",
                           "<([4xpc/2c],2xc)|([4xpc/2c],2xc)>"};
    for (const char* s : sites) {
        testContinuity(s);
        // the wide catch of a sync 4x, as in the solo (4x,4x), then a pass thrown wide
        testReach(s, strcmp(s, "<(4x,4xp)|(4x,4xp)>") == 0 ? 0.1f : 0.05f);
        if (JSValidator::jugglerCount(s) > 1) testSeparation(s, strcmp(s, "J2:9") == 0 || JSValidator::jugglerCount(s) == 5 ? 0.6f
                              // kept within the arms' reach, the passes cannot all miss by two radii
                              : strcmp(s, "<R4b 3xpb 6xpb 3xpb 9xpb 4b|L9b 4xpb 6xpb 9xpb 3xpb 6b>") == 0 ? 0.55f
                                                                                                         : 0.68f);
    }
    // Sync passing whose default catches already take a hand past the arm's reach: a diagonal pass caught
    // low and thrown again across dips the hand as in J2:966, and the passes are kept apart only as far as
    // the hands can reach
    struct { const char* site; float slack, minimum; } hard[] = {
        {"<(4b,6pb)|(6xpb,6xb)>", 0.2f, 0.35f},
        {"<(2p3b,4xb)|(2xp3b,4p1b)|(2xp2b,4xp2b)>", 0.25f, 0.68f},
        // a multiplex of two selfs and a pass, which the hand holds a ball's width either side
        {"<([6b/6b/4pb],2b)|([6b/6b/4pb],2b)>", 0.1f, 0.68f},
    };
    for (const auto& h : hard) {
        testContinuity(h.site);
        testReach(h.site, h.slack);
        testSeparation(h.site, h.minimum);
    }
    // Given positions: the pattern's own (colliding) layout, checked for movement only
    testContinuity("J2:6c@(0,0)>(0,0)/(5,0)");
    testReach("J2:6c@(0,0)>(0,0)/(5,0)");
    printf("%s (%d failures)\n", failures == 0 ? "passing tests OK" : "passing tests FAILED", failures);
    return failures == 0 ? 0 : 1;
}
