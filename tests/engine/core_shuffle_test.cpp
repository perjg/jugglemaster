// Randomize's picks (jm_shuffler_*), pattern titles, and the generator's choices (jm_generator_*) in the apps'
// shared core, checked against generator.h's values.
#include "core/include/jm_core.h"
#include "core/json.h"
#include "generator.h"

#include <map>
#include <set>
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

static Json parse(const char* text) {
    Json v;
    jmcore::ParseJson(text ? text : "", &v);
    return v;
}

static Json pattern(const std::string& id, const char* category, const char* version = "jm", int objects = 3,
                    bool toy = false) {
    Json p = Json::MakeObject();
    Json cats = Json::MakeArray();
    cats.push(category);
    Json tags = Json::MakeArray();
    if (toy) tags.push("toy");
    p.set("id", id).set("name", id).set("categories", cats).set("tags", tags).set("objects", objects);
    p.set("jugglers", id.rfind("pass", 0) == 0 ? 2 : 1);
    Json v = Json::MakeObject();
    v.set("site", std::string(version) == "jm" ? std::to_string(objects) : std::to_string(objects) + "c");
    p.set(version, v);
    return p;
}

struct Shuffler {
    jm_library* lib;
    jm_shuffler* s;
    unsigned seed;
    explicit Shuffler(const std::vector<Json>& patterns, unsigned seed = 1) : seed(seed) {
        Json file = Json::MakeObject();
        Json list = Json::MakeArray();
        for (const Json& p : patterns) list.push(p);
        file.set("patterns", list);
        lib = jm_library_new("{}");
        jm_library_add_file(lib, jmcore::WriteJson(file).c_str());
        s = jm_shuffler_new(lib);
    }
    ~Shuffler() {
        jm_shuffler_free(s);
        jm_library_free(lib);
    }
    Json next() { return parse(jm_shuffler_next(s, seed = seed * 1664525u + 1013904223u)); }
};

static void testExclusions() {
    Shuffler s({pattern("a", "learn-3"), pattern("b", "hard"), pattern("c", "toys", "jm", 3, true),
                pattern("e", "hard", "js"), pattern("g", "shower", "jm", 2), pattern("h", "shower", "jm", 13),
                pattern("ok3", "shower"), pattern("ok12", "shower", "jm", 12)});
    CHECK(jm_shuffler_candidates(s.s) == 2, "tutorials, extremes, toys and 3 to 12 objects: %d", jm_shuffler_candidates(s.s));
    std::set<std::string> seen;
    for (int i = 0; i < 20; i++) seen.insert(s.next().str("pattern"));
    CHECK(seen == std::set<std::string>({"ok3", "ok12"}), "only the candidates");
}

static void testRules() {
    std::vector<Json> library;
    for (int i = 0; i < 30; i++) library.push_back(pattern("solo" + std::to_string(i), "isaac-orr"));
    for (int i = 0; i < 12; i++) library.push_back(pattern("pass" + std::to_string(i), "passing-2-6", "js", 6));
    for (int i = 0; i < 6; i++) library.push_back(pattern("js" + std::to_string(i), "clubs", "js", 5));
    Shuffler s(library, 7);
    Json settings = parse(jm_shuffler_settings());
    int recentLimit = (int)settings.num("recentLimit"), passingEvery = (int)settings.num("passingEvery");
    int sincePassing = 0, passing = 0, twoD = 0, inJuggleMaster = 0, other = 0;
    std::vector<std::string> history;
    std::set<std::string> passObjects, soloObjects;
    for (int i = 0; i < 2000; i++) {
        Json pick = s.next();
        std::string id = pick.str("pattern"), version = pick.str("version");
        for (size_t k = history.size() > (size_t)recentLimit ? history.size() - recentLimit : 0; k < history.size(); k++)
            CHECK(history[k] != id, "no repeat within %d: %s", recentLimit, id.c_str());
        history.push_back(id);
        bool switchEngine = pick.flag("switchEngine");
        bool inJuggleSaver = (version == "js") != switchEngine;
        std::string object = pick.get("object")->kind == Json::Null ? "null" : pick.str("object");
        if (switchEngine) other++;
        if (id.rfind("pass", 0) == 0) {
            passing++;
            sincePassing = 0;
            passObjects.insert(object);
        } else {
            sincePassing++;
            if (inJuggleSaver) CHECK(object == "null", "a JuggleSaver site keeps its objects");
            else soloObjects.insert(object);
        }
        CHECK(sincePassing < passingEvery, "every fifth passes");
        if (inJuggleSaver) CHECK(!pick.flag("twoD"), "2D only in JuggleMaster");
        else {
            inJuggleMaster++;
            if (pick.flag("twoD")) twoD++;
        }
    }
    CHECK(passing > 2000 / 5, "passing picks: %d", passing);
    CHECK(passObjects == std::set<std::string>({"club", "fish"}), "passing objects");
    CHECK(soloObjects == std::set<std::string>({"ball", "club", "ring"}), "solo objects");
    CHECK(twoD > inJuggleMaster / 30 && twoD < inJuggleMaster / 8, "about one in fifteen in 2D: %d of %d", twoD, inJuggleMaster);
    CHECK(other > 2000 / 4 / 2 && other < 2000 / 4 * 2, "now and then the other engine: %d", other);
}

static void testVersions() {
    Json both = pattern("both", "shower");
    Json js = Json::MakeObject();
    js.set("site", "3c");
    both.set("prefer", "js").set("js", js);
    Json only = pattern("only", "shower");
    only.set("only", "jm");
    Shuffler s({both, only}, 3);
    std::set<std::string> versions;
    for (int i = 0; i < 400; i++) {
        Json pick = s.next();
        if (pick.str("pattern") == "only") CHECK(pick.str("version") == "jm" && !pick.flag("switchEngine"), "only");
        else {
            CHECK(!pick.flag("switchEngine"), "the other stored version");
            versions.insert(pick.str("version"));
        }
    }
    CHECK(versions == std::set<std::string>({"jm", "js"}), "both versions");
}

static void testBounce() {
    Json pass = pattern("passB", "bounce-passing", "js", 7), solo = pattern("soloB", "bounce-solo", "js", 4);
    Json a = Json::MakeObject(), b = Json::MakeObject();
    a.set("site", "<4pB 3|3 4pB>");
    b.set("site", "4^B");
    pass.set("only", "js").set("js", a);
    solo.set("only", "js").set("js", b);
    Shuffler s({pass, solo}, 5);
    for (int i = 0; i < 50; i++) CHECK(s.next().get("object")->kind == Json::Null, "bounce patterns keep their balls");
    Shuffler none({});
    CHECK(none.next().kind == Json::Null && jm_shuffler_candidates(none.s) == 0, "nothing to offer");
}

static void testTitle() {
    CHECK(std::string(jm_pattern_title("Mills Mess", "441")) == "\"Mills Mess\"", "a name");
    CHECK(std::string(jm_pattern_title("5 3 1", "531")) == "null", "a name that is its site");
    CHECK(std::string(jm_pattern_title("(4,2X)", "(4,2x)")) == "null", "in any case");
}

static void testGenerator() {
    Json o = parse(jm_generator_options(
        "{\"kind\":\"sync\",\"objects\":40,\"period\":0,\"maxThrow\":9,\"multiplex\":true,\"bounce\":\"force\","
        "\"prime\":false,\"ground\":true,\"no0\":true,\"no2\":false,\"extra\":1}"));
    CHECK(o.str("kind") == "sync" && o.num("objects") == 12 && o.num("period") == 1 && o.num("maxThrow") == 9,
          "clamped: %s", jmcore::WriteJson(o).c_str());
    CHECK(o.flag("multiplex") && o.str("bounce") == "force" && !o.get("extra"), "kept");
    Json args = parse(jm_generator_args(jmcore::WriteJson(o).c_str()));
    CHECK(args.num("kind") == GEN_SYNC && args.num("multiplex") == 2 && args.num("bounce") == GEN_BOUNCE_NONE &&
              args.num("flags") == (GEN_GROUND | GEN_NO0) && args.num("maxPeriod") == 1,
          "args: %s", jmcore::WriteJson(args).c_str());
    Json lift = parse(jm_generator_args("{\"kind\":\"passing\",\"bounce\":\"lift\"}"));
    CHECK(lift.num("kind") == GEN_PASSING && lift.num("bounce") == GEN_BOUNCE_LIFT &&
              lift.num("flags") == (GEN_PRIME | GEN_NO0 | GEN_NO2),
          "defaults: %s", jmcore::WriteJson(lift).c_str());
    Json force = parse(jm_generator_args("{\"kind\":\"async\",\"bounce\":\"force\"}"));
    CHECK(force.num("kind") == GEN_ASYNC && force.num("bounce") == GEN_BOUNCE_FORCE && force.num("multiplex") == 1,
          "async, force bounce: %s", jmcore::WriteJson(force).c_str());
    Json huge = parse(jm_generator_options("{\"objects\":1e400,\"period\":-1e400}"));
    CHECK(huge.num("objects") == 3 && huge.num("period") == 5, "numbers too big to read take the default");
    Json d = parse(jm_generator_options("not json")), schema = parse(jm_generator_schema());
    CHECK(jmcore::WriteJson(d) == jmcore::WriteJson(*schema.get("defaults")) && d.num("objects") == 3, "defaults");
    CHECK(schema.get("ranges")->get("maxThrow")->num("max") == 15 && schema.num("limit") == 500, "ranges");
    CHECK(parse(jm_generator_options("{\"objects\":4.5,\"kind\":\"x\"}")).num("objects") == 3, "not whole");
}

int main() {
    testExclusions();
    testRules();
    testVersions();
    testBounce();
    testTitle();
    testGenerator();
    printf("core shuffle tests: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
