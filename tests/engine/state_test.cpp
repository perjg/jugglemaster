// The apps' links (jm_core.h: jm_state_*): reading a query into the settings, writing only what differs from
// the defaults in the web app's order, and the settings a browser remembers.
#include "core/include/jm_core.h"
#include "core/json.h"
#include "core/query.h"

#include <math.h>
#include <stdio.h>
#include <string>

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

static Json read(const std::string& query) {
    Json v;
    jmcore::ParseJson(jm_state_from_query(query.c_str()), &v);
    return v;
}

static std::string write(const Json& state) { return jm_state_to_query(jmcore::WriteJson(state).c_str()); }

// The defaults with some settings changed
static Json with(std::initializer_list<std::pair<const char*, Json>> changes) {
    Json state = read("");
    for (const auto& c : changes) state.set(c.first, c.second);
    return state;
}

static std::string field(const std::string& query, const char* key) {
    const Json* v = read(query).get(key);
    return v ? jmcore::WriteJson(*v) : "missing";
}

static void testDefaults() {
    Json d = read("");
    CHECK(d.str("pattern") == "3" && d.str("name") == "3 Cascade" && d.str("style") == "Normal", "pattern defaults");
    CHECK(d.str("mode") == "3d" && d.num("speed") == 3 && d.num("hr") == 0.17 && d.num("dr") == 0.5, "number defaults");
    CHECK(d.get("diagram") && d.get("diagram")->kind == Json::Null, "no diagram");
    CHECK(d.flag("colorJugglers") && !d.flag("hands") && !d.flag("randomize"), "flags");
    CHECK(write(d) == "pattern=3", "defaults write only the pattern: %s", write(d).c_str());
    CHECK(jmcore::WriteJson(read(write(d))) == jmcore::WriteJson(d), "and read back");
    CHECK(write(with({{"stage", "night"}})) == "stage=night", "a default pattern is left out beside a setting");
    CHECK(write(Json::MakeObject()) == "pattern=3" && std::string(jm_state_to_query("not json")) == "pattern=3",
          "bad state");
}

static void testWriteOrder() {
    Json s = with({{"pattern", "3b@(-0.5,0)>(1.5,0) 3b@(0.5,0)>(-1.5,0)"}, {"name", "Bounce, mine"},
                   {"style", "JuggleSaver"}, {"mode", "2d"}, {"showSiteswap", true}, {"camera", "rotate"},
                   {"fromLibrary", true}, {"categoryId", "js-bounce"}, {"object", "club"}, {"clubStyle", "slim"},
                   {"decoration", "white-handle"}, {"speed", 2.5}});
    std::string pattern = "3b%40%28-0.5%2C0%29%3E%281.5%2C0%29+3b%40%280.5%2C0%29%3E%28-1.5%2C0%29";
    std::string want = "pattern=" + pattern + "&name=Bounce%2C+mine&style=JuggleSaver&mode=2d&siteswap=1&camera=rotate" +
                       "&lib=1&cat=js-bounce&object=club&clubs=slim&decoration=white-handle&speed=2.5";
    CHECK(write(s) == want, "order: %s", write(s).c_str());
    Json all = with({{"engine", "js"}, {"fixedEngine", "jm"}, {"smooth", true}, {"hr", 0.2}, {"dr", 0.4},
                     {"colorJugglers", false}, {"hands", true}, {"floor", "off"}, {"shadows", "on"}, {"body", "torso"},
                     {"ballStyle", "beanbag"}, {"ringStyle", "two-tone"},
                     {"objectColoring", "thrower"}, {"stage", "theatre"}, {"trails", "air"}, {"feedWidth", 2},
                     {"randomize", true}, {"randomizeInterval", 40}, {"diagram", "causal"},
                     {"diagramColoring", "object"}, {"diagramSide", "left"}});
    CHECK(write(all) == "engine=js&fixengine=jm&smooth=1&hr=0.2&dr=0.4&balls=beanbag&rings=two-tone&jcolors=0"
                        "&hands=1&floor=0&shadows=1&body=torso"
                        "&ocolor=thrower&stage=theatre&trails=air&feed=2&random=1&interval=40&diagram=causal"
                        "&dcolor=object&dside=left",
          "every setting: %s", write(all).c_str());
    CHECK(write(read(write(all))) == write(all), "every setting reads back");
}

static void testNames() {
    CHECK(write(with({{"pattern", "531"}, {"name", "531"}})) == "pattern=531", "name equal to the pattern");
    CHECK(field("pattern=531", "name") == "\"531\"", "name from the pattern");
    CHECK(field("name=x", "name") == "\"x\"", "name alone");
    CHECK(write(with({{"name", "3 Cascade"}, {"pattern", "531"}})) == "pattern=531", "default name not written");
    Json s = with({{"pattern", "(4,2x)(2x,4)"}, {"name", "Box & co"}, {"style", "Mills Mess"}, {"object", "ring"},
                   {"speed", 10}, {"categoryId", "x"}});
    CHECK(jmcore::WriteJson(read(write(s))) == jmcore::WriteJson(s), "round trip: %s", write(s).c_str());
}

static void testInvalid() {
    CHECK(jmcore::WriteJson(read("?mode=4d&object=knife&speed=12&siteswap=yes&autorotate=0")) ==
              jmcore::WriteJson(read("")),
          "invalid values take the defaults");
    CHECK(field("speed=abc", "speed") == "3" && field("speed=", "speed") == "3", "speed not a number");
    CHECK(field("speed=%202.5%20", "speed") == "2.5", "speed with spaces");
    CHECK(field("speed=%C2%A02%E3%80%80", "speed") == "2", "speed with Unicode spaces");
    CHECK(field("speed=%C2%A0", "speed") == "3", "speed of only a space is 0");
    CHECK(field("speed=1e0", "speed") == "1" && field("speed=0x2", "speed") == "2", "speed as JavaScript reads it");
    CHECK(field("hr=", "hr") == "0.17" && field("hr=2", "hr") == "0.17" && field("hr=0.04", "hr") == "0.04", "hr");
    CHECK(field("feed=9", "feedWidth") == "3" && field("feed=2.5", "feedWidth") == "3" &&
              field("feed=2.0", "feedWidth") == "2",
          "feed width");
    CHECK(field("interval=5", "randomizeInterval") == "20" && field("interval=60", "randomizeInterval") == "60",
          "interval");
    CHECK(field("floor=1&body=bogus", "floor") == "\"on\"" && field("floor=1&body=bogus", "body") == "\"auto\"",
          "floor and a bad body");
    CHECK(field("diagram=bogus", "diagram") == "null" && field("dside=bogus", "diagramSide") == "\"bottom\"",
          "bad diagram");
    CHECK(field("jcolors=0", "colorJugglers") == "false" && field("jcolors=1", "colorJugglers") == "true", "jcolors");
    CHECK(field("engine=xx", "engine") == "\"\"" && field("engine=js", "engine") == "\"js\"", "engine");
    CHECK(field("pattern=1&pattern=2", "pattern") == "\"1\"", "the first value");
    CHECK(field("decoration=bogus", "decoration") == "\"standard\"" && field("decoration=", "decoration") == "\"standard\"",
          "bad decoration");
}

static void testDecoding() {
    CHECK(field("pattern=3b+3b&name=Two%20words", "pattern") == "\"3b 3b\"", "plus is a space");
    CHECK(field("pattern=3b+3b&name=Two%20words", "name") == "\"Two words\"", "percent escape");
    CHECK(field("pattern=J2%3A966", "pattern") == "\"J2:966\"", "colon");
    CHECK(field("name=100%", "name") == "\"100%\"" && field("name=%zz%4", "name") == "\"%zz%4\"", "bad escapes kept");
    CHECK(field("name=bl%C3%A5", "name") == "\"bl\xc3\xa5\"", "UTF-8");
    CHECK(field("name=%FF", "name") == "\"\xef\xbf\xbd\"", "not UTF-8");
    // as a browser decodes them: each character that does not complete is one U+FFFD
    CHECK(field("name=a%E2%82b", "name") == "\"a\xef\xbf\xbd" "b\"", "a cut short character");
    CHECK(field("name=%F0%9F%98", "name") == "\"\xef\xbf\xbd\"", "a cut short 4-byte character");
    CHECK(field("name=%F0%9F%A4%B9", "name") == "\"\xf0\x9f\xa4\xb9\"", "a 4-byte character");
    CHECK(field("name=%ED%A0%80", "name") == "\"\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd\"", "a surrogate");
    CHECK(field("name=%C0%AF", "name") == "\"\xef\xbf\xbd\xef\xbf\xbd\"", "an overlong form");
    CHECK(write(with({{"name", "bl\xc3\xa5 *-._~'"}})) == "name=bl%C3%A5+*-._%7E%27", "encoding: %s",
          write(with({{"name", "bl\xc3\xa5 *-._~'"}})).c_str());
}

static void testRemembered() {
    CHECK(field("hands=0", "hands") == "false" && field("hands=1", "hands") == "true", "hands");
    CHECK(std::string(jm_state_remembered("hands=1")) == "{\"hands\":\"1\"}", "remember visible hands");
    CHECK(std::string(jm_state_merge_remembered("hands=0", "{\"hands\":\"1\"}")) == "hands=0", "explicit hands");
    std::string merged = jm_state_merge_remembered("pattern=531&speed=2", "{\"speed\":\"5\",\"mode\":\"2d\",\"pattern\":\"9\"}");
    CHECK(merged == "pattern=531&speed=2&mode=2d", "a link's value wins and only settings come back: %s", merged.c_str());
    CHECK(std::string(jm_state_merge_remembered("?", "bad")) == "", "nothing remembered");
    std::string saved = jm_state_remembered("pattern=531&speed=2&mode=2d&lib=1");
    CHECK(saved == "{\"speed\":\"2\",\"mode\":\"2d\"}", "what is remembered: %s", saved.c_str());
    CHECK(std::string(jm_state_remembered("object=club&clubs=slim&decoration=glitter")) ==
              "{\"clubs\":\"slim\",\"decoration\":\"glitter\"}",
          "the styles and the decoration are remembered, the object is not");
    CHECK(field("object=fish", "object") == "\"club\"" && field("object=fish", "clubStyle") == "\"fish\"" &&
              field("object=fish&clubs=slim", "clubStyle") == "\"slim\"",
          "an older link's fish are clubs in the fish style");
    CHECK(field("", "ballStyle") == "\"random\"" && field("balls=solid", "ballStyle") == "\"solid\"",
          "the styles are random unless chosen");
    CHECK(std::string(jm_state_remembered("camera=sweep&follow=b")) == "{\"camera\":\"sweep\"}",
          "the camera's motion is remembered, whom it follows is not");
    CHECK(field("camera=zoom&follow=c", "camera") == "\"zoom\"" && field("camera=zoom&follow=c", "follow") == "\"c\"" &&
              field("follow=z", "follow") == "\"off\"" && field("", "camera") == "\"still\"",
          "the camera's motion and the follow");
    CHECK(field("camera=random", "camera") == "\"random\"" && write(read("camera=random")) == "camera=random",
          "the random tour");
    CHECK(write(with({{"camera", "glide"}, {"follow", "all"}})) == "camera=glide&follow=all", "they are written: %s",
          write(with({{"camera", "glide"}, {"follow", "all"}})).c_str());
    CHECK(field("autorotate=1", "camera") == "\"rotate\"" && field("autorotate=1&camera=sweep", "camera") == "\"sweep\"" &&
              write(read("autorotate=1")) == "camera=rotate",
          "an older link's auto-rotate is the rotating camera");
    std::string older = jm_state_merge_remembered("pattern=531", "{\"autorotate\":\"1\"}");
    CHECK(field(older, "camera") == "\"rotate\"", "and so is an older visit's: %s", older.c_str());
    CHECK(std::string(jm_state_to_query("{\"autoRotate\":true}")) == "camera=rotate", "an older state's auto-rotate");
}

static void testSchema() {
    Json schema;
    CHECK(jmcore::ParseJson(jm_state_schema(), &schema), "schema reads");
    const Json* floor = schema.get("choices") ? schema.get("choices")->get("floor") : nullptr;
    CHECK(floor && floor->items.size() == 3 && floor->items[0].str("value") == "auto" && floor->items[0].num("engine") == 2,
          "floor choices");
    const Json* object = schema.get("choices")->get("object");
    CHECK(object && object->items.size() == 4 && object->items[3].str("value") == "ring" &&
              object->items[3].num("engine") == 3,
          "object choices");
    const Json* clubs = schema.get("choices")->get("clubStyle");
    CHECK(clubs && clubs->items.size() == 4 && clubs->items[0].str("value") == "random" &&
              clubs->items[3].str("value") == "fish" && clubs->items[3].num("engine") == 3,
          "club styles");
    const Json* stage = schema.get("choices")->get("stage");
    CHECK(stage && stage->items.size() == 6 && stage->items[5].str("value") == "park" && stage->items[5].num("engine") == 5,
          "stage choices");
    const Json* decoration = schema.get("choices")->get("decoration");
    CHECK(decoration && decoration->items.size() == 8 && decoration->items[0].str("value") == "standard" &&
              decoration->items[7].num("engine") == 7,
          "decoration choices");
    const Json* speed = schema.get("ranges")->get("speed");
    CHECK(speed && speed->num("min") == 0.1 && speed->num("max") == 10, "speed range");
    CHECK(schema.get("ranges")->get("randomizeInterval")->num("step") == 5, "interval step");
    CHECK(jmcore::WriteJson(*schema.get("defaults")) == jmcore::WriteJson(read("")), "defaults");
}

static void testNumbers() {
    CHECK(jmcore::JsNumber(" 12 ") == 12 && jmcore::JsNumber("") == 0 && jmcore::JsNumber(".5") == 0.5 &&
              jmcore::JsNumber("5.") == 5 && jmcore::JsNumber("-Infinity") == -INFINITY,
          "numbers");
    CHECK(isnan(jmcore::JsNumber("1,5")) && isnan(jmcore::JsNumber("0x")) && isnan(jmcore::JsNumber("1e")) &&
              isnan(jmcore::JsNumber("-0x5")) && isnan(jmcore::JsNumber("inf")) && isnan(jmcore::JsNumber(".")),
          "not numbers");
}

int main() {
    testDefaults();
    testWriteOrder();
    testNames();
    testInvalid();
    testDecoding();
    testRemembered();
    testSchema();
    testNumbers();
    printf("state tests: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
