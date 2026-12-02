// What the apps' engine (jm_capi) says about sites, for the library generator:
//   library_tool info < sites.txt
// prints for each line: site, valid, valid in JuggleMaster, valid in JuggleSaver, objects, jugglers and
// the same-throws key, separated by tabs.
#include "jm_capi.h"

#include <stdio.h>
#include <string.h>
#include <string>

int main(int argc, char** argv) {
    if (argc != 2 || strcmp(argv[1], "info") != 0) {
        fprintf(stderr, "usage: library_tool info < sites\n");
        return 2;
    }
    char line[65536];
    while (fgets(line, sizeof line, stdin)) {
        std::string site(line);
        while (!site.empty() && (site.back() == '\n' || site.back() == '\r')) site.pop_back();
        const char* s = site.c_str();
        printf("%s\t%d\t%d\t%d\t%d\t%d\t%s\n", s, jm_is_valid_pattern(s), jm_is_valid_jm_pattern(s),
               jm_is_valid_js_pattern(s), jm_get_object_count(s), jm_get_pattern_juggler_count(s),
               jm_get_pattern_key(s));
    }
    return 0;
}
