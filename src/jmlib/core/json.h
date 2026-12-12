/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#ifndef JM_CORE_JSON_H
#define JM_CORE_JSON_H

#include <string>
#include <utility>
#include <vector>

namespace jmcore {

/* A JSON value. Objects keep their fields in order; reading and writing need
 * no exceptions (the web build has none). */
struct Json {
  enum Kind { Null, Bool, Number, String, Array, Object } kind = Null;
  bool b = false;
  double n = 0;
  std::string s;
  std::vector<Json> items;
  std::vector<std::pair<std::string, Json>> fields;

  Json() {}
  Json(bool v) : kind(Bool), b(v) {}
  Json(int v) : kind(Number), n(v) {}
  Json(double v) : kind(Number), n(v) {}
  Json(const char* v) : kind(String), s(v) {}
  Json(const std::string& v) : kind(String), s(v) {}
  template <typename T>
  Json(const T*) = delete;  // a pointer would otherwise be a bool
  static Json MakeArray() { Json v; v.kind = Array; return v; }
  static Json MakeObject() { Json v; v.kind = Object; return v; }

  const Json* get(const std::string& key) const;
  std::string str(const std::string& key, const std::string& fallback = "") const;
  double num(const std::string& key, double fallback = 0) const;
  bool flag(const std::string& key, bool fallback = false) const;

  // Sets a field, replacing one of the same key in its place
  Json& set(const std::string& key, Json value);
  Json& push(Json value) { items.push_back(std::move(value)); return *this; }
};

/* Reads JSON text; false and a message with the line on a syntax error */
bool ParseJson(const std::string& text, Json* out, std::string* error = nullptr);

/* Compact JSON. Numbers are written the shortest way that reads back the same
 * (as JavaScript writes them), whole numbers without a fraction. */
std::string WriteJson(const Json& value);

/* A number as WriteJson writes it */
std::string FormatNumber(double n);

/* A number strtod reads, with "." for its decimal point whatever the C locale's is */
double ParseDecimal(const std::string& text);

}  // namespace jmcore

#endif
