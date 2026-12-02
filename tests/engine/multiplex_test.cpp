// Multiplex in JuggleSaver: it accepts the library's multiplexes that JuggleMaster plays, with the same
// number of objects, and refuses malformed ones; flights of a multiplex keep apart in the air, and
// objects are caught and held where the hand is.
// Object letters, which send a site to JuggleSaver, are told apart from JuggleMaster's throws above 9.
#include "library_json.h"
#include "jugglesaver/jugglesaver.h"
#include "jugglesaver/js_validator.h"
#include "jmlib.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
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

static int juggleSaverObjects(const char* site) {
    int len = 0;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
    if (!ext) return 0;
    PATTERN_INFO info;
    InitPatternInfoEx(&info, NULL, ext, len, &layout);
    free(ext);
    int objects = info.Objects;
    ReleasePatternInfo(&info);
    return objects;
}

// The closest two objects thrown together, by one hand in a multiplex, get in flight over a few periods;
// with anywhere, the closest any two objects get, in the air or in the hands
static float closestInFlight(const char* site, bool anywhere = false) {
    int len = 0;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
    PATTERN_INFO info;
    InitPatternInfoEx(&info, NULL, ext, len, &layout);
    free(ext);
    std::vector<POS> pos(info.Objects);
    std::vector<bool> air(info.Objects);
    float best = 1e9f;
    for (float t = info.MaxWeight; t < info.MaxWeight + 4.0f * info.ThrowLen; t += 0.05f) {
        for (int i = 0; i < info.Objects; i++) {
            GetObjectPosition(&info, i, t, 0.0f, &pos[i]);
            const OBJECT_POSITION* o = &info.pObjectInfo[i];
            const THROW_INFO* th = &info.pThrowInfo[o->ThrowIndex];
            air[i] = th->TimeInAir != 0 && th->TimeInAir != 2 * info.Jugglers &&
                     t - o->TimeOffset > 0.05f && t - o->TimeOffset < th->TimeInAir - info.CarryTime - 0.05f;
        }
        for (int i = 0; i < info.Objects; i++)
            for (int j = i + 1; j < info.Objects; j++) {
                if (!anywhere &&
                    (!air[i] || !air[j] || info.pObjectInfo[i].TimeOffset != info.pObjectInfo[j].TimeOffset))
                    continue;
                float dx = pos[i].x - pos[j].x, dy = pos[i].y - pos[j].y, dz = pos[i].z - pos[j].z;
                best = fminf(best, sqrtf(dx * dx + dy * dy + dz * dz));
            }
    }
    ReleasePatternInfo(&info);
    return best;
}

static int handShift(const PATTERN_INFO* p, int slot) {
    int hands = 2 * p->Jugglers;
    return p->HandShift[((slot % hands) + hands) % hands];
}

// How much farther than its place in the widest multiplex (a ball's width, 0.7, per step out from
// the hand's object) an object gets from the nearest hand as it is caught, or while a multiplex holds it
static float handGap(const char* site) {
    int len = 0;
    PASSING_LAYOUT layout;
    EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
    int widest = 1;
    for (int i = 0; i < len; i++) {
        int members = 1;
        for (int m = ext[i].NextMember; m >= 0; m = ext[m].NextMember) members++;
        if (members > widest) widest = members;
    }
    PATTERN_INFO info;
    InitPatternInfoEx(&info, NULL, ext, len, &layout);
    free(ext);
    int hands = 2 * info.Jugglers;
    std::vector<float> lastRel(info.Objects, -1e9f);
    std::vector<int> lastThrow(info.Objects, -1);
    std::vector<POS> hand(hands);
    float worst = 0.0f;
    // after the start, where objects can begin on a hold before the hand reaches them
    for (float t = 2.0f * info.MaxWeight; t < 2.0f * info.MaxWeight + 4.0f * info.ThrowLen; t += 0.01f) {
        for (int h = 0; h < hands; h++) GetHandPositionEx(&info, h, t, &hand[h]);
        for (int i = 0; i < info.Objects; i++) {
            POS p;
            GetObjectPosition(&info, i, t, 0.0f, &p);
            const OBJECT_POSITION* o = &info.pObjectInfo[i];
            const THROW_INFO* th = &info.pThrowInfo[o->ThrowIndex];
            int from = (int)o->TimeOffset, w = th->TimeInAir;
            float rel = t - from - handShift(&info, from);
            float nearest = 1e9f;
            for (int h = 0; h < hands; h++) {
                float dx = p.x - hand[h].x, dy = p.y - hand[h].y, dz = p.z - hand[h].z;
                nearest = fminf(nearest, sqrtf(dx * dx + dy * dy + dz * dz));
            }
            float caught = w + handShift(&info, from + w) - handShift(&info, from) - info.CarryTime;
            if (w == hands || (w != 0 && lastThrow[i] == o->ThrowIndex && lastRel[i] < caught && rel >= caught))
                worst = fmaxf(worst, nearest);
            lastRel[i] = rel;
            lastThrow[i] = o->ThrowIndex;
        }
    }
    ReleasePatternInfo(&info);
    return worst - 0.7f * (widest / 2);
}

// Sites JuggleSaver reads differently: lower-case throws above 9 ("b", "c", "d" and "r" are its object
// letters) and multiplexes of more than JS_MAX_MULTIPLEX throws
static bool juggleSaverNotation(const std::string& site) {
    int group = 0;
    for (char c : site) {
        if (c >= 'a' && c <= 'z') return false;
        if (c == '[') group = 0;
        else if (c == ']') { if (group > JS_MAX_MULTIPLEX) return false; }
        else group++;
    }
    return true;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <library dir>\n", argv[0]);
        return 2;
    }
    Library lib = readLibrary(argv[1]);
    for (const std::string& e : lib.errors) CHECK(false, "library: %s", e.c_str());
    JMLib* jm = JMLib::alloc_JuggleMaster();
    jm->initialize();
    jm->setWindowSize(480, 400);

    int library = 0;
    for (const LibraryPattern& p : lib.patterns) {
        if (!p.hasJm || p.jm.site.find('[') == std::string::npos) continue;
        const char* line = p.jm.site.c_str();
        std::string site = line;
        if (!juggleSaverNotation(site)) continue;
        bool master = jm->setPattern(line);
        bool saver = JSValidator::validateJSPattern(const_cast<char*>(line));
        CHECK(master == saver, "%s: JuggleMaster %s it, JuggleSaver %s", line, master ? "plays" : "refuses",
              saver ? "plays" : "refuses");
        if (master && saver) {
            CHECK(jm->numBalls() == juggleSaverObjects(line), "%s: %d objects in JuggleMaster, %d in JuggleSaver",
                  line, jm->numBalls(), juggleSaverObjects(line));
            float d = closestInFlight(line);
            CHECK(d > 0.65f, "%s: two objects thrown together come within %.2f", line, d);
            float gap = handGap(line);
            CHECK(gap < 0.3f, "%s: an object is %.2f too far from the hand that has it", line, gap);
        }
        library++;
    }

    // JuggleSaver's own sites: every multiplex plays, and no two objects meet, in the hands either
    int saverLibrary = 0;
    for (const LibraryPattern& p : lib.patterns) {
        if (!p.hasJs) continue;
        std::vector<std::string> sites = {p.js.site};
        for (const auto& s : p.js.sites) sites.push_back(s.second);
        for (const std::string& text : sites) {
            if (text.find('[') == std::string::npos) continue;
            char* site = const_cast<char*>(text.c_str());
            CHECK(JSValidator::validateJSPattern(site), "%s is valid", site);
            float d = closestInFlight(site, true);
            CHECK(d > 0.2f, "%s: two objects come within %.2f", site, d);
            float gap = handGap(site);
            CHECK(gap < 0.15f, "%s: an object is %.2f too far from the hand that has it", site, gap);
            saverLibrary++;
        }
    }

    struct { const char* site; bool letters; } lettered[] = {
        {"[5c4c]24", true}, {"5c", true}, {"(4xc,2c)", true}, {"[9bdfh][11111]", true},
        {"db97", false}, {"bee", false}, {"(4x,2x)", false}, {"<3pc|3pc>", true},
    };
    for (const auto& l : lettered)
        CHECK(JSValidator::hasObjectLetters(l.site) == l.letters, "%s %s object letters", l.site,
              l.letters ? "has" : "has no");

    struct { const char* site; int objects; } valid[] = {
        {"[54]24", 5}, {"([4x4],2)(2,[4x4])", 5}, {"([46],[46])(0,6)(2,2)", 5}, {"([4xc/4c],2c)(2c,[4xc/4c])", 5},
        {"J2:[96]66", 9}, {"<[3p/3] 3 3|3p 3 3>", 7}, {"<[3pc/3c] 3c 3c|3pc 3c 3c>", 7}, {"[3p/3] 3", 9},
        {"[5c@(0,0)>(1,0)4c]24", 5}, {"[32]3", 4}, {"<[3p/2] 3|[3p/2] 3>", 8}, {"<[3p/3] [3p/3]|3p 3p>", 9},
        // with hands given, and sync: a pass and a self caught together land in the hand
        {"<R[4pb/3b] 3b|3b 3pb>", 8}, {"<([4b/4pb],2b)|([4b/4pb],2b)>", 10}, {"<(2b,[4b/4pb])|(2b,[4b/4pb])>", 10},
        {"<[4pb/6b] 2b|[4pb/6b] 2b>", 12},
        {"<L[3pb/6b] 3b|L[3pb/6b] 3b>", 12}, {"<R[4pb/2b] 2b [4pb/6b] 2b|R[4pb/2b] 2b [4pb/6b] 2b>", 10},
    };
    for (const auto& v : valid) {
        CHECK(JSValidator::validateJSPattern(const_cast<char*>(v.site)), "%s is valid", v.site);
        CHECK(juggleSaverObjects(v.site) == v.objects, "%s: %d objects, expected %d", v.site,
              juggleSaverObjects(v.site), v.objects);
        float d = closestInFlight(v.site);
        CHECK(d > 0.65f, "%s: two objects thrown together come within %.2f", v.site, d);
        float gap = handGap(v.site);
        CHECK(gap < 0.3f, "%s: an object is %.2f too far from the hand that has it", v.site, gap);
    }
    const char* invalid[] = {"[40]", "[]", "[5", "[3333333]", "[54]2", "<[3p/3] 3|3p 3>", "<[3p/0] 3|3p 3>",
                             "<[3p3] 3|3p 3>", "([4x4],2)", "([44x/],2)(2,[44x])", "J2:[97]66"};
    for (const char* s : invalid)
        CHECK(!JSValidator::validateJSPattern(const_cast<char*>(s)), "%s is not valid", s);

    printf("multiplex tests: %d JuggleMaster and %d JuggleSaver library patterns, %d failure(s)\n", library,
           saverLibrary, failures);
    return failures ? 1 : 0;
}
