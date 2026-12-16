// The pattern library in the apps' shared core (jm_core.h: jm_library_*, jm_pattern_derive): it reads the
// library as the engine tests do, finds and steps through patterns, searches, and exports the classic files.
// Usage: core_library_test <data/library>
#include "core/include/jm_core.h"
#include "core/json.h"
#include "library_json.h"

#include <stdio.h>
#include <string>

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

static std::string current(const char* name, const char* site, const char* category, bool fromLibrary = true) {
    Json c = Json::MakeObject();
    c.set("name", name).set("site", site).set("categoryId", category).set("fromLibrary", fromLibrary);
    return jmcore::WriteJson(c);
}

static jm_library* load(const std::string& dir) {
    std::string index;
    if (!readText(dir + "/index.json", &index)) return nullptr;
    jm_library* lib = jm_library_new(index.c_str());
    if (!lib) return nullptr;
    for (const Json& f : parse(jm_library_files(lib)).items) {
        std::string text;
        CHECK(readText(dir + "/" + f.s, &text) && jm_library_add_file(lib, text.c_str()), "file %s", f.s.c_str());
    }
    return lib;
}

static void testReading(jm_library* lib, const Library& engine) {
    Json json = parse(jm_library_json(lib));
    const Json* patterns = json.get("patterns");
    const Json* categories = json.get("categories");
    CHECK(patterns && patterns->items.size() == engine.patterns.size(), "every pattern: %zu",
          patterns ? patterns->items.size() : 0);
    CHECK(categories && categories->items.size() == engine.categories.size(), "every category");
    for (size_t i = 0; patterns && i < patterns->items.size() && i < engine.patterns.size(); i++) {
        const Json& p = patterns->items[i];
        const LibraryPattern& e = engine.patterns[i];
        CHECK(p.str("id") == e.id && p.str("name") == e.name, "pattern %zu: %s", i, e.id.c_str());
        if (e.hasJm)
            CHECK(p.get("jm") && p.get("jm")->str("style") == e.jm.style && p.get("jm")->num("hr") == e.jm.hr,
                  "JuggleMaster version of %s", e.id.c_str());
        CHECK(p.get("derived") && p.get("derived")->get("sites"), "derived %s", e.id.c_str());
    }
    const Json& tricks = categories->items[1];
    CHECK(tricks.str("label") == "Tricks \xe2\x80\xba 3 objects" && tricks.str("parentId") == "tricks",
          "category label: %s", tricks.str("label").c_str());
    CHECK(categories->items[0].get("parentId")->kind == Json::Null && !categories->items[0].flag("leaf"), "top category");
    CHECK(json.get("styles")->get("Mills Mess") != nullptr, "styles");
    CHECK(jm_library_new("not json") == nullptr && jm_library_add_file(lib, "{}") == 0, "bad files");
}

static void testFind(jm_library* lib) {
    CHECK(std::string(jm_library_find(lib, "300", "", "", "")) == "1-ball-out-of-a-3-cascade", "find by site");
    CHECK(std::string(jm_library_find(lib, "no such site", "", "", "")) == "", "nothing found");
    CHECK(std::string(jm_library_find(lib, "612", "Mills Mess Box", "mills-mess", "Mills Mess")) == "mills-mess-box",
          "find by name, category and style");
    CHECK(std::string(jm_library_find_current(lib, current("Mills Mess Box", "612", "mills-mess").c_str())) ==
              "mills-mess-box",
          "current");
    CHECK(std::string(jm_library_find_current(lib, current("", "612", "", false).c_str())) == "", "a typed siteswap");
    CHECK(std::string(jm_library_current_category(lib, "mills-mess-box", current("", "612", "nope").c_str())) ==
              "mills-mess",
          "home category");
}

static void testStepping(jm_library* lib) {
    Json first = parse(jm_library_patterns_in(lib, "learn-3"));
    CHECK(first.items.size() > 2 && first.items[0].s == "1-ball-out-of-a-3-cascade" && first.items[1].s == "throw-twice",
          "patterns in a category");
    std::string start = current("1 Ball out of a 3-Cascade", "300", "learn-3");
    CHECK(std::string(jm_library_adjacent_pattern(lib, start.c_str(), 1)) == "throw-twice", "next pattern");
    CHECK(std::string(jm_library_adjacent_pattern(lib, start.c_str(), -1)) == first.items.back().s, "wraps back");
    Json next = parse(jm_library_adjacent_category(lib, start.c_str(), 1));
    CHECK(next.str("categoryId") == "learn-4", "next category: %s", next.str("categoryId").c_str());
    Json typed = parse(jm_library_adjacent_category(lib, current("", "531", "", false).c_str(), 1));
    CHECK(typed.str("categoryId") == "tricks-3" && typed.str("pattern") == "3-ball-flash",
          "from a typed siteswap, the first category: %s %s", typed.str("categoryId").c_str(), typed.str("pattern").c_str());
    Json groups = parse(jm_library_category_groups(lib));
    CHECK(groups.items.size() > 3 && groups.items[0].str("title") == "Tricks" &&
              groups.items[0].get("categories")->items[0].s == "tricks-3",
          "groups");
}

static void testSearch(jm_library* lib) {
    Json all = parse(jm_library_search(lib, "", "", nullptr));
    Json json = parse(jm_library_json(lib));
    CHECK(all.items.size() == json.get("patterns")->items.size(), "empty text finds every pattern");
    Json mills = parse(jm_library_search(lib, "  mILLS mess box ", "", nullptr));
    CHECK(mills.items.size() == 1 && mills.items[0].s == "mills-mess-box", "name, any case, trimmed");
    Json nino = parse(jm_library_search(lib, "NI\xc3\x91O", "", nullptr));
    CHECK(nino.items.size() == 1, "Latin-1 letters in any case");
    Json byKey = parse(jm_library_search(lib, "6 1 2", "K", "{\"mills-mess-box\":\"K\"}"));
    CHECK(byKey.items.size() == 1 && byKey.items[0].s == "mills-mess-box", "the same throws written another way");
    Json word = parse(jm_library_search(lib, "zzz", "K", "{\"mills-mess-box\":\"K\"}"));
    CHECK(word.items.empty(), "words are not searched by throws");
}

static void testExport(jm_library* lib) {
    std::string jm = jm_library_export_jm(lib), js = jm_library_export_js(lib);
    CHECK(jm.rfind("/-------------------------------------\n", 0) == 0 && jm.find("/[ Learning - 3-ball cascade, step by step ]") != std::string::npos,
          "JuggleMaster file");
    CHECK(jm.find("%Mills Mess\n{") != std::string::npos, "a style defined where first used");
    CHECK(js.find("\r\n$ Passing - ") != std::string::npos && js.size() > 2 && js.substr(js.size() - 2) == "\r\n",
          "JuggleSaver file");
    Json block = parse(jm_style_block("Normal", "[13,0,4,0]"));
    CHECK(block.items.size() == 2 && block.items[1].s == "{ 13,  0}{  4,  0}", "style block: %s",
          block.items.size() > 1 ? block.items[1].s.c_str() : "");
    CHECK(std::string(jm_library_style_rows(lib, "Normal")) == "[13,0,4,0]", "Normal's rows");
    CHECK(std::string(jm_library_style_rows(lib, "No such")) == "null", "no style");
}

// Over every pattern: it is found by its sites, its derived data agrees with its versions, and stepping on and
// back returns to it
static void testWholeLibrary(jm_library* lib) {
    Json json = parse(jm_library_json(lib));
    int checked = 0;
    for (const Json& p : json.get("patterns")->items) {
        std::string id = p.str("id");
        const Json& d = *p.get("derived");
        for (const char* fixed : {"", "jm", "js"}) {
            std::string open = d.get("open")->str(fixed);
            CHECK(p.get(open.c_str()) != nullptr, "%s opens in a version it has", id.c_str());
        }
        for (const Json& site : d.get("sites")->items) {
            std::string version = d.get("siteVersions")->str(site.s);
            const Json* v = p.get(version.c_str());
            bool holds = v && (v->str("site") == site.s || (v->get("sites") && [&] {
                for (const auto& f : v->get("sites")->fields)
                    if (f.second.s == site.s) return true;
                return false;
            }()));
            CHECK(holds, "%s: %s is in its %s version", id.c_str(), site.s.c_str(), version.c_str());
            std::string by = jm_library_find(lib, site.s.c_str(), p.str("name").c_str(), "", "");
            CHECK(!by.empty(), "%s is found by %s", id.c_str(), site.s.c_str());
        }
        for (const Json& cat : p.get("categories")->items) {
            Json c = Json::MakeObject();
            const Json& first = d.get("sites")->items[0];
            c.set("name", p.str("name")).set("site", first.s).set("categoryId", cat.s).set("fromLibrary", true);
            std::string here = jmcore::WriteJson(c);
            if (std::string(jm_library_find_current(lib, here.c_str())) != id) continue;  // another with the same name
            Json there = Json::MakeObject();
            std::string next = jm_library_adjacent_pattern(lib, here.c_str(), 1);
            for (const Json& q : json.get("patterns")->items)
                if (q.str("id") == next)
                    there.set("name", q.str("name")).set("site", q.get("derived")->get("sites")->items[0].s)
                        .set("categoryId", cat.s).set("fromLibrary", true);
            std::string back = jm_library_adjacent_pattern(lib, jmcore::WriteJson(there).c_str(), -1);
            CHECK(back == id || std::string(jm_library_find_current(lib, jmcore::WriteJson(there).c_str())) != next,
                  "%s: on and back in %s", id.c_str(), cat.s.c_str());
            checked++;
        }
    }
    CHECK(checked > 500, "stepped from %d patterns", checked);
}

static void testErrors() {
    jm_library* lib = jm_library_new("{\"files\":[\"a.json\",\"b.json\"]}");
    CHECK(jm_library_add_file(lib, "{\"patterns\":[]}") == 1 && jm_library_add_file(lib, "{oops") == 0, "files");
    Json errors = parse(jm_library_errors(lib));
    CHECK(errors.items.size() == 1 && errors.items[0].s.rfind("b.json: line 1", 0) == 0, "errors name the file: %s",
          jmcore::WriteJson(errors).c_str());
    jm_library_free(lib);
}

static void testDerive() {
    Json d = parse(jm_pattern_derive(
        "{\"id\":\"x\",\"name\":\"x\",\"categories\":[\"c\"],\"objects\":3,\"jugglers\":1,\"prefer\":\"jm\","
        "\"jm\":{\"site\":\"3\",\"style\":\"Normal\",\"hr\":0.2,\"dr\":0.4},"
        "\"js\":{\"site\":\"3c\",\"hr\":0.3,\"sites\":{\"ring\":\"3r\"}},\"tags\":[\"toy\"]}"));
    CHECK(jmcore::WriteJson(*d.get("sites")) == "[\"3\",\"3c\",\"3r\"]", "sites: %s", jmcore::WriteJson(*d.get("sites")).c_str());
    CHECK(d.get("open")->str("") == "jm" && d.get("open")->str("js") == "js", "open versions");
    CHECK(d.get("plays")->get("jm")->num("hr") == 0.2 && d.get("plays")->get("js")->num("dr") == 0.5 &&
              d.get("plays")->get("js")->str("style") == "Normal" &&
              d.get("plays")->get("jsObjects")->get("ring")->str("site") == "3r",
          "plays");
    CHECK(d.get("siteVersions")->str("3r") == "js" && d.get("siteVersions")->str("3") == "jm", "site versions");
    CHECK(d.flag("toy"), "toy");
    Json only = parse(jm_pattern_derive("{\"id\":\"y\",\"only\":\"js\",\"jm\":{\"site\":\"3\"},\"js\":{\"site\":\"3\"}}"));
    CHECK(only.get("open")->str("jm") == "js" && only.get("siteVersions")->str("3") == "js", "only one engine");
}

int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : "../../data/library";
    Library engine = readLibrary(dir);
    jm_library* lib = load(dir);
    CHECK(lib != nullptr, "library loads");
    if (lib) {
        testReading(lib, engine);
        testFind(lib);
        testStepping(lib);
        testSearch(lib);
        testExport(lib);
        testWholeLibrary(lib);
        jm_library_free(lib);
    }
    testDerive();
    testErrors();
    printf("core library tests: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
