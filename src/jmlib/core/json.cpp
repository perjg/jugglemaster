/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#include "json.h"

#include <locale.h>
#include <charconv>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

namespace jmcore {

const Json* Json::get(const std::string& key) const {
  for (const auto& f : fields)
    if (f.first == key) return &f.second;
  return nullptr;
}

std::string Json::str(const std::string& key, const std::string& fallback) const {
  const Json* v = get(key);
  return v && v->kind == String ? v->s : fallback;
}

double Json::num(const std::string& key, double fallback) const {
  const Json* v = get(key);
  return v && v->kind == Number ? v->n : fallback;
}

bool Json::flag(const std::string& key, bool fallback) const {
  const Json* v = get(key);
  return v && v->kind == Bool ? v->b : fallback;
}

Json& Json::set(const std::string& key, Json value) {
  kind = Object;
  for (auto& f : fields)
    if (f.first == key) {
      f.second = std::move(value);
      return *this;
    }
  fields.emplace_back(key, std::move(value));
  return *this;
}

namespace {

void AppendUtf8(std::string& out, unsigned long code) {
  if (code < 0x80) {
    out += (char)code;
  } else if (code < 0x800) {
    out += (char)(0xc0 | (code >> 6));
    out += (char)(0x80 | (code & 0x3f));
  } else if (code < 0x10000) {
    out += (char)(0xe0 | (code >> 12));
    out += (char)(0x80 | ((code >> 6) & 0x3f));
    out += (char)(0x80 | (code & 0x3f));
  } else {
    out += (char)(0xf0 | (code >> 18));
    out += (char)(0x80 | ((code >> 12) & 0x3f));
    out += (char)(0x80 | ((code >> 6) & 0x3f));
    out += (char)(0x80 | (code & 0x3f));
  }
}

class Reader {
 public:
  explicit Reader(const std::string& text) : t(text) {}

  bool Parse(Json* out) {
    *out = Value();
    if (!failed) {
      Space();
      if (p != t.size()) Fail("text after the value");
    }
    return !failed;
  }

  std::string error;

 private:
  const std::string& t;
  size_t p = 0;
  bool failed = false;
  int depth = 0;

  void Fail(const char* what) {
    if (failed) return;
    failed = true;
    int line = 1;
    for (size_t i = 0; i < p && i < t.size(); i++) line += t[i] == '\n';
    error = "line " + std::to_string(line) + ": " + what;
    p = t.size();
  }
  void Space() {
    while (p < t.size() && (t[p] == ' ' || t[p] == '\n' || t[p] == '\r' || t[p] == '\t')) p++;
  }
  bool Take(char c) {
    Space();
    if (p < t.size() && t[p] == c) {
      p++;
      return true;
    }
    return false;
  }
  bool Digits() {
    size_t start = p;
    while (p < t.size() && t[p] >= '0' && t[p] <= '9') p++;
    return p > start;
  }
  // -?(0|[1-9][0-9]*)(.[0-9]+)?([eE][+-]?[0-9]+)?
  bool Number() {
    if (p < t.size() && t[p] == '-') p++;
    if (p < t.size() && t[p] == '0') p++;
    else if (!Digits()) return false;
    if (p < t.size() && t[p] == '.' && (++p, !Digits())) return false;
    if (p < t.size() && (t[p] == 'e' || t[p] == 'E')) {
      p++;
      if (p < t.size() && (t[p] == '+' || t[p] == '-')) p++;
      if (!Digits()) return false;
    }
    return true;
  }
  void Expect(char c) {
    if (!Take(c)) Fail("unexpected character");
  }
  bool Hex4(unsigned long* code) {
    if (p + 4 > t.size()) return false;
    *code = 0;
    for (int i = 0; i < 4; i++) {
      char c = t[p + i];
      int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
      if (d < 0) return false;
      *code = *code * 16 + d;
    }
    p += 4;
    return true;
  }
  std::string String() {
    Expect('"');
    std::string out;
    while (!failed && p < t.size() && t[p] != '"') {
      char c = t[p++];
      if (c != '\\') {
        out += c;
        continue;
      }
      if (p >= t.size()) break;
      char e = t[p++];
      switch (e) {
        case 'n': out += '\n'; break;
        case 't': out += '\t'; break;
        case 'r': out += '\r'; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'u': {
          unsigned long code;
          if (!Hex4(&code)) {
            Fail("bad \\u escape");
            break;
          }
          // a surrogate pair is one code point
          if (code >= 0xd800 && code < 0xdc00 && t.compare(p, 2, "\\u") == 0) {
            size_t at = p;
            unsigned long low;
            p += 2;
            if (Hex4(&low) && low >= 0xdc00 && low < 0xe000) code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
            else p = at;
          }
          if (code >= 0xd800 && code < 0xe000) code = 0xfffd;
          AppendUtf8(out, code);
          break;
        }
        case '"': case '\\': case '/': out += e; break;
        default: Fail("bad escape");
      }
    }
    if (p >= t.size()) Fail("unfinished string");
    else p++;
    return out;
  }
  Json Value() {
    Space();
    if (p >= t.size()) {
      Fail("missing value");
      return Json();
    }
    if (++depth > 200) {
      Fail("nested too deep");
      return Json();
    }
    Json v;
    char c = t[p];
    if (c == '{') {
      p++;
      v.kind = Json::Object;
      if (!Take('}')) {
        do {
          Space();
          std::string key = String();
          Expect(':');
          Json field = Value();
          if (failed) break;
          v.fields.emplace_back(std::move(key), std::move(field));
        } while (Take(','));
        Expect('}');
      }
    } else if (c == '[') {
      p++;
      v.kind = Json::Array;
      if (!Take(']')) {
        do {
          Json item = Value();
          if (failed) break;
          v.items.push_back(std::move(item));
        } while (Take(','));
        Expect(']');
      }
    } else if (c == '"') {
      v.kind = Json::String;
      v.s = String();
    } else if (t.compare(p, 4, "true") == 0) {
      v.kind = Json::Bool, v.b = true, p += 4;
    } else if (t.compare(p, 5, "false") == 0) {
      v.kind = Json::Bool, p += 5;
    } else if (t.compare(p, 4, "null") == 0) {
      p += 4;
    } else {
      size_t start = p;
      if (!Number()) {
        Fail("not a value");
        return Json();
      }
      v.kind = Json::Number;
      v.n = ParseDecimal(t.substr(start, p - start));
    }
    depth--;
    return v;
  }
};

void WriteString(std::string& out, const std::string& s) {
  out += '"';
  for (char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if ((unsigned char)c < 0x20) {
          char buf[8];
          snprintf(buf, sizeof buf, "\\u%04x", c);
          out += buf;
        } else {
          out += c;
        }
    }
  }
  out += '"';
}

void Write(std::string& out, const Json& v) {
  switch (v.kind) {
    case Json::Null: out += "null"; break;
    case Json::Bool: out += v.b ? "true" : "false"; break;
    case Json::Number: out += FormatNumber(v.n); break;
    case Json::String: WriteString(out, v.s); break;
    case Json::Array:
      out += '[';
      for (size_t i = 0; i < v.items.size(); i++) {
        if (i) out += ',';
        Write(out, v.items[i]);
      }
      out += ']';
      break;
    case Json::Object:
      out += '{';
      for (size_t i = 0; i < v.fields.size(); i++) {
        if (i) out += ',';
        WriteString(out, v.fields[i].first);
        out += ':';
        Write(out, v.fields[i].second);
      }
      out += '}';
      break;
  }
}

}  // namespace

bool ParseJson(const std::string& text, Json* out, std::string* error) {
  Reader reader(text);
  bool ok = reader.Parse(out);
  if (!ok && error) *error = reader.error;
  return ok;
}

std::string WriteJson(const Json& value) {
  std::string out;
  Write(out, value);
  return out;
}

double ParseDecimal(const std::string& text) {
  std::string local = text;
  char point = localeconv()->decimal_point[0];
  for (char& c : local)
    if (c == '.') c = point;
  return strtod(local.c_str(), nullptr);
}

// Number::toString in ECMAScript: the fewest significant digits that read back the same, in fixed notation
// from 1e-6 to 1e21
std::string FormatNumber(double n) {
  if (!isfinite(n)) return "null";
  if (n == 0) return "0";
  std::string sign = n < 0 ? "-" : "";
  double a = fabs(n);
  // the fewest digits that read back the same, as d.ddde[+-]x
  char buf[40];
  std::to_chars_result r = std::to_chars(buf, buf + sizeof buf - 1, a, std::chars_format::scientific);
  *r.ptr = 0;
  std::string text = buf;
  size_t e = text.find('e');
  std::string digits;
  for (size_t i = 0; i < e; i++)
    if (text[i] >= '0' && text[i] <= '9') digits += text[i];
  while (digits.size() > 1 && digits.back() == '0') digits.pop_back();
  int k = (int)digits.size();
  int point = atoi(text.c_str() + e + 1) + 1;  // digits before the decimal point
  std::string out;
  if (k <= point && point <= 21) {
    out = digits + std::string(point - k, '0');
  } else if (0 < point && point <= 21) {
    out = digits.substr(0, point) + "." + digits.substr(point);
  } else if (-6 < point && point <= 0) {
    out = "0." + std::string(-point, '0') + digits;
  } else {
    out = digits.substr(0, 1);
    if (k > 1) out += "." + digits.substr(1);
    out += point - 1 < 0 ? "e-" : "e+";
    out += std::to_string(abs(point - 1));
  }
  return sign + out;
}

}  // namespace jmcore
