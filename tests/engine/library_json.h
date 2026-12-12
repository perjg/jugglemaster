// Reads the pattern library (data/library: index.json and the files it lists) for the engine tests.
#pragma once

#include <map>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "core/json.h"

using jmcore::Json;

// One engine's version of a library pattern
struct LibraryVersion {
    std::string site, style;  // style: JuggleMaster only
    double hr = 0, dr = 0;
    std::string object;
    std::map<std::string, std::string> sites;  // JuggleSaver: a site for one object type
};

struct LibraryPattern {
    std::string file, id, name, prefer, only, objectStyle;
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
        auto doc = std::make_shared<Json>();
        std::string error;
        if (!jmcore::ParseJson(text, doc.get(), &error)) {
            lib.errors.push_back(name + ": " + error);
            return nullptr;
        }
        lib.documents.push_back(doc);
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
            p.objectStyle = j.str("objectStyle");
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
