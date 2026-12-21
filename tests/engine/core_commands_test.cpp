// The command table (jm_commands) in the apps' shared core: what the quick bar, the keyboard and the help screen
// can do in every port.
#include "core/include/jm_core.h"
#include "core/json.h"

#include <ctype.h>
#include <set>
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

static const std::set<std::string> kTraits = {"fullScreenWindow"};

static bool isList(const Json* v) { return v && v->kind == Json::Array && !v->items.empty(); }

// The ids in a list of objects, or of strings; "" for an item without one
static std::set<std::string> ids(const Json& list, const char* what) {
    std::set<std::string> seen;
    for (const Json& item : list.items) {
        std::string id = item.kind == Json::String ? item.s : item.str("id");
        CHECK(!id.empty(), "%s: an item without an id", what);
        CHECK(seen.insert(id).second, "%s: %s twice", what, id.c_str());
    }
    return seen;
}

static void checkNeeds(const Json& item, const char* what) {
    const Json* needs = item.get("needs");
    if (!needs) return;
    CHECK(needs->kind == Json::String && kTraits.count(needs->s), "%s %s: needs %s", what, item.str("id").c_str(),
          needs->kind == Json::String ? needs->s.c_str() : "not a string");
}

int main() {
    Json table;
    CHECK(jmcore::ParseJson(jm_commands(), &table) && table.kind == Json::Object, "jm_commands is an object");
    const Json *groups = table.get("groups"), *commands = table.get("commands");
    const Json *controls = table.get("quickControls"), *pinned = table.get("defaultPinned");
    CHECK(isList(groups) && isList(commands) && isList(controls) && isList(pinned), "the four lists");
    if (failures) {
        printf("core commands tests: %d failure(s)\n", failures);
        return 1;
    }

    std::set<std::string> groupIds = ids(*groups, "groups"), used;
    ids(*commands, "commands");
    std::set<std::string> keys;
    for (const Json& c : commands->items) {
        std::string id = c.str("id"), group = c.str("group");
        CHECK(groupIds.count(group), "command %s: group %s", id.c_str(), group.c_str());
        used.insert(group);
        checkNeeds(c, "command");
        const Json* k = c.get("keys");
        CHECK(isList(k), "command %s: no keys", id.c_str());
        if (!k) continue;
        for (const Json& key : k->items) {
            CHECK(key.kind == Json::String && key.s.size() == 1 && isprint((unsigned char)key.s[0]),
                  "command %s: key \"%s\" is not one printable character", id.c_str(), key.s.c_str());
            // letters run in either case, so 'p' and 'P' are the same key
            std::string folded(1, (char)tolower((unsigned char)(key.s.empty() ? 0 : key.s[0])));
            CHECK(keys.insert(folded).second, "key \"%s\" runs two commands", key.s.c_str());
        }
    }
    for (const std::string& g : groupIds) CHECK(used.count(g), "group %s has no commands", g.c_str());

    std::set<std::string> controlIds = ids(*controls, "quickControls");
    for (const Json& q : controls->items) checkNeeds(q, "quick control");
    CHECK(controlIds.count("settings"), "Settings must be available to pin");
    CHECK(!ids(*pinned, "defaultPinned").count("settings"), "Settings must be opt-in");
    for (const Json& p : pinned->items) {
        CHECK(p.kind == Json::String && controlIds.count(p.s), "default pin %s is not a quick control", p.s.c_str());
        for (const Json& q : controls->items)
            CHECK(q.str("id") != p.s || !q.get("needs"), "default pin %s is not on every platform", p.s.c_str());
    }

    printf("core commands tests: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
