// The pattern library (data/library) as the apps read it: every pattern plays in the engines it is
// written for, its versions are the same pattern, its counts are the engine's, and nothing in it refers
// to a category, style or engine that is not there. Uses the apps' C API (jm_capi).
#include "jm_capi.h"
#include "library_json.h"
#include "jugglesaver.h"
#include "routine.h"

#include <map>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

static const std::set<std::string> kObjects = {"ball", "club", "ring", "fish"};
static const std::set<std::string> kObjectStyles = {"beanbag", "stage-ball", "silicone-ball", "slim-club", "fish",
                                                    "two-tone-ring"};
static const std::set<std::string> kTags = {"toy"};

static std::string key(const std::string& site) { return jm_get_pattern_key(site.c_str()); }

// A field the reader does not know is a typo that would silently fall back to a default
static void checkFields(const char* id, const char* what, const Json* object, const std::set<std::string>& known) {
    if (!object) return;
    CHECK(object->kind == Json::Object, "%s: %s is not an object", id, what);
    for (const auto& f : object->fields) CHECK(known.count(f.first), "%s: unknown field \"%s\" in %s", id, f.first.c_str(), what);
}

// Whether some throw of a JuggleSaver site or routine bounces on the floor
static bool bounces(const char* site) {
    Routine routine;
    if (IsRoutine(site) && ExpandRoutine(site, &routine)) return bounces(routine.Site.c_str());
    int len = 0;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
    bool any = false;
    for (int i = 0; ext != NULL && i < len; i++) any = any || (ext[i].Flags & HAS_BOUNCE) != 0;
    free(ext);
    return any;
}

static bool isId(const std::string& id) {
    if (id.empty() || id.front() == '-' || id.back() == '-' || id.find("--") != std::string::npos) return false;
    for (char c : id)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    return true;
}

static void checkPattern(const Library& lib, const LibraryPattern& p, const std::map<std::string, const LibraryCategory*>& cats) {
    const char* id = p.id.c_str();
    CHECK(isId(p.id) && !p.name.empty(), "%s: a pattern needs an id (a-z, 0-9, -) and a name (\"%s\")", p.file.c_str(),
          p.name.c_str());
    checkFields(id, "the pattern", p.json,
                {"id", "name", "categories", "credits", "tags", "objects", "jugglers", "prefer", "only", "objectStyle",
                 "jm", "js"});
    checkFields(id, "jm", p.json->get("jm"), {"site", "style", "hr", "dr", "object"});
    checkFields(id, "js", p.json->get("js"), {"site", "object", "sites", "hr"});
    CHECK(!p.categories.empty(), "%s: no category", id);
    for (const std::string& c : p.categories) {
        auto it = cats.find(c);
        CHECK(it != cats.end(), "%s: no category \"%s\"", id, c.c_str());
        if (it != cats.end()) CHECK(it->second->leaf, "%s: category \"%s\" has categories of its own", id, c.c_str());
    }
    for (const std::string& t : p.tags) CHECK(kTags.count(t), "%s: unknown tag \"%s\"", id, t.c_str());
    CHECK(p.hasJm || p.hasJs, "%s: no JuggleMaster or JuggleSaver version", id);
    CHECK(p.prefer.empty() || ((p.prefer == "jm" || p.prefer == "js") && p.hasJm && p.hasJs),
          "%s: \"prefer\": \"%s\" needs both versions", id, p.prefer.c_str());
    CHECK(p.only.empty() || (p.only == "jm" && p.hasJm) || (p.only == "js" && p.hasJs),
          "%s: \"only\": \"%s\" names a version it does not have", id, p.only.c_str());
    CHECK(p.prefer.empty() || p.only.empty(), "%s: both \"prefer\" and \"only\"", id);
    CHECK(p.objectStyle.empty() || kObjectStyles.count(p.objectStyle), "%s: unknown object style \"%s\"", id,
          p.objectStyle.c_str());
    // a bounce pattern bounces silicone balls, unless it says otherwise
    CHECK(!p.hasJs || !bounces(p.js.site.c_str()) || !p.objectStyle.empty(), "%s bounces: no \"objectStyle\"", id);

    std::string first;  // the key every version must share
    if (p.hasJm) {
        const char* site = p.jm.site.c_str();
        CHECK(jm_is_valid_jm_pattern(site), "%s: JuggleMaster does not juggle %s", id, site);
        CHECK(p.jm.style == "Normal" || lib.styles.count(p.jm.style), "%s: no style \"%s\"", id, p.jm.style.c_str());
        CHECK(p.jm.object.empty() || kObjects.count(p.jm.object), "%s: unknown object \"%s\"", id, p.jm.object.c_str());
        CHECK(p.jm.sites.empty(), "%s: only a JuggleSaver version has sites for one object", id);
        CHECK(p.jm.hr >= 0.04 && p.jm.hr <= 1.0 && p.jm.dr >= 0.1 && p.jm.dr <= 0.9, "%s: hr %g or dr %g out of range", id,
              p.jm.hr, p.jm.dr);
        first = key(site);
        CHECK(!first.empty(), "%s: no key for %s", id, site);
        CHECK(jm_get_object_count(site) == p.objects, "%s: %d objects, the engine counts %d in %s", id, p.objects,
              jm_get_object_count(site), site);
        CHECK(p.jugglers == 1, "%s: a JuggleMaster pattern has one juggler", id);
    }
    if (p.hasJs) {
        std::vector<std::pair<std::string, std::string>> sites = {{"", p.js.site}};
        for (const auto& s : p.js.sites) sites.push_back(s);
        CHECK(p.js.object.empty() || kObjects.count(p.js.object), "%s: unknown object \"%s\"", id, p.js.object.c_str());
        CHECK(p.js.hr >= 0.04 && p.js.hr <= 1.0, "%s: hr %g out of range", id, p.js.hr);
        for (const auto& s : sites) {
            const char* site = s.second.c_str();
            CHECK(s.first.empty() || kObjects.count(s.first), "%s: a site for \"%s\", which is not an object", id,
                  s.first.c_str());
            CHECK(jm_is_valid_js_pattern(site), "%s: JuggleSaver does not juggle %s", id, site);
            std::string k = key(site);
            CHECK(!k.empty(), "%s: no key for %s", id, site);
            if (first.empty()) first = k;
            else CHECK(k == first, "%s: %s is not the same pattern as its other versions", id, site);
            CHECK(jm_get_object_count(site) == p.objects, "%s: %d objects, the engine counts %d in %s", id, p.objects,
                  jm_get_object_count(site), site);
            CHECK(jm_get_pattern_juggler_count(site) == p.jugglers, "%s: %d jugglers, the engine counts %d in %s", id,
                  p.jugglers, jm_get_pattern_juggler_count(site), site);
        }
    }
}

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: library_test <library dir>\n");
        return 2;
    }
    Library lib = readLibrary(argv[1]);
    for (const std::string& e : lib.errors) CHECK(false, "library: %s", e.c_str());

    std::map<std::string, const LibraryCategory*> cats;
    for (const LibraryCategory& c : lib.categories) {
        CHECK(isId(c.id) && !c.name.empty(), "a category needs an id (a-z, 0-9, -) and a name (\"%s\")", c.name.c_str());
        CHECK(!cats.count(c.id), "two categories \"%s\"", c.id.c_str());
        CHECK(c.depth <= 2, "category \"%s\" is more than three levels down", c.id.c_str());
        cats[c.id] = &c;
    }
    for (const auto& s : lib.styles) {
        CHECK(!s.second.empty() && s.second.size() % 4 == 0, "style \"%s\": rows of four numbers", s.first.c_str());
        CHECK(s.second.size() / 4 <= 255, "style \"%s\": more than 255 rows", s.first.c_str());
    }

    std::set<std::string> ids;
    std::map<std::string, std::string> passing, jmVersions, jsSites;
    std::map<std::string, int> perCategory;
    for (const LibraryPattern& p : lib.patterns) {
        CHECK(ids.insert(p.id).second, "two patterns \"%s\"", p.id.c_str());
        checkPattern(lib, p, cats);
        for (const std::string& c : p.categories) perCategory[c]++;

        // the same pattern twice: passing by its throws, JuggleMaster by site, style and height,
        // JuggleSaver by site and height (two solo sites with the same throws can place them differently)
        if (p.jugglers > 1) {
            // where the jugglers stand makes another pattern of the same throws
            size_t at = FormationStart(p.js.site.c_str());
            std::string k = key(p.js.site) + (at < p.js.site.size() ? p.js.site.substr(at) : "");
            // and so does how the throws are made: positions, spins, from behind the back
            if (p.js.site.find_first_of("@*~") != std::string::npos) k += "|" + p.js.site;
            CHECK(!passing.count(k), "%s and %s are the same passing pattern", passing[k].c_str(), p.id.c_str());
            passing[k] = p.id;
        }
        if (p.hasJm) {
            char text[64];
            snprintf(text, sizeof text, "|%.3f|%.3f", p.jm.hr, p.jm.dr);
            std::string k = p.jm.site + "|" + p.jm.style + text;
            CHECK(!jmVersions.count(k), "%s and %s are the same JuggleMaster pattern", jmVersions[k].c_str(), p.id.c_str());
            jmVersions[k] = p.id;
        }
        if (p.hasJs) {
            char text[32];
            snprintf(text, sizeof text, "|%.3f", p.js.hr);
            std::string k = p.js.site + text;
            CHECK(!jsSites.count(k), "%s and %s have the same JuggleSaver site and height", jsSites[k].c_str(),
                  p.id.c_str());
            jsSites[k] = p.id;
        }
    }
    for (const LibraryCategory& c : lib.categories)
        if (c.leaf) CHECK(perCategory[c.id] > 0, "category \"%s\" has no patterns", c.id.c_str());

    int both = 0;
    for (const LibraryPattern& p : lib.patterns) both += p.hasJm && p.hasJs;
    printf("library tests: %zu patterns (%d in both engines) in %zu categories, %d failure(s)\n", lib.patterns.size(),
           both, lib.categories.size(), failures);
    return failures == 0 ? 0 : 1;
}
