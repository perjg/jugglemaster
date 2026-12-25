/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

#ifndef JM_MINMAX_H
#define JM_MINMAX_H

#include <type_traits>

/* Windows' headers define these as macros */
#undef max
#undef min

/* min and max of two numbers, which may be of different types. Functions, since macros of these names break the
 * standard library's headers. */
template <typename A, typename B>
constexpr typename std::common_type<A, B>::type max(A a, B b) {
  return a > b ? a : b;
}

template <typename A, typename B>
constexpr typename std::common_type<A, B>::type min(A a, B b) {
  return a < b ? a : b;
}

#endif
