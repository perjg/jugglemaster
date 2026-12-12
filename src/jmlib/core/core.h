/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

/* What the core's C API (jm_core.h) shares between its parts */

#ifndef JM_CORE_CORE_H
#define JM_CORE_CORE_H

#include <string>

#include "json.h"

namespace jmcore {

/* Keeps a string returned by a C function until the next call on this thread */
const char* Returned(std::string text);
inline const char* Returned(const Json& value) { return Returned(WriteJson(value)); }

/* JSON text from a caller; null or text that does not read is null */
Json ReadArgument(const char* text);

}  // namespace jmcore

#endif
