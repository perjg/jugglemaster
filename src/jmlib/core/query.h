/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#ifndef JM_CORE_QUERY_H
#define JM_CORE_QUERY_H

#include <string>
#include <utility>
#include <vector>

namespace jmcore {

/* A link's query string as a browser's URLSearchParams reads and writes it
 * (application/x-www-form-urlencoded): pairs in order, "+" for a space. */
class Query {
 public:
  // With or without the leading "?"; a bad percent escape is kept as it is, and bytes that are not UTF-8
  // read as U+FFFD
  static Query Parse(const std::string& text);

  // The first value of a key, or null
  const std::string* Get(const std::string& key) const;
  void Add(const std::string& key, const std::string& value) { pairs.emplace_back(key, value); }
  std::string Serialize() const;

  std::vector<std::pair<std::string, std::string>> pairs;
};

/* Number(text) in JavaScript: surrounding white space is ignored, "" is 0, and text that is not a number is
 * NaN */
double JsNumber(const std::string& text);

/* The length of JavaScript white space or a line terminator at text[at] (or
 * ending at it, going back), 0 when there is none */
size_t JsSpaceAt(const std::string& text, size_t at, bool back);

/* Text with each byte that is not part of a UTF-8 character replaced by U+FFFD */
std::string ValidUtf8(const std::string& text);

}  // namespace jmcore

#endif
