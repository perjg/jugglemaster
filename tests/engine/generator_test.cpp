// The siteswap generator (generator.h, jm_generate): its counts against the counting formulas, and its lists
// against every site of the same size tried through the engines' validators. Uses the apps' C API (jm_capi).
#include "jm_capi.h"
#include "generator.h"

#include <functional>
#include <set>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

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

static std::string key(const std::string& site) { return jm_get_pattern_key(site.c_str()); }

struct Listed {
    std::vector<std::string> sites;
    bool more = false;
};

static Listed generate(int kind, int objects, int maxPeriod, int maxThrow, int multiplex, int bounce, int flags,
                       int limit = 100000) {
    Listed listed;
    std::string json = jm_generate(kind, objects, maxPeriod, maxThrow, multiplex, bounce, flags, limit);
    const char* tag = "\"site\":\"";
    for (size_t at = json.find(tag); at != std::string::npos; at = json.find(tag, at)) {
        at += strlen(tag);
        listed.sites.push_back(json.substr(at, json.find('"', at) - at));
    }
    listed.more = json.find("\"more\":1") != std::string::npos;
    return listed;
}

static int count(const GenOptions& options) {
    int n = 0;
    Generate(options, [&](const GenPattern&) {
        n++;
        return true;
    });
    return n;
}

static int power(int b, int e) {
    int r = 1;
    while (e-- > 0) r *= b;
    return r;
}

// Buhler et al.: (b+1)^n - b^n juggling sequences of n throws for b objects, each rotation counted
static void testCounts() {
    const int cases[][2] = {{3, 3}, {4, 3}, {2, 4}, {3, 4}};
    for (const auto& c : cases) {
        GenOptions options;
        options.objects = c[0];
        options.maxPeriod = c[1];
        options.maxThrow = c[0] * c[1];
        options.flags = 0;
        options.sequences = true;
        int expected = power(c[0] + 1, c[1]) - power(c[0], c[1]);
        CHECK(count(options) == expected, "%d objects, %d throws: %d sequences, expected %d", c[0], c[1],
              count(options), expected);
    }
    // Juggling Lab's count of the prime patterns for 5 objects up to 7
    GenOptions prime;
    prime.objects = 5;
    prime.maxPeriod = GEN_MAX_PERIOD;
    prime.maxThrow = 7;
    prime.flags = GEN_PRIME;
    CHECK(count(prime) == 337, "%d prime patterns for 5 objects up to 7, expected 337", count(prime));
}

// The keys of every site of up to maxPeriod beats, a beat one of the tokens, that juggles the objects
static std::set<std::string> everySite(const std::vector<std::string>& tokens, int maxPeriod, int objects,
                                       const std::function<std::string(const std::vector<std::string>&)>& site,
                                       bool passing = false) {
    std::set<std::string> keys;
    for (int n = 1; n <= maxPeriod; n++) {
        std::vector<int> at(n, 0);
        for (;;) {
            std::vector<std::string> beats;
            for (int i : at) beats.push_back(tokens[i]);
            std::string s = site(beats);
            if ((!passing || s.find('p') != std::string::npos) && jm_is_valid_pattern(s.c_str()) &&
                jm_get_object_count(s.c_str()) == objects)
                keys.insert(key(s));
            int i = 0;
            while (i < n && ++at[i] == (int)tokens.size()) at[i++] = 0;
            if (i == n) break;
        }
    }
    return keys;
}

static std::string digit(int v) { return std::string(1, (char)(v < 10 ? '0' + v : 'A' + v - 10)); }

static void compare(const char* name, const Listed& listed, const std::set<std::string>& expected) {
    std::set<std::string> keys;
    for (const std::string& site : listed.sites) {
        std::string k = key(site);
        CHECK(!k.empty(), "%s: %s is not valid", name, site.c_str());
        CHECK(keys.insert(k).second, "%s: %s is listed twice", name, site.c_str());
    }
    CHECK(!listed.more, "%s: the list stops short", name);
    for (const std::string& k : expected) CHECK(keys.count(k), "%s: a pattern with key %s is missing", name, k.c_str());
    for (const std::string& site : listed.sites)
        CHECK(expected.count(key(site)), "%s: %s should not be listed", name, site.c_str());
    printf("%s: %zu patterns\n", name, listed.sites.size());
}

static void testAgainstEverySite() {
    std::vector<std::string> hands;
    for (int v = 0; v <= 5; v++) hands.push_back(digit(v));
    auto async = [](const std::vector<std::string>& beats) {
        std::string s;
        for (const std::string& b : beats) s += b;
        return s;
    };
    compare("async 3 objects", generate(GEN_ASYNC, 3, 4, 5, 1, 0, 0), everySite(hands, 4, 3, async));

    std::vector<std::string> plex;
    for (int v = 0; v <= 4; v++) plex.push_back(digit(v));
    for (int a = 1; a <= 4; a++)
        for (int b = 1; b <= a; b++) plex.push_back("[" + digit(a) + digit(b) + "]");
    compare("async multiplex 3 objects", generate(GEN_ASYNC, 3, 3, 4, 2, 0, 0), everySite(plex, 3, 3, async));

    std::vector<std::string> sync;
    for (int v = 0; v <= 6; v += 2) {
        sync.push_back(digit(v));
        if (v) sync.push_back(digit(v) + "x");
    }
    std::vector<std::string> syncBeats;
    for (const std::string& a : sync)
        for (const std::string& b : sync) syncBeats.push_back("(" + a + "," + b + ")");
    compare("sync 4 objects", generate(GEN_SYNC, 4, 2, 6, 1, 0, 0), everySite(syncBeats, 2, 4, async));

    std::vector<std::string> passes;
    for (int v = 0; v <= 5; v++) {
        passes.push_back(digit(v));
        if (v) passes.push_back(digit(v) + "p");
    }
    std::vector<std::string> passingBeats;
    for (const std::string& a : passes)
        for (const std::string& b : passes) passingBeats.push_back(a + "|" + b);
    auto passing = [](const std::vector<std::string>& beats) {
        std::string first, second;
        for (const std::string& b : beats) {
            size_t bar = b.find('|');
            first += (first.empty() ? "" : " ") + b.substr(0, bar);
            second += (second.empty() ? "" : " ") + b.substr(bar + 1);
        }
        return "<" + first + "|" + second + ">";
    };
    compare("passing 4 objects", generate(GEN_PASSING, 4, 2, 5, 1, 0, 0),
            everySite(passingBeats, 2, 4, passing, true));
}

static bool listedKey(const Listed& listed, const char* site) {
    for (const std::string& s : listed.sites)
        if (key(s) == key(site)) return true;
    return false;
}

static void testFilters() {
    Listed ground = generate(GEN_ASYNC, 3, 3, 5, 1, 0, GEN_GROUND);
    for (const char* site : {"3", "42", "441", "531", "423"})
        CHECK(listedKey(ground, site), "ground state: %s is missing", site);
    for (const char* site : {"51", "60", "612", "504"})
        CHECK(!listedKey(ground, site), "ground state: %s is listed", site);

    // 51414 is 51 then 414, through the same state twice
    Listed prime = generate(GEN_ASYNC, 3, 5, 5, 1, 0, GEN_PRIME);
    CHECK(listedKey(prime, "531") && !listedKey(prime, "51414"), "prime: 531 listed, and not 51414");
    CHECK(listedKey(generate(GEN_ASYNC, 3, 5, 5, 1, 0, 0), "51414"), "not prime: 51414 is missing");

    for (const std::string& site : generate(GEN_ASYNC, 4, 5, 7, 1, 0, GEN_NO0 | GEN_NO2).sites)
        CHECK(site.find_first_of("02") == std::string::npos, "no 0s or 2s: %s", site.c_str());
    // a 2x is not a hold
    Listed syncNo2 = generate(GEN_SYNC, 3, 2, 4, 1, 0, GEN_NO2);
    CHECK(listedKey(syncNo2, "(4,2x)(2x,4)"), "no holds: (4,2x)(2x,4) is missing");
    for (const std::string& site : syncNo2.sites)
        CHECK(site.find("(2,") == std::string::npos && site.find(",2)") == std::string::npos, "no holds: %s",
              site.c_str());
    CHECK(listedKey(generate(GEN_SYNC, 3, 2, 4, 1, 0, GEN_GROUND), "(4,2x)(2x,4)"),
          "ground state: (4,2x)(2x,4) is missing");

    Listed bounce = generate(GEN_ASYNC, 3, 3, 5, 1, GEN_BOUNCE_LIFT, GEN_PRIME);
    CHECK(!bounce.sites.empty(), "bounce: nothing listed");
    for (const std::string& site : bounce.sites)
        CHECK(site.find('B') != std::string::npos && jm_is_valid_js_pattern(site.c_str()), "bounce: %s",
              site.c_str());
    for (const std::string& site : generate(GEN_PASSING, 6, 2, 4, 1, GEN_BOUNCE_FORCE, GEN_PRIME).sites)
        CHECK(site.find("BF") != std::string::npos && jm_is_valid_js_pattern(site.c_str()), "force bounce: %s",
              site.c_str());

    Listed few = generate(GEN_ASYNC, 3, 5, 7, 1, 0, GEN_PRIME, 5);
    CHECK(few.sites.size() == 5 && few.more, "limit: %zu listed, more %d", few.sites.size(), few.more);
    CHECK(few.sites[0] == "3", "the shortest first: %s", few.sites[0].c_str());
}

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    testCounts();
    testAgainstEverySite();
    testFilters();
    printf("generator tests: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
