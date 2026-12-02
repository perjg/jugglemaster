// No two passing patterns in moresites.txt may be the same pattern, whatever the start beat, time
// unit, juggler numbering, left/right mirroring or notation. The "Notations" section is exempt: it
// shows the same patterns written in different notations on purpose.
#include "diagram.h"

#include <algorithm>
#include <map>
#include <math.h>
#include <numeric>
#include <stdio.h>
#include <string.h>
#include <string>
#include <tuple>
#include <vector>

static const char* kExempt = "Notations";

// juggler, hand, time, beats in the air, to juggler, to hand
using Event = std::tuple<int, int, long, long, int, int>;

struct Entry {
    std::string section, name, site;
};

static std::vector<Entry> readPassing(const char* path) {
    std::vector<Entry> out;
    FILE* f = fopen(path, "r");
    if (!f) { perror(path); exit(2); }
    char line[4096];
    std::string section;
    while (fgets(line, sizeof line, f)) {
        // an entry may be indented and go on over several lines, up to its ';'
        size_t indent = strspn(line, " \t");
        memmove(line, line + indent, strlen(line + indent) + 1);
        while (line[0] == '"' && strchr(line, ';') == NULL && strlen(line) + 1024 < sizeof line) {
            size_t n = strcspn(line, "\r\n");
            line[n] = ' ';
            if (!fgets(line + n + 1, (int) (sizeof line - n - 1), f)) break;
        }
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '$') {
            const char* s = line + 1;
            while (*s == ' ') s++;
            if (*s && *s != '-' && *s != '(') section = s;
            continue;
        }
        if (line[0] != '"') continue;
        char* close = strchr(line + 1, '"');
        char* end = close ? strrchr(close, ';') : NULL;
        if (!end) continue;
        *end = '\0';
        char* site = close + 1;
        while (*site == ' ') site++;
        out.push_back({section, std::string(line + 1, close), site});
    }
    fclose(f);
    return out;
}

// Times as fractions with a small denominator, e.g. 3.67 beats of a Prechac site is 11/3
static void fraction(float x, long* num, long* den) {
    for (long d = 1; d <= 12; d++) {
        float n = roundf(x * d);
        if (fabsf(x * d - n) < 0.03f * d) { *num = (long)n; *den = d; return; }
    }
    *num = lroundf(x * 840); *den = 840;
}

static std::vector<int> canonicalKey(const Diagram& d) {
    struct Raw { int j, h; long tn, td, vn, vd; int tj, th; };
    std::vector<Raw> raw;
    long pn, pd;
    fraction(d.period, &pn, &pd);
    long m = pd;
    for (const DiagramThrow& t : d.throws) {
        Raw r{t.juggler, t.hand, 0, 1, 0, 1, t.toJuggler, t.toHand};
        fraction(t.time, &r.tn, &r.td);
        fraction(t.catchTime - t.time, &r.vn, &r.vd);
        if (r.vn == 0) continue;
        m = std::lcm(m, std::lcm(r.td, r.vd));
        raw.push_back(r);
    }
    long P = pn * (m / pd);
    std::vector<Event> ev;
    long g = P;
    for (const Raw& r : raw) {
        long t = r.tn * (m / r.td), v = r.vn * (m / r.vd);
        g = std::gcd(g, std::gcd(t, v));
        ev.emplace_back(r.j, r.h, t, v, r.tj, r.th);
    }
    if (g == 0) g = 1;
    P /= g;
    for (Event& e : ev) {
        std::get<2>(e) = ((std::get<2>(e) / g) % P + P) % P;
        std::get<3>(e) /= g;
    }
    // identical events stay: two equal throws of a multiplex are two throws
    std::sort(ev.begin(), ev.end());

    // The shortest period the throws repeat with
    for (long p = 1; p < P; p++) {
        if (P % p) continue;
        std::vector<Event> shifted = ev;
        for (Event& e : shifted) std::get<2>(e) = (std::get<2>(e) + p) % P;
        std::sort(shifted.begin(), shifted.end());
        if (shifted != ev) continue;
        std::vector<Event> reduced;
        for (const Event& e : ev)
            if (std::get<2>(e) < p) reduced.push_back(e);
        ev = reduced;
        P = p;
        break;
    }

    int J = d.jugglers;
    std::vector<std::vector<int>> perms;
    if (J <= 5) {
        std::vector<int> p(J);
        std::iota(p.begin(), p.end(), 0);
        do perms.push_back(p); while (std::next_permutation(p.begin(), p.end()));
    } else {
        for (int r = 0; r < J; r++)
            for (int step : {1, J - 1}) {
                std::vector<int> p(J);
                for (int i = 0; i < J; i++) p[i] = (i * step + r) % J;
                perms.push_back(p);
            }
    }
    std::vector<Event> best;
    for (const std::vector<int>& perm : perms)
        for (int mirror = 0; mirror < 2; mirror++)
            for (long s = 0; s < P; s++) {
                std::vector<Event> k;
                for (const Event& e : ev) {
                    auto [j, h, t, v, tj, th] = e;
                    k.emplace_back(perm[j], h ^ mirror, ((t - s) % P + P) % P, v, perm[tj], th ^ mirror);
                }
                std::sort(k.begin(), k.end());
                if (best.empty() || k < best) best = k;
            }
    std::vector<int> key = {J, (int)P};
    for (const Event& e : best) {
        auto [j, h, t, v, tj, th] = e;
        key.insert(key.end(), {j, h, (int)t, (int)v, tj, th});
    }
    return key;
}

int main(int argc, char** argv) {
    if (argc != 2) { fprintf(stderr, "usage: library_test <moresites.txt>\n"); return 2; }
    std::map<std::vector<int>, std::vector<std::string>> byKey;
    int checked = 0, failures = 0;
    for (const Entry& e : readPassing(argv[1])) {
        Diagram d;
        if (!BuildJSDiagram(e.site.c_str(), &d) || d.jugglers < 2) continue;
        if (e.section == kExempt) continue;
        byKey[canonicalKey(d)].push_back(e.name + " (" + e.section + ")");
        checked++;
    }
    for (const auto& k : byKey) {
        if (k.second.size() < 2) continue;
        printf("FAIL the same pattern:");
        for (const std::string& n : k.second) printf(" \"%s\"", n.c_str());
        printf("\n");
        failures++;
    }
    printf("library tests: %d passing patterns, %d duplicate(s)\n", checked, failures);
    return failures == 0 ? 0 : 1;
}
