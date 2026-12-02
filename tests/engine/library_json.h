// Reads the pattern library (data/library: index.json and the files it lists) for the engine tests.
// A small JSON reader: objects, arrays, strings (with \" \\ \/ \n \t and \u escapes for ASCII), numbers,
// true, false and null; enough for the library and nothing more.
#pragma once

#include <map>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

struct Json {
    enum Kind { Null, Bool, Number, String, Array, Object } kind = Null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> fields;  // in file order

    const Json* get(const std::string& key) const {
        for (const auto& f : fields)
            if (f.first == key) return &f.second;
        return nullptr;
    }
    std::string str(const std::string& key, const std::string& fallback = "") const {
        const Json* v = get(key);
        return v && v->kind == String ? v->s : fallback;
    }
    double num(const std::string& key, double fallback = 0) const {
        const Json* v = get(key);
        return v && v->kind == Number ? v->n : fallback;
    }
};

class JsonReader {
public:
    explicit JsonReader(const std::string& text) : t(text) {}

    // Throws a message with the line on a syntax error
    Json parse() {
        Json v = value();
        space();
        if (p != t.size()) fail("text after the value");
        return v;
    }

private:
    const std::string& t;
    size_t p = 0;

    [[noreturn]] void fail(const char* what) {
        int line = 1;
        for (size_t i = 0; i < p && i < t.size(); i++) line += t[i] == '\n';
        throw std::string("line ") + std::to_string(line) + ": " + what;
    }
    void space() {
        while (p < t.size() && (t[p] == ' ' || t[p] == '\n' || t[p] == '\r' || t[p] == '\t')) p++;
    }
    bool take(char c) {
        space();
        if (p < t.size() && t[p] == c) {
            p++;
            return true;
        }
        return false;
    }
    void expect(char c) {
        if (!take(c)) fail("unexpected character");
    }
    std::string string() {
        expect('"');
        std::string out;
        while (p < t.size() && t[p] != '"') {
            char c = t[p++];
            if (c != '\\') {
                out += c;
                continue;
            }
            if (p >= t.size()) fail("unfinished escape");
            char e = t[p++];
            switch (e) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case 'r': out += '\r'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'u': {
                    if (p + 4 > t.size()) fail("short \\u escape");
                    long code = strtol(t.substr(p, 4).c_str(), nullptr, 16);
                    p += 4;
                    if (code > 0x7f) fail("only ASCII \\u escapes");
                    out += (char)code;
                    break;
                }
                default: out += e;
            }
        }
        if (p >= t.size()) fail("unfinished string");
        p++;
        return out;
    }
    Json value() {
        space();
        if (p >= t.size()) fail("missing value");
        Json v;
        char c = t[p];
        if (c == '{') {
            p++;
            v.kind = Json::Object;
            if (take('}')) return v;
            do {
                space();
                std::string key = string();
                expect(':');
                v.fields.emplace_back(key, value());
            } while (take(','));
            expect('}');
        }
        else if (c == '[') {
            p++;
            v.kind = Json::Array;
            if (take(']')) return v;
            do v.items.push_back(value());
            while (take(','));
            expect(']');
        }
        else if (c == '"') {
            v.kind = Json::String;
            v.s = string();
        }
        else if (t.compare(p, 4, "true") == 0) {
            v.kind = Json::Bool, v.b = true, p += 4;
        }
        else if (t.compare(p, 5, "false") == 0) {
            v.kind = Json::Bool, p += 5;
        }
        else if (t.compare(p, 4, "null") == 0) {
            p += 4;
        }
        else {
            char* end = nullptr;
            v.n = strtod(t.c_str() + p, &end);
            if (end == t.c_str() + p) fail("not a value");
            v.kind = Json::Number;
            p = end - t.c_str();
        }
        return v;
    }
};

// One engine's version of a library pattern
struct LibraryVersion {
    std::string site, style;  // style: JuggleMaster only
    double hr = 0, dr = 0;
    std::string object;
    std::map<std::string, std::string> sites;  // JuggleSaver: a site for one object type
};

struct LibraryPattern {
    std::string file, id, name, prefer, only;
    std::vector<std::string> categories, credits, tags;
    int objects = 0, jugglers = 0;
    bool hasJm = false, hasJs = false;
    LibraryVersion jm, js;
    const Json* json = nullptr;
};

struct LibraryCategory {
    std::string id, name;
    std::vector<std::string> path;  // names from the top, this one last
    int depth = 0;
    bool leaf = false;
};

struct Library {
    std::vector<std::shared_ptr<Json>> documents;
    std::vector<LibraryPattern> patterns;
    std::vector<LibraryCategory> categories;
    std::map<std::string, std::vector<signed char>> styles;  // rows of catch x, y, throw x, y
    std::vector<std::string> errors;                         // what could not be read

    bool inCategory(const LibraryPattern& p, const std::string& id) const {
        for (const std::string& c : p.categories) {
            if (c == id) return true;
            for (const LibraryCategory& cat : categories)
                if (cat.id == c)
                    for (const LibraryCategory& parent : categories)
                        if (parent.id == id && cat.path.size() > parent.path.size() &&
                            std::equal(parent.path.begin(), parent.path.end(), cat.path.begin()))
                            return true;
        }
        return false;
    }
};

inline bool readText(const std::string& path, std::string* out) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) out->append(buf, n);
    fclose(f);
    return true;
}

inline void readCategories(Library& lib, const Json& nodes, std::vector<std::string> path, int depth) {
    for (const Json& n : nodes.items) {
        LibraryCategory c;
        c.id = n.str("id");
        c.name = n.str("name");
        c.path = path;
        c.path.push_back(c.name);
        c.depth = depth;
        const Json* children = n.get("children");
        c.leaf = !children || children->items.empty();
        lib.categories.push_back(c);
        if (children) readCategories(lib, *children, c.path, depth + 1);
    }
}

inline std::vector<std::string> strings(const Json* v) {
    std::vector<std::string> out;
    if (v)
        for (const Json& i : v->items) out.push_back(i.s);
    return out;
}

inline LibraryVersion readVersion(const Json& v) {
    LibraryVersion out;
    out.site = v.str("site");
    out.style = v.str("style", "Normal");
    out.hr = v.num("hr", 0.17);
    out.dr = v.num("dr", 0.5);
    out.object = v.str("object");
    if (const Json* sites = v.get("sites"))
        for (const auto& f : sites->fields) out.sites[f.first] = f.second.s;
    return out;
}

// The library in a folder (data/library); errors are collected, not thrown
inline Library readLibrary(const std::string& dir) {
    Library lib;
    auto load = [&](const std::string& name) -> const Json* {
        std::string text;
        if (!readText(dir + "/" + name, &text)) {
            lib.errors.push_back("cannot read " + name);
            return nullptr;
        }
        try {
            lib.documents.push_back(std::make_shared<Json>(JsonReader(text).parse()));
        } catch (const std::string& e) {
            lib.errors.push_back(name + ": " + e);
            return nullptr;
        }
        return lib.documents.back().get();
    };
    const Json* index = load("index.json");
    if (!index) return lib;
    if (const Json* cats = index->get("categories")) readCategories(lib, *cats, {}, 0);
    if (const Json* styles = index->get("styles"))
        for (const auto& f : styles->fields) {
            std::vector<signed char>& rows = lib.styles[f.first];
            for (const Json& row : f.second.items)
                for (const Json& v : row.items) rows.push_back((signed char)v.n);
        }
    for (const std::string& file : strings(index->get("files"))) {
        const Json* doc = load(file);
        if (!doc) continue;
        const Json* list = doc->get("patterns");
        if (!list) continue;
        for (const Json& j : list->items) {
            LibraryPattern p;
            p.file = file;
            p.json = &j;
            p.id = j.str("id");
            p.name = j.str("name");
            p.prefer = j.str("prefer");
            p.only = j.str("only");
            p.categories = strings(j.get("categories"));
            p.credits = strings(j.get("credits"));
            p.tags = strings(j.get("tags"));
            p.objects = (int)j.num("objects");
            p.jugglers = (int)j.num("jugglers");
            if (const Json* v = j.get("jm")) p.hasJm = true, p.jm = readVersion(*v);
            if (const Json* v = j.get("js")) p.hasJs = true, p.js = readVersion(*v);
            lib.patterns.push_back(p);
        }
    }
    return lib;
}
