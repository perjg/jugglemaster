/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

/* How the C APIs (jm_capi.h, jm_core.h) export their functions */

#ifndef JM_API_H
#define JM_API_H

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#define JM_API EMSCRIPTEN_KEEPALIVE
#elif defined(_WIN32)
#define JM_API __declspec(dllexport)
#else
#define JM_API __attribute__((visibility("default")))
#endif

#endif /* JM_API_H */
