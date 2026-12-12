// What touches what in the JuggleSaver library patterns: objects going into a juggler or into each other, and
// arms going through the body. A report, not a test: see usage() for the ways to run it.
#include "jugglesaver.h"
#include "render_common.h"
#include "juggler_shape.h"
#include "library_json.h"

#include <algorithm>
#include <ctype.h>
#include <iostream>
#include <map>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

static void usage(const char* self) {
    printf("usage: %s <library dir> [options]\n"
           "  (none)              report every JuggleSaver library pattern, worst first, and save the flagged ones\n"
           "  --pattern <id|site> report on one library pattern (each of its parts) or site, every collision\n"
           "  --flagged           report on the patterns the last report flagged, from the library as it is now\n"
           "  -i                  interactive: list, look at and open the flagged patterns, and check them again\n"
           "  --top <n>           how many patterns the report lists (30)\n"
           "  --min <depth>       the least depth that counts as a collision (0.05; a ball's radius is 0.34)\n"
           "  --kind <kind>       count only this kind (and rank by it)\n"
           "  --object <type>     ball, club, ring or fish: the objects a site gives no letter (else the\n"
           "                      pattern's object, or ball)\n"
           "  --save <file>       where the report keeps the flagged patterns (build/collisions.txt)\n"
           "  --url <url>         the web app that -i opens patterns in (http://localhost:5173/)\n",
           self);
}

enum Kind { BODY, ARM, LEG, OTHER, AIR, AIR_HELD, HELD, MULTIPLEX, ARM_BODY, KINDS };
static const char* kindName[KINDS] = {"body", "arm", "leg", "other", "air", "air-held", "held", "multiplex", "arm-body"};
static const char* kindWhat[KINDS] = {
    "an object goes into its juggler's torso, head or shoulders",
    "an object goes into its juggler's arm (not by the hand that throws or catches it)",
    "an object goes into its juggler's leg",
    "an object goes into another juggler",
    "two objects in the air go into each other",
    "an object in the air goes into one held in another hand",
    "objects held in different hands go into each other",
    "objects thrown together from one hand (a multiplex) go into each other",
    "an arm goes through its juggler's body",
};

struct Options {
    int top = 30;
    float min = 0.05f;
    int kind = -1;
    int object = OBJECT_DEFAULT;
    std::string save = "build/collisions.txt", url = "http://localhost:5173/";
};

// One site to check: a library pattern, a part of a routine, or a site of its own for one object
struct Case {
    std::string id, name, label, site, category;
    int object = OBJECT_DEFAULT;  // for the objects the site gives no letter
    std::string title() const { return name + (label.empty() ? "" : " [" + label + "]"); }
};

// A run of steps in which one thing goes into another
struct Event {
    int kind;
    std::string what;
    float start, end, depth, at;
    int last;
};

struct Result {
    Case c;
    bool parsed = false;
    float cycle = 0;  // slots, from start
    float start = 0;
    std::vector<Event> events;
    float worst[KINDS] = {0};
    int count[KINDS] = {0};
    float depth(int kind) const {
        if (kind >= 0) return worst[kind];
        float d = 0;
        for (int k = 0; k < KINDS; k++) d = (std::max)(d, worst[k]);
        return d;
    }
};

static int objectType(const std::string& name) {
    return name == "ball" ? OBJECT_BALL : name == "club" ? OBJECT_CLUB : name == "ring" ? OBJECT_RING
         : name == "fish" ? OBJECT_FISH : OBJECT_DEFAULT;
}
static const char* objectName(int type) {
    return type == OBJECT_CLUB ? "club" : type == OBJECT_RING ? "ring" : type == OBJECT_FISH ? "fish" : "ball";
}

static std::string jugglerName(int j) { return std::string(1, (char)('A' + j)); }
// Side 1 is the juggler's left, on +x (LegPoints)
static const char* sideName(int side) { return side ? "left" : "right"; }

// The cases of a library pattern: its site (a routine's parts each on their own) and its sites for one object
static std::vector<Case> casesOf(const LibraryPattern& lp, int object) {
    std::vector<Case> out;
    if (!lp.hasJs) return out;
    auto add = [&](const std::string& site, const std::string& label, int type) {
        std::string rest = site;
        int part = 0;
        bool routine = site.find(" > ") != std::string::npos;
        while (!rest.empty()) {
            size_t next = rest.find(" > ");
            std::string one = rest.substr(0, next);
            rest = next == std::string::npos ? "" : rest.substr(next + 3);
            size_t times = one.rfind(" x");
            if (times != std::string::npos && one.find_first_not_of("0123456789", times + 2) == std::string::npos)
                one.resize(times);
            part++;
            Case c;
            c.id = lp.id;
            c.name = lp.name;
            c.category = lp.categories.empty() ? "" : lp.categories[0];
            c.site = one;
            c.object = type;
            std::string l = label;
            if (routine) l += (l.empty() ? "" : ", ") + std::string("part ") + std::to_string(part);
            c.label = l;
            out.push_back(c);
        }
    };
    int type = object != OBJECT_DEFAULT ? object : objectType(lp.js.object);
    add(lp.js.site, "", type == OBJECT_DEFAULT ? OBJECT_BALL : type);
    for (const auto& s : lp.js.sites) add(s.second, s.first + " site", objectType(s.first));
    return out;
}

struct Checker {
    const Options& opt;
    Result r;
    std::map<std::string, size_t> open;  // what -> its event in r.events while it goes on
    int step = 0;

    void hit(int kind, const std::string& what, float depth, float t) {
        if (depth < opt.min || (opt.kind >= 0 && kind != opt.kind)) return;
        std::string key = std::string(kindName[kind]) + " " + what;
        auto it = open.find(key);
        if (it != open.end() && r.events[it->second].last >= step - 1) {
            Event& e = r.events[it->second];
            e.end = t;
            e.last = step;
            if (depth > e.depth) e.depth = depth, e.at = t;
            return;
        }
        open[key] = r.events.size();
        r.events.push_back({kind, what, t, t, depth, t, step});
    }

    void run() {
        const int Steps = 40;
        int len = 0;
        PASSING_LAYOUT layout;
        EXT_SITE_INFO* ext = ParsePatternEx(r.c.site.c_str(), &len, &layout);
        if (ext == NULL) return;
        for (int i = 0; i < len; i++)
            if (ext[i].ObjectType == OBJECT_DEFAULT) ext[i].ObjectType = r.c.object;
        PATTERN_INFO p;
        srand(1);
        InitPatternInfoEx(&p, NULL, ext, len, &layout);
        free(ext);
        r.parsed = true;

        const int J = p.Jugglers, N = p.Objects;
        std::vector<int> shape(N), holder(N, -1), owner(N, -1), thrownBy(N, -1);
        std::vector<float> thrownAt(N, -1e9f);
        for (int o = 0; o < N; o++) shape[o] = ObjectShape(p.pObjectInfo[o].ObjectType);
        std::vector<std::vector<Ball>> balls(N, std::vector<Ball>(OBJECT_BALLS));
        std::vector<int> count(N);
        std::vector<POS> grip(N), centre(N);
        std::vector<float> reach(N);
        for (int o = 0; o < N; o++) reach[o] = ObjectReach(p.pObjectInfo[o].ObjectType, p.pObjectInfo[o].Look);

        // from long enough before to know who threw what is in the air at the start
        r.start = PatternStartTime(&p);
        r.cycle = (float)p.ThrowLen;
        const int warm = (p.MaxWeight + 2) * Steps, steps = p.ThrowLen * Steps;
        for (int s = -warm; s < steps; s++) {
            step = s;
            float t = r.start + (float)s / Steps;
            bool record = s >= 0;
            POS handW[2 * JS_MAX_JUGGLERS], hand[JS_MAX_JUGGLERS][2], el[JS_MAX_JUGGLERS][2], legs[JS_MAX_JUGGLERS][2][LEG_POINTS];
            for (int j = 0; j < J; j++)
                for (int side = 0; side < 2; side++) {
                    int h = JugglerHand(&p, j, side);
                    GetHandPositionEx(&p, h, t, &handW[2 * j + side]);
                    WorldToJuggler(&p, j, &handW[2 * j + side], &hand[j][side]);
                    el[j][side] = elbow(hand[j][side], side);
                    float stepAt[3];
                    FootStep(&p, j, side, stepAt);
                    LegPoints(0.0f, HIP_Y, -ShoulderPos[2], side, stepAt, legs[j][side]);
                }

            // which hand holds each object (its grip is at the hand), and who threw the ones in the air
            for (int o = 0; o < N; o++) {
                GetObjectPosition(&p, o, t, 0.0f, &grip[o]);
                int held = -1;
                for (int h = 0; h < 2 * J; h++)
                    if (distance(grip[o], handW[h]) < 0.05f) held = h;
                if (held < 0 && holder[o] >= 0) thrownBy[o] = holder[o], thrownAt[o] = t;
                holder[o] = held;
                if (held >= 0) owner[o] = held / 2;
                count[o] = objectBalls(&p, o, t, shape[o], balls[o].data());
                GetObjectPosition(&p, o, t, shape[o] == SHAPE_BALL ? 0.0f : 1.0f, &centre[o]);
            }
            if (!record) continue;

            for (int j = 0; j < J; j++) {
                // the arms through the body: the upper arm from halfway, out of the shoulder inside the torso
                for (int side = 0; side < 2; side++) {
                    POS sh = shoulder(side), e = el[j][side], mid = sh;
                    mid.x += 0.5f * (e.x - sh.x);
                    mid.y += 0.5f * (e.y - sh.y);
                    mid.z += 0.5f * (e.z - sh.z);
                    float worst = 0;
                    const char* part = "";
                    for (int k = 0; k <= 16; k++) {
                        float u = k / 16.0f;
                        POS a = mid, b = e;
                        a.x += u * (e.x - mid.x); a.y += u * (e.y - mid.y); a.z += u * (e.z - mid.z);
                        b.x += u * (hand[j][side].x - e.x); b.y += u * (hand[j][side].y - e.y); b.z += u * (hand[j][side].z - e.z);
                        float upper = LIMB_RADIUS - outsideBody(a, false);
                        float fore = LIMB_RADIUS + u * (HAND_RADIUS - LIMB_RADIUS) - outsideBody(b);
                        if (upper > worst) worst = upper, part = "upper arm";
                        if (fore > worst) worst = fore, part = "forearm";
                    }
                    if (worst >= opt.min) hit(ARM_BODY, jugglerName(j) + "'s " + sideName(side) + " " + part, worst, t);
                }

                for (int o = 0; o < N; o++) {
                    // in the juggler's frame
                    bool own = owner[o] == j;
                    float body[3] = {0, 0, 0}, arm[2][2] = {{0, 0}, {0, 0}}, leg[2] = {0, 0};
                    for (int b = 0; b < count[o]; b++) {
                        POS c;
                        WorldToJuggler(&p, j, &balls[o][b].c, &c);
                        float br = balls[o][b].r;
                        body[0] = (std::max)(body[0], -(outsideTorso(c) - br));
                        body[1] = (std::max)(body[1], -(outsideHead(c) - br));
                        body[2] = (std::max)(body[2], -(outsideShoulders(c) - br));
                        for (int side = 0; side < 2; side++) {
                            // by a hand, an object is being thrown or caught past its forearm
                            if (distance(c, hand[j][side]) < 0.6f + br) continue;
                            POS sh = shoulder(side);
                            arm[side][0] = (std::max)(arm[side][0], -outsideLimb(c, sh, el[j][side], LIMB_RADIUS + br, LIMB_RADIUS + br));
                            arm[side][1] = (std::max)(arm[side][1], -outsideLimb(c, el[j][side], hand[j][side], LIMB_RADIUS + br, HAND_RADIUS + br));
                        }
                        for (int side = 0; side < 2; side++)
                            for (int k = 0; k < 2; k++)
                                leg[side] = (std::max)(leg[side], -outsideLimb(c, legs[j][side][k], legs[j][side][k + 1],
                                                                             LegRadius[k] + br, LegRadius[k + 1] + br));
                    }
                    static const char* bodyPart[3] = {"torso", "head", "shoulders"};
                    if ((std::max)({body[0], body[1], body[2], arm[0][0], arm[0][1], arm[1][0], arm[1][1], leg[0], leg[1]}) < opt.min)
                        continue;
                    std::string who = jugglerName(j) + "'s ";
                    std::string obj = "object " + std::to_string(o + 1) + " (" + objectName(p.pObjectInfo[o].ObjectType) + ")";
                    for (int k = 0; k < 3; k++)
                        if (body[k] >= opt.min) hit(own ? BODY : OTHER, obj + " / " + who + bodyPart[k], body[k], t);
                    for (int side = 0; side < 2; side++) {
                        if (arm[side][0] >= opt.min)
                            hit(own ? ARM : OTHER, obj + " / " + who + sideName(side) + " upper arm", arm[side][0], t);
                        if (arm[side][1] >= opt.min)
                            hit(own ? ARM : OTHER, obj + " / " + who + sideName(side) + " forearm", arm[side][1], t);
                        if (leg[side] >= opt.min) hit(own ? LEG : OTHER, obj + " / " + who + sideName(side) + " leg", leg[side], t);
                    }
                }
            }

            for (int a = 0; a < N; a++)
                for (int b = a + 1; b < N; b++) {
                    if (distance(centre[a], centre[b]) > reach[a] + reach[b] + 0.1f) continue;
                    if (holder[a] >= 0 && holder[a] == holder[b]) continue;
                    // caught together, or one caught by the hand that holds the other
                    bool nearHand = false;
                    for (int h = 0; h < 2 * J; h++) {
                        bool na = holder[a] == h || distance(grip[a], handW[h]) < 0.6f;
                        bool nb = holder[b] == h || distance(grip[b], handW[h]) < 0.6f;
                        if (na && nb) nearHand = true;
                    }
                    if (nearHand) continue;
                    float worst = 0;
                    for (int i = 0; i < count[a]; i++)
                        for (int k = 0; k < count[b]; k++)
                            worst = (std::max)(worst, balls[a][i].r + balls[b][k].r - distance(balls[a][i].c, balls[b][k].c));
                    int kind = holder[a] >= 0 && holder[b] >= 0 ? HELD
                             : holder[a] >= 0 || holder[b] >= 0 ? AIR_HELD
                             : thrownBy[a] == thrownBy[b] && fabsf(thrownAt[a] - thrownAt[b]) < 0.1f ? MULTIPLEX
                             : AIR;
                    if (worst >= opt.min) hit(kind, "objects " + std::to_string(a + 1) + " and " + std::to_string(b + 1), worst, t);
                }
        }
        ReleasePatternInfo(&p);
        for (const Event& e : r.events) {
            r.worst[e.kind] = (std::max)(r.worst[e.kind], e.depth);
            r.count[e.kind]++;
        }
    }
};

static Result check(const Case& c, const Options& opt) {
    Checker k{opt};
    k.r.c = c;
    k.run();
    return k.r;
}

static std::string kinds(const Result& r) {
    std::string out;
    char buf[64];
    for (int k = 0; k < KINDS; k++) {
        if (!r.count[k]) continue;
        snprintf(buf, sizeof buf, "%s%s %.2f x%d", out.empty() ? "" : ", ", kindName[k], r.worst[k], r.count[k]);
        out += buf;
    }
    return out;
}

static void detail(const Result& r) {
    printf("%s (%s)\n  %s\n", r.c.title().c_str(), r.c.id.c_str(), r.c.site.c_str());
    if (!r.parsed) {
        printf("  does not parse\n");
        return;
    }
    if (r.events.empty()) {
        printf("  no collisions\n");
        return;
    }
    printf("  objects without a letter (if any): %s; times in beats from the start of a %.0f-beat cycle\n",
           objectName(r.c.object), r.cycle);
    std::vector<Event> events = r.events;
    std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) { return a.depth > b.depth; });
    for (const Event& e : events)
        printf("  %-9s %.2f  %6.2f-%-6.2f  %s\n", kindName[e.kind], e.depth, e.start - r.start, e.end - r.start,
               e.what.c_str());
}

static std::string encode(const std::string& s) {
    std::string out;
    char buf[4];
    for (unsigned char ch : s) {
        if (isalnum(ch) || ch == '-' || ch == '_' || ch == '.') out += (char)ch;
        else snprintf(buf, sizeof buf, "%%%02X", ch), out += buf;
    }
    return out;
}

static std::string link(const Case& c, const Options& opt) {
    std::string url = opt.url + "?pattern=" + encode(c.site) + "&name=" + encode(c.name) + "&engine=js";
    if (!c.category.empty()) url += "&lib=1&cat=" + encode(c.category);
    // what the check took the objects without a letter to be, where the app would mix them
    bool lettered = false;
    for (size_t i = 1; i < c.site.size(); i++)
        lettered |= (c.site[i] == 'b' || c.site[i] == 'c' || c.site[i] == 'r') && !isalpha((unsigned char)c.site[i - 1]);
    if (!lettered) url += std::string("&object=") + objectName(c.object);
    return url;
}

static std::vector<Case> libraryCases(const Library& lib, const Options& opt) {
    std::vector<Case> out;
    for (const LibraryPattern& lp : lib.patterns)
        for (const Case& c : casesOf(lp, opt.object)) out.push_back(c);
    return out;
}

static std::vector<Result> checkAll(const std::vector<Case>& cases, const Options& opt) {
    std::vector<Result> out;
    for (const Case& c : cases) {
        Result r = check(c, opt);
        if (!r.events.empty() || !r.parsed) out.push_back(r);
    }
    std::stable_sort(out.begin(), out.end(), [&](const Result& a, const Result& b) { return a.depth(opt.kind) > b.depth(opt.kind); });
    return out;
}

static void list(const std::vector<Result>& flagged, const Options& opt, int top) {
    int n = 0;
    for (const Result& r : flagged) {
        if (n++ >= top) break;
        printf("%3d  %.2f  %-50s %s\n", n, r.depth(opt.kind), r.c.title().c_str(), r.parsed ? kinds(r).c_str() : "does not parse");
    }
}

static void report(const std::vector<Result>& flagged, size_t total, const Options& opt) {
    int patterns[KINDS] = {0}, events[KINDS] = {0};
    for (const Result& r : flagged)
        for (int k = 0; k < KINDS; k++) patterns[k] += r.count[k] > 0, events[k] += r.count[k];
    printf("Collisions deeper than %.2f in %zu of %zu JuggleSaver library sites:\n", opt.min, flagged.size(), total);
    for (int k = 0; k < KINDS; k++)
        if (opt.kind < 0 || opt.kind == k)
            printf("  %-9s %4d sites %5d times  %s\n", kindName[k], patterns[k], events[k], kindWhat[k]);
    printf("\nThe worst (depth, site, then each kind's worst depth and how many times):\n");
    list(flagged, opt, opt.top);
}

static void save(const std::vector<Result>& flagged, const Options& opt) {
    FILE* f = fopen(opt.save.c_str(), "w");
    if (!f) return;
    for (const Result& r : flagged) fprintf(f, "%s\t%s\n", r.c.id.c_str(), r.c.label.c_str());
    fclose(f);
}

// The cases the last report flagged, as the library has them now
static std::vector<Case> flaggedCases(const Library& lib, const Options& opt) {
    std::vector<Case> out;
    FILE* f = fopen(opt.save.c_str(), "r");
    if (!f) {
        printf("no %s: run the report first\n", opt.save.c_str());
        return out;
    }
    std::vector<Case> all = libraryCases(lib, opt);
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        std::string s = line;
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        size_t tab = s.find('\t');
        std::string id = s.substr(0, tab), label = tab == std::string::npos ? "" : s.substr(tab + 1);
        bool found = false;
        for (const Case& c : all)
            if (c.id == id && c.label == label) out.push_back(c), found = true;
        if (!found) printf("%s %s is no longer in the library\n", id.c_str(), label.c_str());
    }
    fclose(f);
    return out;
}

static std::vector<Case> named(const Library& lib, const std::string& what, const Options& opt) {
    std::vector<Case> out;
    for (const LibraryPattern& lp : lib.patterns)
        if (lp.id == what)
            for (const Case& c : casesOf(lp, opt.object)) out.push_back(c);
    if (out.empty()) {
        printf("%s is not a library pattern's id: checked as a site\n", what.c_str());
        Case c;
        c.name = c.site = what;
        c.object = opt.object == OBJECT_DEFAULT ? OBJECT_BALL : opt.object;
        out.push_back(c);
    }
    return out;
}

static void interactive(const std::string& dir, Options opt) {
    Library lib = readLibrary(dir);
    printf("Checking the patterns the last report flagged (%s)...\n", opt.save.c_str());
    std::vector<Result> flagged = checkAll(flaggedCases(lib, opt), opt);
    auto help = [] {
        printf("  l [n]       list the flagged patterns, worst first (n of them)\n"
               "  <n>         every collision in pattern n\n"
               "  o <n>       open pattern n in the web app\n"
               "  p <id|site> check a library pattern or a site\n"
               "  k [kind]    count only one kind (none: all): ");
        for (int k = 0; k < KINDS; k++) printf("%s%s", k ? ", " : "", kindName[k]);
        printf("\n  r           read the library again and check the flagged patterns again\n"
               "  a           read the library again and check every pattern (and save what it flags)\n"
               "  q           quit\n");
    };
    help();
    list(flagged, opt, opt.top);
    std::string line;
    while (printf("> "), fflush(stdout), std::getline(std::cin, line)) {
        std::string cmd = line.substr(0, line.find(' ')), arg = line.find(' ') == std::string::npos ? "" : line.substr(line.find(' ') + 1);
        if (cmd.empty()) continue;
        if (cmd == "q") break;
        if (cmd == "l") list(flagged, opt, arg.empty() ? (int)flagged.size() : atoi(arg.c_str()));
        else if (isdigit((unsigned char)cmd[0]) || cmd == "o") {
            int n = atoi(cmd == "o" ? arg.c_str() : cmd.c_str());
            if (n < 1 || n > (int)flagged.size()) {
                printf("no pattern %d\n", n);
                continue;
            }
            const Result& r = flagged[n - 1];
            if (cmd == "o") {
                std::string url = link(r.c, opt);
                printf("%s\n", url.c_str());
                system(("open '" + url + "'").c_str());
            } else detail(r);
        } else if (cmd == "p") {
            for (const Case& c : named(lib, arg, opt)) detail(check(c, opt));
        } else if (cmd == "k") {
            opt.kind = -1;
            for (int k = 0; k < KINDS; k++)
                if (arg == kindName[k]) opt.kind = k;
            flagged = checkAll(flaggedCases(lib, opt), opt);
            list(flagged, opt, opt.top);
        } else if (cmd == "r" || cmd == "a") {
            lib = readLibrary(dir);
            for (const std::string& e : lib.errors) printf("library: %s\n", e.c_str());
            if (cmd == "a") {
                std::vector<Case> all = libraryCases(lib, opt);
                flagged = checkAll(all, opt);
                save(flagged, opt);
                report(flagged, all.size(), opt);
            } else {
                flagged = checkAll(flaggedCases(lib, opt), opt);
                list(flagged, opt, opt.top);
            }
        } else help();
    }
}

int main(int argc, char** argv) {
    if (argc < 2) {
        usage(argv[0]);
        return 2;
    }
    std::string dir = argv[1], pattern;
    Options opt;
    bool flaggedOnly = false, inter = false;
    for (int i = 2; i < argc; i++) {
        std::string a = argv[i];
        bool more = i + 1 < argc;
        if (a == "--help" || a == "-h") {
            usage(argv[0]);
            return 0;
        } else if (a == "--pattern" && more) pattern = argv[++i];
        else if (a == "--flagged") flaggedOnly = true;
        else if (a == "-i") inter = true;
        else if (a == "--top" && more) opt.top = atoi(argv[++i]);
        else if (a == "--min" && more) opt.min = (float)atof(argv[++i]);
        else if (a == "--save" && more) opt.save = argv[++i];
        else if (a == "--url" && more) opt.url = argv[++i];
        else if (a == "--object" && more) opt.object = objectType(argv[++i]);
        else if (a == "--kind" && more) {
            std::string k = argv[++i];
            for (int n = 0; n < KINDS; n++)
                if (k == kindName[n]) opt.kind = n;
            if (opt.kind < 0) {
                usage(argv[0]);
                return 2;
            }
        } else {
            usage(argv[0]);
            return 2;
        }
    }
    if (inter) {
        interactive(dir, opt);
        return 0;
    }
    Library lib = readLibrary(dir);
    for (const std::string& e : lib.errors) printf("library: %s\n", e.c_str());
    if (!pattern.empty()) {
        for (const Case& c : named(lib, pattern, opt)) detail(check(c, opt));
        return 0;
    }
    if (flaggedOnly) {
        std::vector<Result> flagged = checkAll(flaggedCases(lib, opt), opt);
        for (const Result& r : flagged) detail(r);
        printf("%zu flagged patterns still collide\n", flagged.size());
        return 0;
    }
    std::vector<Case> all = libraryCases(lib, opt);
    std::vector<Result> flagged = checkAll(all, opt);
    report(flagged, all.size(), opt);
    save(flagged, opt);
    printf("\nThe flagged patterns are in %s: --flagged checks them again, -i looks at them one by one\n", opt.save.c_str());
    return 0;
}
