/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#include "include/jm_core.h"

#include "core.h"

namespace jmcore {

const char* Returned(std::string text) {
  static thread_local std::string returned;
  returned = std::move(text);
  return returned.c_str();
}

Json ReadArgument(const char* text) {
  Json value;
  if (!text || !ParseJson(text, &value)) return Json();
  return value;
}

}  // namespace jmcore

extern "C" {

int jm_core_version(void) {
  return 1;
}

}  // extern "C"
