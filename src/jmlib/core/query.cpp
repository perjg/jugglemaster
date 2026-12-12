/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#include "query.h"

#include "json.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace jmcore {
namespace {

int HexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

std::string Decode(const std::string& part) {
  std::string out;
  for (size_t i = 0; i < part.size(); i++) {
    char c = part[i];
    if (c == '+') {
      out += ' ';
    } else if (c == '%' && i + 2 < part.size() && HexDigit(part[i + 1]) >= 0 && HexDigit(part[i + 2]) >= 0) {
      out += (char)(HexDigit(part[i + 1]) * 16 + HexDigit(part[i + 2]));
      i += 2;
    } else {
      out += c;
    }
  }
  return ValidUtf8(out);
}

std::string Encode(const std::string& text) {
  static const char* hex = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : text) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '*' || c == '-' ||
        c == '.' || c == '_') {
      out += (char)c;
    } else if (c == ' ') {
      out += '+';
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 15];
    }
  }
  return out;
}


bool Digits(const std::string& s, size_t& i) {
  size_t start = i;
  while (i < s.size() && s[i] >= '0' && s[i] <= '9') i++;
  return i > start;
}

}  // namespace

// JavaScript's white space and line terminators in UTF-8: its length at text[at] going forward (or ending at
// text[at] going back), or 0
size_t JsSpaceAt(const std::string& text, size_t at, bool back) {
  static const char* spaces[] = {" ", "\t", "\n", "\r", "\v", "\f", "\xc2\xa0", "\xef\xbb\xbf", "\xe1\x9a\x80",
                                 "\xe2\x80\x80", "\xe2\x80\x81", "\xe2\x80\x82", "\xe2\x80\x83", "\xe2\x80\x84",
                                 "\xe2\x80\x85", "\xe2\x80\x86", "\xe2\x80\x87", "\xe2\x80\x88", "\xe2\x80\x89",
                                 "\xe2\x80\x8a", "\xe2\x80\xa8", "\xe2\x80\xa9", "\xe2\x80\xaf", "\xe2\x81\x9f",
                                 "\xe3\x80\x80"};
  for (const char* sp : spaces) {
    size_t n = strlen(sp);
    if (back ? at + 1 >= n && text.compare(at + 1 - n, n, sp) == 0 : text.compare(at, n, sp) == 0) return n;
  }
  return 0;
}

Query Query::Parse(const std::string& text) {
  Query q;
  size_t start = !text.empty() && text[0] == '?' ? 1 : 0;
  while (start <= text.size()) {
    size_t end = text.find('&', start);
    if (end == std::string::npos) end = text.size();
    std::string pair = text.substr(start, end - start);
    if (!pair.empty()) {
      size_t eq = pair.find('=');
      if (eq == std::string::npos) q.Add(Decode(pair), "");
      else q.Add(Decode(pair.substr(0, eq)), Decode(pair.substr(eq + 1)));
    }
    start = end + 1;
  }
  return q;
}

const std::string* Query::Get(const std::string& key) const {
  for (const auto& p : pairs)
    if (p.first == key) return &p.second;
  return nullptr;
}

std::string Query::Serialize() const {
  std::string out;
  for (const auto& p : pairs) {
    if (!out.empty()) out += '&';
    out += Encode(p.first) + "=" + Encode(p.second);
  }
  return out;
}

double JsNumber(const std::string& text) {
  size_t a = 0, b = text.size(), n;
  while (a < b && (n = JsSpaceAt(text, a, false)) > 0) a += n;
  while (b > a && (n = JsSpaceAt(text, b - 1, true)) > 0 && b - n >= a) b -= n;
  std::string s = text.substr(a, b - a);
  if (s.empty()) return 0;
  if (s.size() > 2 && s[0] == '0') {
    int base = s[1] == 'x' || s[1] == 'X' ? 16 : s[1] == 'o' || s[1] == 'O' ? 8 : s[1] == 'b' || s[1] == 'B' ? 2 : 0;
    if (base) {
      double n = 0;
      for (size_t i = 2; i < s.size(); i++) {
        int d = HexDigit(s[i]);
        if (d < 0 || d >= base) return NAN;
        n = n * base + d;
      }
      return n;
    }
  }
  size_t i = s[0] == '+' || s[0] == '-' ? 1 : 0;
  if (s.compare(i, std::string::npos, "Infinity") == 0) return s[0] == '-' ? -INFINITY : INFINITY;
  bool whole = Digits(s, i);
  bool fraction = false;
  if (i < s.size() && s[i] == '.') {
    i++;
    fraction = Digits(s, i);
  }
  if (!whole && !fraction) return NAN;
  if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
    i++;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) i++;
    if (!Digits(s, i)) return NAN;
  }
  if (i != s.size()) return NAN;
  return ParseDecimal(s);
}

// The WHATWG UTF-8 decoder: a byte that cannot continue a character ends it, and each character that does not
// complete reads as one U+FFFD
std::string ValidUtf8(const std::string& text) {
  std::string out;
  size_t i = 0;
  while (i < text.size()) {
    unsigned char c = text[i];
    int need = 0;
    unsigned char low = 0x80, high = 0xbf;  // the second byte's bounds
    if (c < 0x80) need = 0;
    else if (c >= 0xc2 && c <= 0xdf) need = 1;
    else if (c >= 0xe0 && c <= 0xef) need = 2, low = c == 0xe0 ? 0xa0 : 0x80, high = c == 0xed ? 0x9f : 0xbf;
    else if (c >= 0xf0 && c <= 0xf4) need = 3, low = c == 0xf0 ? 0x90 : 0x80, high = c == 0xf4 ? 0x8f : 0xbf;
    else need = -1;
    if (need < 0) {
      out += "\xef\xbf\xbd";
      i++;
      continue;
    }
    size_t k = 1;
    for (; (int)k <= need && i + k < text.size(); k++) {
      unsigned char b = text[i + k];
      if (b < (k == 1 ? low : 0x80) || b > (k == 1 ? high : 0xbf)) break;
    }
    if ((int)k > need) out.append(text, i, need + 1);
    else out += "\xef\xbf\xbd";
    i += k;
  }
  return out;
}

}  // namespace jmcore
