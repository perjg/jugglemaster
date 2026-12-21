// Ladder/causal diagram data (diagram.h): hand-checked cases, and for every library pattern the
// throws each engine actually makes while it juggles.
#include "jugglesaver/jugglesaver.h"
#include "jugglesaver/js_validator.h"
#include "diagram.h"
#include "library_json.h"
#include "jmlib.h"

#include <algorithm>
#include <map>
#include <math.h>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <tuple>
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

// juggler, hand, time, catch time, to juggler, to hand, label
using Throw = std::tuple<int, int, float, float, int, int, std::string>;

static std::vector<Throw> throwsOf(const Diagram& d) {
    std::vector<Throw> out;
    for (const DiagramThrow& t : d.throws)
        out.emplace_back(t.juggler, t.hand, t.time, t.catchTime, t.toJuggler, t.toHand, t.label);
    return out;
}

static std::string describe(const Diagram& d) {
    std::string s;
    for (const DiagramThrow& t : d.throws) {
        char buf[96];
        snprintf(buf, sizeof buf, " [j%d h%d %g->%g j%d h%d %s]", t.juggler, t.hand, t.time, t.catchTime, t.toJuggler,
                 t.toHand, t.label.c_str());
        s += buf;
    }
    return s;
}

static JMLib* juggleMaster() {
    static JMLib* jm = nullptr;
    if (!jm) {
        jm = JMLib::alloc_JuggleMaster();
        jm->initialize();
        jm->setWindowSize(480, 400);
    }
    return jm;
}

static bool jmDiagram(const char* site, Diagram* d, bool mirror = false) {
    JMLib* jm = juggleMaster();
    jm->setMirror(mirror);
    if (!jm->setPattern(site)) return false;
    jm->startJuggle();
    return jm->getDiagram(d);
}

static void expectDiagram(const char* what, const Diagram& d, float period, std::vector<Throw> expected) {
    CHECK(d.period == period, "%s: period %g, expected %g", what, d.period, period);
    CHECK(throwsOf(d) == expected, "%s: got%s", what, describe(d).c_str());
}

static void testJuggleMaster() {
    Diagram d;
    // The engine throws even beats with the left hand (1)
    CHECK(jmDiagram("3", &d), "3");
    expectDiagram("3", d, 2, {{0, 1, 0, 3, 0, 0, "3"}, {0, 0, 1, 4, 0, 1, "3"}});
    CHECK(!d.sync[0], "3 is not sync");

    CHECK(jmDiagram("531", &d), "531");
    expectDiagram("531", d, 6,
                  {{0, 1, 0, 5, 0, 0, "5"}, {0, 0, 1, 4, 0, 1, "3"}, {0, 1, 2, 3, 0, 0, "1"},
                   {0, 0, 3, 8, 0, 1, "5"}, {0, 1, 4, 7, 0, 0, "3"}, {0, 0, 5, 6, 0, 1, "1"}});

    CHECK(jmDiagram("40", &d), "40");
    expectDiagram("40", d, 2, {{0, 1, 0, 4, 0, 1, "4"}});

    CHECK(jmDiagram("b1", &d), "b1");
    CHECK(d.throws[0].label == "b" && d.throws[0].catchTime == 11, "b1: %s", describe(d).c_str());

    CHECK(jmDiagram("(4,2x)(2x,4)", &d), "(4,2x)(2x,4)");
    expectDiagram("(4,2x)(2x,4)", d, 4,
                  {{0, 0, 0, 4, 0, 0, "4"}, {0, 1, 0, 2, 0, 0, "2x"}, {0, 0, 2, 4, 0, 1, "2x"},
                   {0, 1, 2, 6, 0, 1, "4"}});
    CHECK(d.sync[0], "(4,2x)(2x,4) is sync");

    CHECK(jmDiagram("[34]1", &d), "[34]1");
    expectDiagram("[34]1", d, 2,
                  {{0, 1, 0, 3, 0, 0, "3"}, {0, 1, 0, 4, 0, 1, "4"}, {0, 0, 1, 2, 0, 1, "1"}});

    CHECK(jmDiagram("3", &d, true), "mirrored 3");
    expectDiagram("mirrored 3", d, 2, {{0, 0, 0, 3, 0, 1, "3"}, {0, 1, 1, 4, 0, 0, "3"}});
    jmDiagram("3", &d, false);
}

static void testJuggleSaver() {
    Diagram d;
    // Slot 0 is the right hand
    CHECK(BuildJSDiagram("3", &d), "3");
    expectDiagram("JS 3", d, 2, {{0, 0, 0, 3, 0, 1, "3"}, {0, 1, 1, 4, 0, 0, "3"}});

    CHECK(BuildJSDiagram("5c3b4r", &d), "5c3b4r");
    CHECK(d.period == 6 && d.throws.size() == 6 && d.throws[0].label == "5" && d.throws[2].label == "4",
          "5c3b4r:%s", describe(d).c_str());

    CHECK(BuildJSDiagram("(4c,2cx)(2cx,4c)", &d), "JS solo sync");
    expectDiagram("JS (4,2x)(2x,4)", d, 4,
                  {{0, 0, 0, 4, 0, 0, "4"}, {0, 1, 0, 2, 0, 0, "2x"}, {0, 0, 2, 4, 0, 1, "2x"},
                   {0, 1, 2, 6, 0, 1, "4"}});
    CHECK(d.sync[0], "solo sync is sync");

    // Synchronous passing: both jugglers throw together, passes cross to the other juggler's other hand
    CHECK(BuildJSDiagram("<3p|3p>", &d), "<3p|3p>");
    CHECK(d.jugglers == 2 && d.period == 2 && d.throws.size() == 4, "<3p|3p>:%s", describe(d).c_str());
    for (const DiagramThrow& t : d.throws)
        CHECK(t.toJuggler != t.juggler && t.label == "3p" && t.catchTime - t.time == 3, "<3p|3p>:%s",
              describe(d).c_str());
    CHECK(!d.sync[0] && !d.sync[1], "<3p|3p> jugglers are not sync");

    std::multiset<std::string> labels;
    // A pass landing in the other hand from a self of its length is labelled crossed
    CHECK(BuildJSDiagram("<R 4xp 3|L 3 4xp>", &d), "<R 4xp 3|L 3 4xp>");
    labels.clear();
    for (const DiagramThrow& t : d.throws) labels.insert(t.label);
    CHECK(labels.count("4xp") == 2 && labels.count("3") == 2 && labels.size() == 4, "<R 4xp 3|L 3 4xp>:%s",
          describe(d).c_str());

    // Sync rows throw with both hands at once, crossing passes labelled as written; a juggler may be sync
    // while the other is not
    CHECK(BuildJSDiagram("<(4x,4xp)|(4x,4xp)>", &d), "<(4x,4xp)|(4x,4xp)>");
    labels.clear();
    for (const DiagramThrow& t : d.throws) labels.insert(t.label);
    CHECK(d.sync[0] && d.sync[1] && labels.count("4x") == 2 && labels.count("4xp") == 2 && labels.size() == 4,
          "<(4x,4xp)|(4x,4xp)>:%s", describe(d).c_str());
    // ... also when one hand of each pair throws nothing
    CHECK(BuildJSDiagram("<(0,2x)(2x,0)|(0,4)(0,4)>", &d), "<(0,2x)(2x,0)|(0,4)(0,4)>");
    labels.clear();
    for (const DiagramThrow& t : d.throws) labels.insert(t.label);
    CHECK(d.sync[0] && d.sync[1] && labels.count("2x") == 2 && labels.count("4") == 2 && labels.size() == 4,
          "<(0,2x)(2x,0)|(0,4)(0,4)>:%s", describe(d).c_str());
    CHECK(BuildJSDiagram("<(4,3p)|4p 3>", &d), "<(4,3p)|4p 3>");
    labels.clear();
    for (const DiagramThrow& t : d.throws) labels.insert(t.label);
    CHECK(d.sync[0] && !d.sync[1] && labels.count("4") == 1 && labels.count("3p") == 1 && labels.count("4p") == 1 &&
              labels.count("3") == 1 && labels.size() == 4,
          "<(4,3p)|4p 3>:%s", describe(d).c_str());

    CHECK(BuildJSDiagram("J2:966", &d), "J2:966");
    CHECK(d.jugglers == 2 && d.period == 6, "J2:966 period %g", d.period);
    labels.clear();
    for (const DiagramThrow& t : d.throws) labels.insert(t.label);
    CHECK(labels.count("4.5p") == 4 && labels.count("3") == 8 && labels.size() == 12, "J2:966:%s",
          describe(d).c_str());

    // Prechac: the second juggler starts half a beat later
    CHECK(BuildJSDiagram("4.5p 3 3", &d), "4.5p 3 3");
    bool half = false;
    for (const DiagramThrow& t : d.throws) half |= t.juggler == 1 && fmodf(t.time, 1.0f) == 0.5f;
    CHECK(d.jugglers == 2 && half, "4.5p 3 3:%s", describe(d).c_str());

    // A feed: juggler 1 passes to 2 and 3 in turn, passes name the catcher
    CHECK(BuildJSDiagram("<3p2 3p3|3p1 3|3 3p1>", &d), "feed");
    expectDiagram("feed", d, 2,
                  {{0, 0, 0, 3, 1, 1, "3p2"}, {1, 0, 0, 3, 0, 1, "3p1"}, {2, 0, 0, 3, 2, 1, "3"},
                   {0, 1, 1, 4, 2, 0, "3p3"}, {1, 1, 1, 4, 1, 0, "3"}, {2, 1, 1, 4, 0, 0, "3p1"}});

    // Prechac with thirds of a beat
    CHECK(BuildJSDiagram("3.67p 3", &d), "3.67p 3");
    CHECK(d.jugglers == 3 && d.period == 2 && d.throws.size() == 6, "3.67p 3:%s", describe(d).c_str());
    CHECK(d.throws[1].juggler == 2 && fabsf(d.throws[1].time - 1.0f / 3) < 1e-5f, "3.67p 3:%s", describe(d).c_str());
    CHECK(d.throws[0].label == "3.67p2" && fabsf(d.throws[0].catchTime - 11.0f / 3) < 1e-5f, "3.67p 3:%s",
          describe(d).c_str());

    CHECK(BuildJSDiagram("4BF", &d), "force bounce");
    int length = 0;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx("4BF", &length, &layout);
    PATTERN_INFO actual;
    InitPatternInfoEx(&actual, nullptr, ext, length, &layout);
    ApplyBounceLabels(actual, d);
    CHECK(d.throws.front().label == "4BHF", "show the solved bounce");
    ReleasePatternInfo(&actual);
    free(ext);

    CHECK(!BuildJSDiagram("<3p|", &d) && d.throws.empty(), "invalid site");
}

static void testJson() {
    Diagram d;
    jmDiagram("(4,2x)(2x,4)", &d);
    std::string json = DiagramToJson(d);
    CHECK(json.rfind("{\"jugglers\":1,\"period\":4,\"sync\":[true],\"throws\":[{\"j\":0,\"h\":0,\"t\":0,\"c\":4,"
                     "\"tj\":0,\"th\":0,\"l\":\"4\"}",
                     0) == 0,
          "json %s", json.c_str());
    CHECK(DiagramToJson(Diagram()) == "{}", "empty json");
    BuildJSDiagram("4.5p 3 3", &d);
    CHECK(DiagramToJson(d).find("\"l\":\"4.5p\"") != std::string::npos, "json label %s", DiagramToJson(d).c_str());
}

// Every catch lands on a hand when it throws (or holds), as often as that hand throws then
static void checkBalanced(const char* site, const Diagram& d) {
    std::map<std::tuple<int, int, long>, int> count;
    auto key = [&](int j, int h, float t) {
        float m = fmodf(t, d.period);
        return std::make_tuple(j, h, lroundf(m * 1000));
    };
    for (const DiagramThrow& t : d.throws) {
        count[key(t.juggler, t.hand, t.time)]++;
        count[key(t.toJuggler, t.toHand, t.catchTime)]--;
    }
    for (const auto& c : count)
        CHECK(c.second == 0, "%s: unbalanced at juggler %d hand %d time %g:%s", site, std::get<0>(c.first),
              std::get<1>(c.first), std::get<2>(c.first) / 1000.0, describe(d).c_str());
}

// (time in the period, hand, flight in beats, catching hand) of the throws the engine makes, holds included
using Seen = std::tuple<long, int, long, int>;

static std::multiset<Seen> diagramThrows(const Diagram& d, bool withHolds, int juggler = -1) {
    std::multiset<Seen> out;
    for (const DiagramThrow& t : d.throws) {
        bool hold = fabsf(t.catchTime - t.time - 2) < 1e-3f && t.toHand == t.hand && t.toJuggler == t.juggler;
        if (hold && !withHolds) continue;
        out.emplace(lroundf(fmodf(t.time, d.period) * 1000), t.juggler * 2 + t.hand,
                    lroundf((t.catchTime - t.time) * 1000), t.toJuggler * 2 + t.toHand);
    }
    return out;
}

// The objects the engine reports at `now` must be on throws of the diagram, and following each one's
// throws forward (a throw's catch is the hand's next throw of it) must reach every throw of the next two
// periods exactly once; that is how the diagram colours throws by object
static void checkObjects(const char* site, const Diagram& d, const DiagramObject* objects, int count, int expected,
                         float now) {
    CHECK(count == expected, "%s: %d objects reported, %d juggled", site, count, expected);
    struct Instance { const DiagramThrow* t; float time; int owners; };
    std::vector<Instance> instances;
    float longest = 0;
    for (const DiagramThrow& t : d.throws) longest = fmaxf(longest, t.catchTime - t.time);
    int first = (int)floorf((now - longest) / d.period) - 1;
    int last = (int)ceilf((now + 2 * d.period + longest) / d.period) + 1;
    for (int k = first; k <= last; k++)
        for (const DiagramThrow& t : d.throws) instances.push_back({&t, t.time + k * d.period, 0});
    // flight < 0 for any throw the hand makes then; otherwise also the catching juggler and hand
    auto find = [&](int juggler, int hand, float time, float flight, int toJuggler = -1,
                    int toHand = -1) -> Instance* {
        for (Instance& i : instances)
            if (i.t->juggler == juggler && i.t->hand == hand && fabsf(i.time - time) < 1e-3f && i.owners == 0 &&
                (flight < 0 || (fabsf(i.t->catchTime - i.t->time - flight) < 1e-3f && i.t->toJuggler == toJuggler &&
                                i.t->toHand == toHand)))
                return &i;
        return nullptr;
    };
    // Every object takes its own throw first: in a multiplex several throws leave one hand together
    std::vector<Instance*> current(count, nullptr);
    for (int n = 0; n < count; n++) {
        const DiagramObject& o = objects[n];
        CHECK(o.time <= now + 1e-3f, "%s: object %d thrown at %g, after now %g", site, o.index, o.time, now);
        current[n] = find(o.juggler, o.hand, o.time, o.catchTime - o.time, o.toJuggler, o.toHand);
        CHECK(current[n], "%s: object %d is on no throw of the diagram (j%d h%d %g->%g)", site, o.index, o.juggler,
              o.hand, o.time, o.catchTime);
        if (current[n]) current[n]->owners++;
    }
    for (int n = 0; n < count; n++) {
        Instance* i = current[n];
        while (i && i->time <= now + 2 * d.period) {
            float catchTime = i->time + (i->t->catchTime - i->t->time);
            i = find(i->t->toJuggler, i->t->toHand, catchTime, -1);
            if (i) i->owners++;
        }
    }
    for (const Instance& i : instances)
        if (i.time >= now && i.time <= now + 2 * d.period)
            CHECK(i.owners == 1, "%s: throw j%d h%d at %g has %d objects", site, i.t->juggler, i.t->hand, i.time,
                  i.owners);
}

// The sheet starts the engine's objects in the hands and repeats within the diagram's period
static void checkSheet(const char* site, const Diagram& d, int objects) {
    std::string json = PatternSheetToJson(d);
    int sheetObjects = -1, period = -1;
    const char* o = strstr(json.c_str(), "\"objects\":");
    const char* p = strstr(json.c_str(), "\"period\":");
    if (o) sscanf(o + 10, "%d", &sheetObjects);
    if (p) sscanf(p + 9, "%d", &period);
    CHECK(sheetObjects == objects, "%s: the sheet starts %d objects, the engine juggles %d", site, sheetObjects, objects);
    CHECK(period > 0 && (int)lroundf(d.period) % period == 0, "%s: sheet period %d in diagram period %g", site, period,
          d.period);
}

// Runs JuggleMaster and records each throw from the objects' state; also checks the diagram clock
static void checkJuggleMaster(const char* site, bool mirror) {
    Diagram d;
    if (!jmDiagram(site, &d, mirror)) return;
    checkBalanced(site, d);
    JMLib* jm = juggleMaster();
    int balls = jm->numBalls();
    checkSheet(site, d, balls);
    int period = (int)d.period;
    std::vector<int> last(balls);
    for (int i = 0; i < balls; i++) last[i] = jm->b[i].c;
    std::set<Seen> seen;
    bool clockOk = true;
    // what each ball shows in the hand is the throw it then makes
    std::vector<float> shown(balls, 0.0f), shownNow(balls);
    std::vector<int> shownJugglers(balls), shownHands(balls), shownHand(balls);
    int wrongShown = 0;
    float previous = 0;
    float longest = 0;
    for (const DiagramThrow& t : d.throws) longest = fmaxf(longest, t.catchTime - t.time);
    int runFor = (int)fmaxf(6, ceilf(3 * longest / d.period));
    for (int periods = 0; periods < runFor;) {
        jm->doJuggle();
        float clock = jm->getDiagramTime();
        if (clock < previous) periods++;
        previous = clock;
        for (int i = 0; i < balls; i++) {
            const ball& b = jm->b[i];
            if (b.c == last[i]) continue;
            last[i] = b.c;
            if (b.bh != 0 && (shown[i] != (float)abs(b.bh) || shownHand[i] != b.thand)) wrongShown++;
            if (b.bh == 0 || b.c0 < 2 * period) continue;
            seen.emplace((long)(b.c0 % period) * 1000, b.thand, (long)abs(b.bh) * 1000, b.chand);
            float expected = (float)(b.c0 % period);
            if (clock < expected || clock > expected + 1) clockOk = false;
        }
        if (jm->getShownThrows(shownNow.data(), shownJugglers.data(), shownHands.data(), balls) == balls) {
            shown = shownNow;
            shownHand = shownHands;
        }
    }
    std::multiset<Seen> listed = diagramThrows(d, true);
    std::set<Seen> listedSet(listed.begin(), listed.end());
    CHECK(seen == listedSet, "%s%s: engine throws differ from the diagram:%s", site, mirror ? " (mirrored)" : "",
          describe(d).c_str());
    CHECK(clockOk, "%s: diagram clock is not at the throw when it is made", site);
    CHECK(wrongShown == 0, "%s%s: %d throws not shown in the hand before they are made", site, mirror ? " (mirrored)" : "",
          wrongShown);
    std::vector<DiagramObject> objects(BMAX);
    int count = jm->getDiagramObjects(objects.data(), BMAX);
    checkObjects(site, d, objects.data(), count, balls, jm->getDiagramTime());
}

// Runs the JuggleSaver objects through a few periods and records each throw they make
static void checkJuggleSaver(const char* site) {
    Diagram d;
    if (!JSValidator::validateJSPattern(const_cast<char*>(site))) return;
    CHECK(BuildJSDiagram(site, &d), "%s: no diagram for a valid pattern", site);
    checkBalanced(site, d);
    int len = 0;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
    if (!ext) return;
    PATTERN_INFO info;
    srand(1);
    InitPatternInfoEx(&info, NULL, ext, len, &layout);
    free(ext);
    checkSheet(site, d, info.Objects);
    int J = info.Jugglers;
    int slots = info.ThrowLen;
    std::set<Seen> seen;
    // what each object shows in the hand is the throw it then makes, and who makes it
    std::vector<float> shown(info.Objects, -1.0f), shownNow(info.Objects);
    std::vector<int> shownBy(info.Objects), shownByNow(info.Objects), shownHand(info.Objects),
        shownHandNow(info.Objects), offsets(info.Objects, -1);
    int wrongShown = 0;
    for (float t = 0; t < 6.0f * slots; t += 0.25f) {
        for (int i = 0; i < info.Objects; i++) {
            POS pos;
            GetObjectPosition(&info, i, t, 0.0f, &pos);
            const OBJECT_POSITION* o = &info.pObjectInfo[i];
            const THROW_INFO* th = &info.pThrowInfo[o->ThrowIndex];
            int w = th->TimeInAir;
            if (o->TimeOffset != offsets[i]) {
                int from = ((o->TimeOffset % (2 * J)) + 2 * J) % (2 * J);
                int to = (o->TimeOffset + w) % (2 * J);
                float beats = (float)(w + info.HandShift[to] - info.HandShift[from]) / J;
                if (offsets[i] >= 0 && w != 0 && (shown[i] != beats || shownBy[i] != from % J || shownHand[i] != from / J)) wrongShown++;
                offsets[i] = o->TimeOffset;
            }
            if (o->TimeOffset < 2 * slots || w == 0 || w == 2 * J) continue;
            int from = o->TimeOffset % (2 * J);
            int to = (o->TimeOffset + w) % (2 * J);
            float time = (float)(o->TimeOffset + info.HandShift[from]) / J;
            float flight = (float)(o->TimeOffset + w + info.HandShift[to]) / J - time;
            seen.emplace(lroundf(fmodf(time, d.period) * 1000), (from % J) * 2 + from / J, lroundf(flight * 1000),
                         (to % J) * 2 + to / J);
        }
        ShownThrows(&info, t, shownNow.data(), shownByNow.data(), shownHandNow.data(), info.Objects);
        shown = shownNow;
        shownBy = shownByNow;
        shownHand = shownHandNow;
    }
    CHECK(wrongShown == 0, "%s: %d throws not shown in the hand before they are made", site, wrongShown);
    float settled = 6.0f * slots + 2.0f * (info.Objects + info.MaxWeight);
    for (float t : {settled + 0.3f, settled + 1.5f * slots, settled + 1.5f * slots + 4.0f * info.MaxWeight}) {
        POS pos;
        for (int i = 0; i < info.Objects; i++) GetObjectPosition(&info, i, t, 0.0f, &pos);
        std::vector<DiagramObject> objects(info.Objects);
        int count = JSDiagramObjects(&info, t, d.period, objects.data(), info.Objects);
        checkObjects(site, d, objects.data(), count, info.Objects, fmodf(t / J, d.period));
    }
    ReleasePatternInfo(&info);
    std::multiset<Seen> listed = diagramThrows(d, false);
    std::set<Seen> listedSet(listed.begin(), listed.end());
    CHECK(seen == listedSet, "%s: engine throws differ from the diagram:%s", site, describe(d).c_str());
}

static std::string jsKey(const char* site) {
    Diagram d;
    return BuildJSDiagram(site, &d) ? DiagramKey(d) : "invalid";
}

static std::string jmKey(const char* site) {
    Diagram d;
    return jmDiagram(site, &d) ? DiagramKey(d) : "invalid";
}

// Sites with the same throws in any notation share a key; different patterns do not
static void testKey() {
    const char* same[][2] = {
        {"J2:9c7c5c", "3.5pc 4.5pc 2.5pc"},
        {"J2:975", "J2:759"},
        {"J2:975", "4.5p 2.5p 3.5p"},
        {"J2:966", "4.5p 3 3"},
        {"J2:7", "3.5p"},
        {"3p 3p 3 3", "<3p 3p 3 3|3p 3p 3 3>"},
        {"<3p 3 3 3|3p 3 3 3>", "<3 3 3p 3|3 3 3p 3>"},
        {"531", "315"},
        {"6r3c1b23", "63123"},
        {"3b@(1.75,2.1,10)>(-1.0,1.75,10) 3", "3"},
    };
    for (auto& p : same) {
        std::string a = jsKey(p[0]), b = jsKey(p[1]);
        CHECK(a != "invalid" && a == b, "%s and %s: keys %s / %s", p[0], p[1], a.c_str(), b.c_str());
    }
    const char* different[][2] = {
        {"531", "441"},
        {"J2:975", "J2:966"},
        {"3p 3p 3 3", "<3p 3p 3 3|3 3 3p 3p>"},
        {"<3p 3 3 3|3p 3 3 3>", "<3p 3 3 3|3 3p 3 3>"},
        {"(4,4)", "(8,8)(0,0)"},
        {"40", "8000"},
    };
    for (auto& p : different) CHECK(jsKey(p[0]) != jsKey(p[1]), "%s and %s share a key", p[0], p[1]);
    // the same plain siteswap in either engine
    for (const char* site : {"3", "531", "(4,2x)(2x,4)", "[34]1", "744"}) {
        std::string a = jmKey(site), b = jsKey(site);
        CHECK(a != "invalid" && a == b, "%s: JuggleMaster key %s, JuggleSaver key %s", site, a.c_str(), b.c_str());
    }
}

// Bounces, as Juggling Lab writes them: read in every notation, kept in the label and the key, and
// left to JuggleSaver
static void testBounce() {
    struct { const char* site; int bounces, style; } parsed[] = {
        {"4B", 1, BOUNCE_LIFT}, {"4BB", 2, BOUNCE_LIFT}, {"5BF", 1, BOUNCE_FORCE},
        {"4BHL", 1, BOUNCE_HYPERLIFT}, {"5BBHF", 2, BOUNCE_HYPERFORCE}, {"4c^BF", 1, BOUNCE_FORCE},
        {"(4xB,4xB)", 1, BOUNCE_LIFT}, {"<4pBL 3|3 4pBL>", 1, BOUNCE_LIFT}, {"J2:7^BF 3", 1, BOUNCE_FORCE},
    };
    for (auto& c : parsed) {
        int len = 0;
        PASSING_LAYOUT layout;
        EXT_SITE_INFO* ext = ParsePatternEx(c.site, &len, &layout);
        CHECK(ext != NULL, "%s parses", c.site);
        if (ext == NULL) continue;
        int bounced = 0;
        for (int i = 0; i < len; i++) {
            if ((ext[i].Flags & HAS_BOUNCE) == 0) continue;
            bounced++;
            CHECK(ext[i].Bounces == c.bounces && ext[i].BounceStyle == c.style, "%s: throw %d bounces %d times, style %d",
                  c.site, i, ext[i].Bounces, ext[i].BounceStyle);
        }
        CHECK(bounced > 0, "%s: no bounce", c.site);
        free(ext);
        CHECK(JSValidator::validateJSPattern(const_cast<char*>(c.site)), "%s is valid", c.site);
        CHECK(JSValidator::hasBounce(c.site), "%s bounces", c.site);
    }
    // the passes' hands in bars are not read from the style letters
    CHECK(JSValidator::jugglerCount("<4pBL 3|3 4pBL>") == 2, "<4pBL 3|3 4pBL> has two jugglers");
    for (const char* bad : {"2B", "1B", "0B", "[4B4]", "[43B]", "<2pB 3|3 3>"})
        CHECK(!JSValidator::validateJSPattern(const_cast<char*>(bad)), "%s is not valid", bad);
    for (const char* site : {"4B", "4B4B1", "(4B,4B)"}) {
        char* plain = JSValidator::juggleMasterSite(site);
        CHECK(plain == NULL, "%s is not a JuggleMaster site", site);
        delete[] plain;
    }
    CHECK(!JSValidator::hasBounce("3b@(1,-0.4)>(2,4.2) 3") && !JSValidator::hasBounce("<3p|3p>"), "no bounce");

    Diagram d;
    CHECK(BuildJSDiagram("5BF", &d) && d.throws[0].label == "5BF", "5BF: %s", describe(d).c_str());
    CHECK(BuildJSDiagram("(4xB,4xB)", &d) && d.throws[0].label == "4xB", "(4xB,4xB): %s", describe(d).c_str());
    CHECK(BuildJSDiagram("<4pB 3|3 4pB>", &d), "<4pB 3|3 4pB> builds");
    bool pass = false;
    for (const DiagramThrow& t : d.throws) pass = pass || t.label == "4pB";
    CHECK(pass, "<4pB 3|3 4pB>: %s", describe(d).c_str());

    CHECK(jsKey("4B4B1") == jsKey("4B14B"), "441 bounced in any rotation");
    const char* different[][2] = {{"4B", "4"}, {"4B", "4BF"}, {"4B", "4BB"}, {"4B4B1", "441"}};
    for (auto& p : different) CHECK(jsKey(p[0]) != jsKey(p[1]), "%s and %s share a key", p[0], p[1]);
}

static void testSheet() {
    Diagram d;
    // As passist.org shows it: A 2|2 9X 5X 7||, B 1|2 7X 9|| 5||
    BuildJSDiagram("J2:975", &d);
    CHECK(PatternSheetToJson(d) ==
              "{\"jugglers\":2,\"objects\":7,\"period\":3,\"rows\":["
              "{\"start\":[2,2],\"first\":1,\"beats\":["
              "[[{\"v\":\"4.5\",\"p\":1,\"to\":\"\",\"m\":\"X\",\"w\":\"double\"}]],"
              "[[{\"v\":\"2.5\",\"p\":1,\"to\":\"\",\"m\":\"X\",\"w\":\"zap\"}]],"
              "[[{\"v\":\"3.5\",\"p\":1,\"to\":\"\",\"m\":\"||\",\"w\":\"single\"}]]]},"
              "{\"start\":[1,2],\"first\":0,\"beats\":["
              "[[{\"v\":\"3.5\",\"p\":1,\"to\":\"\",\"m\":\"X\",\"w\":\"single\"}]],"
              "[[{\"v\":\"4.5\",\"p\":1,\"to\":\"\",\"m\":\"||\",\"w\":\"double\"}]],"
              "[[{\"v\":\"2.5\",\"p\":1,\"to\":\"\",\"m\":\"||\",\"w\":\"zap\"}]]]}]}",
          "J2:975 sheet: %s", PatternSheetToJson(d).c_str());
    // Hands together as written, and the shortest repeat
    BuildJSDiagram("(4x,4x)", &d);
    CHECK(PatternSheetToJson(d) ==
              "{\"jugglers\":1,\"objects\":4,\"period\":2,\"rows\":[{\"start\":[2,2],\"first\":3,\"beats\":["
              "[[{\"v\":\"4x\",\"p\":0,\"to\":\"\",\"m\":\"\",\"w\":\"\"}],"
              "[{\"v\":\"4x\",\"p\":0,\"to\":\"\",\"m\":\"\",\"w\":\"\"}]]]}]}",
          "(4x,4x) sheet: %s", PatternSheetToJson(d).c_str());
    BuildJSDiagram("<(4,2xp)(2xp,4)|(4,2xp)(2xp,4)>", &d);
    std::string sync = PatternSheetToJson(d);
    CHECK(sync.find("\"beats\":[[[{\"v\":\"4\",\"p\":0,\"to\":\"\",\"m\":\"\",\"w\":\"heff\"}],"
                    "[{\"v\":\"2\",\"p\":1,\"to\":\"\",\"m\":\"||\",\"w\":\"zap\"}]]") != std::string::npos,
          "sync passing sheet, left first: %s", sync.c_str());
    // A multiplex, and the catcher named with three jugglers
    BuildJSDiagram("<[3p/3] 3 3|3p 3 3>", &d);
    CHECK(PatternSheetToJson(d).find("[[{\"v\":\"3\",\"p\":0,\"to\":\"\",\"m\":\"\",\"w\":\"self\"},"
                                     "{\"v\":\"3\",\"p\":1,\"to\":\"\",\"m\":\"||\",\"w\":\"single\"}]]") !=
              std::string::npos,
          "multiplex sheet: %s", PatternSheetToJson(d).c_str());
    BuildJSDiagram("<3p2 3|3p1 3|3 3>", &d);
    CHECK(PatternSheetToJson(d).find("\"to\":\"B\"") != std::string::npos, "three-juggler sheet: %s",
          PatternSheetToJson(d).c_str());
}

// The library's sites for one engine (JuggleSaver: with the sites for one object type)
static std::vector<std::string> librarySites(const Library& lib, bool juggleSaver) {
    std::vector<std::string> sites;
    for (const LibraryPattern& p : lib.patterns) {
        if (!juggleSaver && p.hasJm) sites.push_back(p.jm.site);
        if (!juggleSaver || !p.hasJs) continue;
        sites.push_back(p.js.site);
        for (const auto& s : p.js.sites) sites.push_back(s.second);
    }
    return sites;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <library dir>\n", argv[0]);
        return 2;
    }
    Library lib = readLibrary(argv[1]);
    for (const std::string& e : lib.errors) CHECK(false, "library: %s", e.c_str());
    testJuggleMaster();
    testJuggleSaver();
    testJson();
    testSheet();
    testKey();
    testBounce();

    int jm = 0, js = 0;
    for (const std::string& s : librarySites(lib, false)) {
        checkJuggleMaster(s.c_str(), false);
        jm++;
        // JuggleSaver plays the library's multiplexes too
        if (s.find('[') != std::string::npos) {
            checkJuggleSaver(s.c_str());
            js++;
        }
    }
    for (const char* s : {"531", "(4,2x)(2x,4)", "[34]1", "db97531"}) checkJuggleMaster(s, true);
    for (const char* s : {"J3:86", "J3:8", "<3p2 3p3|3p1 3|3 3p1>", "3.67p 3", "4.5p 3 3", "([4x4],2)(2,[4x4])",
                          "J2:[96]66", "<[3p/3] 3 3|3p 3 3>", "[3p/3] 3", "<[3p/3] 1|2 3p>"})
        checkJuggleSaver(s);
    for (const std::string& s : librarySites(lib, true)) {
        checkJuggleSaver(s.c_str());
        js++;
    }
    printf("diagram tests: %d JuggleMaster and %d JuggleSaver library patterns, %d failure(s)\n", jm, js, failures);
    return failures ? 1 : 0;
}
