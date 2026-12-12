// The passing editor's edits through the apps' C API (jm_passing_*, passing_grid.h).
#include "jm_capi.h"

#include <stdio.h>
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

static std::string set(const char* site, int j, int k, int value, int to, int cross = 0) {
    return jm_passing_set_throw(site, j, k, value, to, cross);
}

static void testSetThrow() {
    CHECK(set("<3p 3 3|3p 3 3>", 0, 1, 4, 1) == "<3p 4p 3|3p 3 3>", "a pass: %s", set("<3p 3 3|3p 3 3>", 0, 1, 4, 1).c_str());
    CHECK(set("<3p 3 3|3p 3 3>", 0, 0, 4, 0, 1) == "<4x 3 3|3p 3 3>", "a self throw with x");
    CHECK(set("<3pc 3c 3c|3pc 3c 3c>", 1, 2, 0, 1) == "<3pc 3c 3c|3pc 3c 0>", "a 0 drops the object letter");
    CHECK(set("<3pc 0 3c|3pc 3c 3c>", 0, 1, 4, 0) == "<3pc 4c 3c|3pc 3c 3c>", "a throw where there was a 0 takes the row's objects");
    CHECK(set("<3p 3|3p 3|3p 3>", 0, 0, 3, 2) == "<3p3 3|3p 3|3p 3>", "among three, the receiver's number: %s",
          set("<3p 3|3p 3|3p 3>", 0, 0, 3, 2).c_str());
    CHECK(set("not passing", 0, 0, 3, 0) == "not passing", "nothing to edit");
}

static void testInterleaved() {
    std::string s = set("J2:966", 0, 0, 7, 1);
    // 966 comes round to the first juggler after six slots, and the first slot becomes the first juggler's alone
    CHECK(s == "J2:766966", "a J<n>: throw: %s", s.c_str());
    CHECK(jm_passing_value_to("J2:966", 0, 6, 1) == 7, "the nearest value to the other juggler");
    CHECK(jm_passing_value_to("J2:966", 0, 6, 0) == 6, "to oneself");
}

static void testBeats() {
    CHECK(std::string(jm_passing_insert_beat("<3p 3|3p 3>", 1)) == "<3p 3 3|3p 3 3>", "a copy of a beat: %s",
          jm_passing_insert_beat("<3p 3|3p 3>", 1));
    CHECK(std::string(jm_passing_remove_beat("<3p 3 3|3p 3 3>", 0)) == "<3 3|3 3>", "the first beat out: %s",
          jm_passing_remove_beat("<3p 3 3|3p 3 3>", 0));
    CHECK(std::string(jm_passing_remove_beat("<3p 3 3|3p 3 3>", 2)) == "<3p 3|3p 3>", "the last beat out");
}

static void testJugglers() {
    std::string three = jm_passing_add_juggler("<3p 3|3p 3>");
    CHECK(three == "<3p2 3|3p1 3|3 3>", "another juggler: %s", three.c_str());
    CHECK(std::string(jm_passing_remove_juggler(three.c_str(), 2)) == "<3p 3|3p 3>", "and back: %s",
          jm_passing_remove_juggler(three.c_str(), 2));
    CHECK(std::string(jm_passing_remove_juggler("<3p 3|3p 3>", 0)) == "<3p 3|3p 3>", "two jugglers stay");
    std::string editor = jm_passing_editor("<3p 3|3p 3>");
    CHECK(editor == "{\"canChangeJugglers\":true,\"maxJugglers\":8,\"maxValue\":35,\"editable\":[[true,true],[true,true]]}",
          "editor: %s", editor.c_str());
    std::string sync = jm_passing_editor("<(4x,4xp)|(4x,4xp)>");
    CHECK(strstr(sync.c_str(), "\"canChangeJugglers\":false") && !strstr(sync.c_str(), "true"), "sync rows: %s",
          sync.c_str());
}

static void testFixes() {
    std::string fixes = jm_passing_fixes("<4p 3|3p 3>", 3, 1e9);
    CHECK(fixes == "[{\"site\":\"<5p 3|3p 3>\",\"changes\":[{\"j\":0,\"k\":0,\"text\":\"5p\"}]},"
                   "{\"site\":\"<3p 3|3p 3>\",\"changes\":[{\"j\":0,\"k\":0,\"text\":\"3p\"}]},"
                   "{\"site\":\"<4p 3|3p 4>\",\"changes\":[{\"j\":1,\"k\":1,\"text\":\"4\"}]}]",
          "fixes, the throw behind the problem first: %s", fixes.c_str());
    std::string one = jm_passing_fixes("<4p 3|3p 3>", 1, 1e9);
    CHECK(one == "[{\"site\":\"<5p 3|3p 3>\",\"changes\":[{\"j\":0,\"k\":0,\"text\":\"5p\"}]}]", "at most one: %s",
          one.c_str());
    std::string two = jm_passing_fixes("J2:967", 1, 1e9);
    CHECK(two == "[{\"site\":\"J2:867867\",\"changes\":[{\"j\":1,\"k\":1,\"text\":\"8\"},{\"j\":0,\"k\":0,\"text\":\"8\"}]}]",
          "two changes: %s", two.c_str());
    CHECK(std::string(jm_passing_fixes("<4p 3|3p 3>", 3, 0)) == "[]", "no time to look");
    CHECK(std::string(jm_passing_fixes("<3p 3|3p 3>", 3, 1e9)) == "[]", "nothing to fix");
    CHECK(std::string(jm_passing_make_pass_type("<3p 3|3p 3>", 0, 0, 1)) == "<4p 3|3p 3>", "a diagonal pass");
    CHECK(std::string(jm_passing_make_pass_type("<3p 3|3p 3>", 0, 0, 0)) == "", "already straight");
    CHECK(std::string(jm_passing_make_pass_type("<3p 3|3p 3>", 0, 1, 1)) == "", "a self throw is no pass");
    CHECK(std::string(jm_passing_make_pass_type("J2:966", 0, 0, 1)) == "", "J<n>: passes go by value");
}

// What the editor did before it moved into the engine library, for edits the cases above leave out
static void testGoldens() {
    struct Case {
        std::string got;
        const char* want;
    } cases[] = {
        {jm_passing_add_juggler("<[3p/3] 3 0|3p 3 3>"), "<[3p2/3] 3 0|3p1 3 3|3 3 3>"},
        {jm_passing_remove_juggler("<[3p3/3] 3 0|3p 3 3|3 3 3p1>", 1), "<[3p/3] 3 0|3 3 3p>"},
        {jm_passing_remove_juggler("<3p2 3|3p3 3|3p1 3>", 0), "<3p 3|3 3>"},
        {jm_passing_insert_beat("J2:966", 1), "J2:96696966"},
        {jm_passing_remove_beat("J2:966", 0), "J2:6966"},
        {jm_passing_remove_beat("J2: 9 6 6", 1), "J2: 9 6 6 6"},
        {jm_passing_set_throw("<(4x,4xp)|(4x,4xp)>", 0, 0, 3, 0, 0), "<(4x,4xp)|(4x,4xp)>"},
        {jm_passing_set_throw("<3p 3|3p 3>", 0, 0, 36, 1, 0), "<3p 3|3p 3>"},
        {jm_passing_set_throw("<3p 3|3p 3>", 0, 0, 4, 2, 0), "<3p 3|3p 3>"},
        {jm_passing_insert_beat("<3p 3|3p 3>", -1), "<3p 3|3p 3>"},
    };
    for (const Case& c : cases) CHECK(c.got == c.want, "%s, not %s", c.got.c_str(), c.want);
    CHECK(jm_passing_value_to("J3:966", 2, 6, 0) == 7, "the nearest value, wrapping among three");
}

int main() {
    testSetThrow();
    testInterleaved();
    testBeats();
    testJugglers();
    testFixes();
    testGoldens();
    printf("passing grid tests: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
