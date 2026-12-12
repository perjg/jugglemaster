// The ladder and causal diagrams' layout in the apps' shared core (jm_layout_*), from the engine's diagram JSON.
#include "core/include/jm_core.h"
#include "core/json.h"

#include <math.h>
#include <stdio.h>
#include <string>
#include <vector>

using jmcore::Json;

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

// What the engine reports for 531, [34]1, 4 2 (a hold), 3, 441, (4,2x)(2x,4), a 2-count, J3:86
static const char* k531 =
    "{\"jugglers\":1,\"period\":6,\"sync\":[false],\"throws\":["
    "{\"j\":0,\"h\":1,\"t\":0,\"c\":5,\"tj\":0,\"th\":0,\"l\":\"5\"},{\"j\":0,\"h\":0,\"t\":1,\"c\":4,\"tj\":0,\"th\":1,\"l\":\"3\"},"
    "{\"j\":0,\"h\":1,\"t\":2,\"c\":3,\"tj\":0,\"th\":0,\"l\":\"1\"},{\"j\":0,\"h\":0,\"t\":3,\"c\":8,\"tj\":0,\"th\":1,\"l\":\"5\"},"
    "{\"j\":0,\"h\":1,\"t\":4,\"c\":7,\"tj\":0,\"th\":0,\"l\":\"3\"},{\"j\":0,\"h\":0,\"t\":5,\"c\":6,\"tj\":0,\"th\":1,\"l\":\"1\"}]}";
static const char* kMultiplex =
    "{\"jugglers\":1,\"period\":2,\"sync\":[false],\"throws\":["
    "{\"j\":0,\"h\":1,\"t\":0,\"c\":3,\"tj\":0,\"th\":0,\"l\":\"3\"},{\"j\":0,\"h\":1,\"t\":0,\"c\":4,\"tj\":0,\"th\":1,\"l\":\"4\"},"
    "{\"j\":0,\"h\":0,\"t\":1,\"c\":2,\"tj\":0,\"th\":1,\"l\":\"1\"}]}";
static const char* kHold =
    "{\"jugglers\":1,\"period\":2,\"sync\":[false],\"throws\":["
    "{\"j\":0,\"h\":0,\"t\":0,\"c\":4,\"tj\":0,\"th\":0,\"l\":\"4\"},{\"j\":0,\"h\":1,\"t\":1,\"c\":3,\"tj\":0,\"th\":1,\"l\":\"2\"}]}";
static const char* k3 =
    "{\"jugglers\":1,\"period\":2,\"sync\":[false],\"throws\":["
    "{\"j\":0,\"h\":0,\"t\":0,\"c\":3,\"tj\":0,\"th\":1,\"l\":\"3\"},{\"j\":0,\"h\":1,\"t\":1,\"c\":4,\"tj\":0,\"th\":0,\"l\":\"3\"}]}";
static const char* k441 =
    "{\"jugglers\":1,\"period\":6,\"sync\":[false],\"throws\":["
    "{\"j\":0,\"h\":1,\"t\":0,\"c\":4,\"tj\":0,\"th\":1,\"l\":\"4\"},{\"j\":0,\"h\":0,\"t\":1,\"c\":5,\"tj\":0,\"th\":0,\"l\":\"4\"},"
    "{\"j\":0,\"h\":1,\"t\":2,\"c\":3,\"tj\":0,\"th\":0,\"l\":\"1\"},{\"j\":0,\"h\":0,\"t\":3,\"c\":7,\"tj\":0,\"th\":0,\"l\":\"4\"},"
    "{\"j\":0,\"h\":1,\"t\":4,\"c\":8,\"tj\":0,\"th\":1,\"l\":\"4\"},{\"j\":0,\"h\":0,\"t\":5,\"c\":6,\"tj\":0,\"th\":1,\"l\":\"1\"}]}";
static const char* kSync =
    "{\"jugglers\":1,\"period\":4,\"sync\":[true],\"throws\":["
    "{\"j\":0,\"h\":0,\"t\":0,\"c\":4,\"tj\":0,\"th\":0,\"l\":\"4\"},{\"j\":0,\"h\":1,\"t\":0,\"c\":2,\"tj\":0,\"th\":0,\"l\":\"2x\"},"
    "{\"j\":0,\"h\":0,\"t\":2,\"c\":4,\"tj\":0,\"th\":1,\"l\":\"2x\"},{\"j\":0,\"h\":1,\"t\":2,\"c\":6,\"tj\":0,\"th\":1,\"l\":\"4\"}]}";
static const char* kPass =
    "{\"jugglers\":2,\"period\":2,\"sync\":[false,false],\"throws\":["
    "{\"j\":0,\"h\":0,\"t\":0,\"c\":3,\"tj\":1,\"th\":1,\"l\":\"3p\"},{\"j\":1,\"h\":0,\"t\":0,\"c\":3,\"tj\":0,\"th\":1,\"l\":\"3p\"},"
    "{\"j\":0,\"h\":1,\"t\":1,\"c\":4,\"tj\":1,\"th\":0,\"l\":\"3p\"},{\"j\":1,\"h\":1,\"t\":1,\"c\":4,\"tj\":0,\"th\":0,\"l\":\"3p\"}]}";
static const char* k86 =
    "{\"jugglers\":3,\"period\":2,\"sync\":[false,false,false],\"throws\":[{\"j\":0,\"h\":0,\"t\":0,\"c\":2.66667,\"tj\":2,"
    "\"th\":0,\"l\":\"2.67p\"},{\"j\":1,\"h\":0,\"t\":0.333333,\"c\":2.33333,\"tj\":1,\"th\":0,\"l\":\"2\"},{\"j\":2,\"h\":0,"
    "\"t\":0.666667,\"c\":3.33333,\"tj\":1,\"th\":1,\"l\":\"2.67p\"},{\"j\":0,\"h\":1,\"t\":1,\"c\":3,\"tj\":0,\"th\":1,\"l\":"
    "\"2\"},{\"j\":1,\"h\":1,\"t\":1.33333,\"c\":4,\"tj\":0,\"th\":0,\"l\":\"2.67p\"},{\"j\":2,\"h\":1,\"t\":1.66667,\"c\":"
    "3.66667,\"tj\":2,\"th\":1,\"l\":\"2\"}]}";

static Json layout(const char* mode, const char* diagram, double now, double w, double h, const char* objects = nullptr) {
    Json v;
    jmcore::ParseJson(jm_layout_diagram(mode, diagram, objects, now, w, h), &v);
    return v;
}

static bool near(double a, double b) { return fabs(a - b) < 1e-9; }
static bool at(const Json* p, double x, double y) { return p && near(p->num("x"), x) && near(p->num("y"), y); }

static std::vector<const Json*> from(const Json& l, const char* list, double x, double y) {
    std::vector<const Json*> out;
    for (const Json& a : l.get(list)->items)
        if (at(a.get("from"), x, y)) out.push_back(&a);
    return out;
}

static void testTimeline() {
    std::string t = jm_layout_timeline(2, 800);
    CHECK(t == "{\"nowX\":240,\"beatWidth\":100,\"before\":2.4,\"after\":5.6}", "two periods across: %s", t.c_str());
    Json v;
    jmcore::ParseJson(jm_layout_timeline(30, 1600), &v);
    CHECK(v.num("beatWidth") == 100, "at most 16 beats");
    CHECK(jm_layout_diagram("ladder", "{}", nullptr, 0, 800, 100) == std::string("null"), "no diagram");
    CHECK(jm_layout_diagram("bogus", k531, nullptr, 0, 800, 100) == std::string("null"), "no such mode");
    CHECK(jm_layout_diagram("ladder", k531, nullptr, NAN, 800, 100) == std::string("null") &&
              jm_layout_diagram("ladder", k531, nullptr, 0, 0, 100) == std::string("null"),
          "no time or no size");
    CHECK(jm_layout_value_color(NAN) == 0xf472b6, "a value that is not a number");
}

static void testLadder() {
    Json l = layout("ladder", k531, 0.5, 1200, 100);
    const Json& rails = *l.get("rails");
    CHECK(rails.items.size() == 2 && rails.items[0].num("y") == 24 && rails.items[1].num("y") == 76, "rails");
    CHECK(l.num("nowX") == 360, "now at 360");
    bool allCross = true;
    for (const Json& c : l.get("curves")->items) allCross = allCross && c.str("kind") == "cross";
    CHECK(allCross, "odd throws all cross");
    auto five = from(l, "curves", 310, 76);
    CHECK(five.size() == 1 && at(five[0]->get("to"), 810, 24), "the 5 from beat 0 to beat 5");
    CHECK(five.size() == 1 && at(five[0]->get("object"), 360, 70.8), "a tenth of the way along");
    int current = 0, flying = 0;
    for (const Json& n : l.get("nodes")->items)
        if (n.flag("current")) {
            current++;
            CHECK(n.str("label") == "5" && n.get("at")->num("x") == 310, "current node");
        }
    for (const Json& c : l.get("curves")->items) flying += c.get("object") != nullptr;
    CHECK(current == 1 && flying == 3, "one current node, three objects in the air");
    CHECK(l.get("rungs")->items[0].n == 10 && l.get("rungs")->items[2].n == 210, "rungs");

    Json m = layout("ladder", kMultiplex, 0, 800, 100);
    int at240 = 0;
    for (const Json& n : m.get("nodes")->items)
        if (n.get("at")->num("x") == 240) {
            at240++;
            CHECK(n.str("label") == "[34]", "a multiplex is one node: %s", n.str("label").c_str());
        }
    CHECK(at240 == 1, "one node at the multiplex");

    Json h = layout("ladder", kHold, 0, 800, 100);
    bool arc = false, hold = false;
    for (const Json& c : h.get("curves")->items) {
        if (c.str("kind") == "self" && c.get("from")->num("x") == 240) arc = c.get("control")->num("y") < 24;
        if (c.str("kind") == "hold") hold = c.get("control")->num("y") == 76;
    }
    CHECK(arc && hold, "same-hand throws arc away; holds stay on the rail");

    Json p = layout("ladder", kPass, 0, 800, 140);
    CHECK(p.get("rails")->items.size() == 4 && p.get("rails")->items[1].num("y") == 49 && p.get("rails")->items[2].num("y") == 91,
          "a block per juggler");
    auto pass = from(p, "curves", 240, 21);
    CHECK(pass.size() == 1 && pass[0]->str("kind") == "pass" && at(pass[0]->get("to"), 540, 119), "passes between blocks");
}

static void testCausal() {
    Json l = layout("causal", k3, 0, 800, 100);
    CHECK(jmcore::WriteJson(*l.get("rows")) == "[{\"juggler\":0,\"hand\":null,\"y\":50}]", "one row");
    auto three = from(l, "arrows", 240, 50);
    CHECK(three.size() == 1 && at(three[0]->get("to"), 340, 50) && at(three[0]->get("control"), 290, 26) &&
              three[0]->flag("current") && !three[0]->flag("pass"),
          "the 3 forces the next throw, arcing above the row");
    for (const Json& n : l.get("nodes")->items)
        if (n.flag("current")) CHECK(n.num("labelSide") == 1 && n.str("label") == "3", "label below the row");

    Json f = layout("causal", k441, 0, 1200, 100);
    auto one = from(f, "arrows", 560, 50), four = from(f, "arrows", 360, 50);
    CHECK(one.size() == 1 && one[0]->get("to")->num("x") == 460, "the 1 points back a beat");
    CHECK(four.size() == 1 && four[0]->get("to")->num("x") == 560, "a 4 two beats on");

    Json s = layout("causal", kSync, 0, 800, 90);
    CHECK(s.get("rows")->items.size() == 2 && s.get("rows")->items[1].num("y") == 60, "a row per hand");
    auto twoX = from(s, "arrows", 240, 60), fourLeft = from(s, "arrows", 440, 60);
    CHECK(twoX.size() == 1 && at(twoX[0]->get("to"), 240, 30) && at(twoX[0]->get("control"), 240, 45), "the 2x");
    CHECK(fourLeft.size() == 1 && fourLeft[0]->get("control")->num("y") > 60, "the left row arcs down");

    Json p = layout("causal", kPass, 0, 800, 100);
    auto pass = from(p, "arrows", 240, 25);
    CHECK(pass.size() == 1 && at(pass[0]->get("to"), 340, 75) && pass[0]->flag("pass"), "passes go across");
    CHECK(from(layout("causal", kHold, 0, 800, 100), "arrows", 340, 50).empty(), "holds have no arrow");

    Json t = layout("causal", k86, 0, 800, 210);
    for (const Json& a : t.get("arrows")->items) CHECK(fabs(a.num("beats") - 2) > 0.01, "J3:86 holds have no arrow");
}

static void testObjects() {
    const char* objects = "[{\"j\":0,\"h\":0,\"tj\":0,\"th\":1,\"t\":0,\"c\":3,\"rgb\":16711680},"
                          "{\"j\":0,\"h\":1,\"tj\":0,\"th\":0,\"t\":-1,\"c\":2,\"rgb\":65280},"
                          "{\"j\":0,\"h\":0,\"tj\":0,\"th\":1,\"t\":-2,\"c\":1,\"rgb\":255}]";
    // 800 wide with now at 2: beats -0.4 to 7.6 at 100 px, so a throw at time t starts at 240 + 100 (t - 2)
    Json l = layout("ladder", k3, 2, 800, 100, objects);
    CHECK(l.get("curves") && l.get("curves")->items.size() > 5, "curves to colour");
    const int want[] = {0xff0000, 0x0000ff, 0x00ff00};  // the objects thrown at times 0, 1, 2, then again
    for (const Json& c : l.get("curves")->items) {
        double t = (c.get("from")->num("x") - 240) / 100 + 2;
        int expected = want[(((int)lround(t) % 3) + 3) % 3];
        CHECK(c.num("objectColor", -1) == expected, "the throw at %g: %06x", t, (int)c.num("objectColor", -1));
    }
    Json causal = layout("causal", k3, 0.5, 800, 100, objects);
    for (const Json& a : causal.get("arrows")->items) CHECK(a.get("objectColor") != nullptr, "every arrow coloured");
    Json plain = layout("ladder", k3, 0.5, 800, 100);
    for (const Json& c : plain.get("curves")->items) CHECK(c.get("objectColor") == nullptr, "no objects, no colour");
}

static void testSizes() {
    CHECK(jm_layout_strip_height("ladder", k531) == 110 && jm_layout_strip_height("ladder", kPass) == 140, "ladders");
    CHECK(jm_layout_strip_height("causal", k531) == 70 && jm_layout_strip_height("causal", kSync) == 110 &&
              jm_layout_strip_height("causal", kPass) == 110,
          "causal diagrams");
    CHECK(jm_layout_value_color(3) == 0x60a5fa && jm_layout_value_color(4.5) == 0xfacc15 &&
              jm_layout_value_color(12) == 0x2dd4bf && jm_layout_value_color(0.5) == 0xf472b6,
          "value colours");
}

int main() {
    testTimeline();
    testLadder();
    testCausal();
    testObjects();
    testSizes();
    printf("core layout tests: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
