// The apps' shared logic (jm_core.h, src/jmlib/core): its JSON reader and writer, and the C API's strings.
#include "core/include/jm_core.h"
#include "core/core.h"
#include "core/json.h"

#include <locale.h>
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

static std::string roundTrip(const std::string& text) {
    Json v;
    std::string error;
    if (!jmcore::ParseJson(text, &v, &error)) return "error: " + error;
    return jmcore::WriteJson(v);
}

static void testReadWrite() {
    const char* same[] = {
        "null", "true", "false", "0", "3", "-2", "0.17", "1.5", "[]", "{}", "[1,2,[3]]",
        "{\"a\":1,\"b\":[true,null],\"c\":{\"d\":\"e\"}}", "\"\"", "\"a\\\"b\\\\c\\nd\\te\"",
    };
    for (const char* text : same) CHECK(roundTrip(text) == text, "round trip %s: %s", text, roundTrip(text).c_str());
    CHECK(roundTrip(" { \"a\" : [ 1 , 2 ] } ") == "{\"a\":[1,2]}", "spaces: %s", roundTrip(" { \"a\" : [ 1 , 2 ] } ").c_str());
    CHECK(roundTrip("{\"b\":1,\"a\":2}") == "{\"b\":1,\"a\":2}", "field order kept");
    CHECK(roundTrip("\"\\/\"") == "\"/\"", "escaped slash");
    CHECK(roundTrip("\"\\u0001\"") == "\"\\u0001\"", "control character: %s", roundTrip("\"\\u0001\"").c_str());
}

static void testUnicode() {
    Json v;
    CHECK(jmcore::ParseJson("\"\\u00f8\"", &v) && v.s == "\xc3\xb8", "two-byte escape");
    CHECK(jmcore::ParseJson("\"\\u2192\"", &v) && v.s == "\xe2\x86\x92", "three-byte escape");
    CHECK(jmcore::ParseJson("\"\\ud83e\\udd39\"", &v) && v.s == "\xf0\x9f\xa4\xb9", "surrogate pair");
    CHECK(jmcore::ParseJson("\"\\ud800A\"", &v) && v.s == "\xef\xbf\xbd" "A", "lone surrogate");
    CHECK(jmcore::ParseJson("\"\\ud800\\u0041\"", &v) && v.s == "\xef\xbf\xbd" "A", "high surrogate then not low");
    CHECK(roundTrip("\"bl\xc3\xa5 \xe2\x80\xba\"") == "\"bl\xc3\xa5 \xe2\x80\xba\"", "UTF-8 kept as it is");
}

static void testErrors() {
    const char* bad[] = {"", "{", "[1,", "{\"a\" 1}", "\"abc", "tru", "1 2", "[1,]x", "\"\\u12\"", "01", "+1", ".5",
                         "1.", "-", "1e", "NaN", "Infinity", "0x1A", "\"\\x\""};
    for (const char* text : bad) {
        Json v;
        std::string error;
        CHECK(!jmcore::ParseJson(text, &v, &error) && !error.empty(), "reads bad JSON %s", text);
    }
    std::string error;
    Json v;
    jmcore::ParseJson("{\n\"a\": 1,\n\"b\" 2}", &v, &error);
    CHECK(error.rfind("line 3", 0) == 0, "error line: %s", error.c_str());
    std::string deep(1000, '[');
    CHECK(!jmcore::ParseJson(deep, &v), "deep nesting");
    CHECK(jmcore::ReadArgument(nullptr).kind == Json::Null, "null argument");
    CHECK(jmcore::ReadArgument("{").kind == Json::Null, "bad argument");
}

static void testNumbers() {
    struct Case {
        double n;
        const char* text;
    } cases[] = {
        {0, "0"},       {-0.0, "0"},     {1, "1"},           {-3, "-3"},          {0.17, "0.17"},  {0.1 + 0.2, "0.30000000000000004"},
        {2.5, "2.5"},   {100000, "100000"}, {1e21, "1e+21"}, {123e20, "1.23e+22"}, {1e-6, "0.000001"}, {1e-7, "1e-7"},
        {1.5e-7, "1.5e-7"}, {0.04, "0.04"}, {10, "10"},     {NAN, "null"},
    };
    for (const Case& c : cases)
        CHECK(jmcore::FormatNumber(c.n) == c.text, "number %s: %s", c.text, jmcore::FormatNumber(c.n).c_str());
}

// A locale with a decimal comma, as a GTK or Qt port sets from the environment, changes neither reading nor writing
static void testLocale() {
    const char* comma[] = {"nb_NO.UTF-8", "de_DE.UTF-8", "fr_FR.UTF-8", "nb_NO", "de_DE"};
    bool set = false;
    for (const char* name : comma)
        if (!set && setlocale(LC_NUMERIC, name) && localeconv()->decimal_point[0] == ',') set = true;
    if (!set) {
        printf("note: no decimal comma locale, locale test skipped\n");
        setlocale(LC_NUMERIC, "C");
        return;
    }
    Json v;
    CHECK(jmcore::ParseJson("[0.17,1.5e2]", &v) && v.items.size() == 2 && v.items[0].n == 0.17 && v.items[1].n == 150,
          "reads numbers with a decimal comma locale");
    CHECK(jmcore::FormatNumber(0.17) == "0.17" && jmcore::FormatNumber(2.5) == "2.5", "writes numbers: %s",
          jmcore::FormatNumber(0.17).c_str());
    CHECK(jmcore::ParseDecimal("2.5") == 2.5, "decimal");
    setlocale(LC_NUMERIC, "C");
}

static void testBuild() {
    Json o = Json::MakeObject();
    o.set("a", 1).set("b", "x").set("a", true);
    CHECK(jmcore::WriteJson(o) == "{\"a\":true,\"b\":\"x\"}", "set replaces in place: %s", jmcore::WriteJson(o).c_str());
    Json list = Json::MakeArray();
    list.push(1).push(Json::MakeObject());
    CHECK(jmcore::WriteJson(list) == "[1,{}]", "push");
    CHECK(o.flag("a") && o.str("b") == "x" && o.num("b", 7) == 7, "accessors");
}

static void testApi() {
    CHECK(jm_core_version() >= 1, "version");
    const char* first = jmcore::Returned(std::string("first"));
    CHECK(std::string(first) == "first", "returned string");
}

int main() {
    testReadWrite();
    testUnicode();
    testErrors();
    testNumbers();
    testLocale();
    testBuild();
    testApi();
    printf("core tests: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
