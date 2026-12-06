/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2000-2008, 2025-2026, Gary Briggs 2003
 *
 * Based on JuggleMaster Version 1.60
 * Copyright (c) 1995-1996 Ken Matsuoka
 *
 * JuggleSaver support based on Juggler3D
 * Copyright (c) 2005-2008 Brian Apps <brian@jugglesaver.co.uk>
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT  ANY  WARRANTY;  without   even  the  implied  warranty  of
 * MERCHANTABILITY or  FITNESS FOR A PARTICULAR PURPOSE.   See the
 * Modified BSD License for more details.
 */

#ifndef JS_VALIDATOR__HDR
#define JS_VALIDATOR__HDR

#include <stdio.h>
#include <string.h>
#include "jugglesaver.h"

class JSValidator {
 public:
  static int siteDigit(char s);
  static char siteChar(int c);
  static int getBallCount();

  // Validate a Vanilla siteswap
  static bool validateVSS(char* site);
  // validate a JuggleSaver pattern
  static bool validateJSPattern(char* patt);
  // Jugglers sharing the pattern (J<n>: prefix), 0 if it does not parse
  static int jugglerCount(const char* patt);
  // Whether the pattern is a plain solo site (no passing, no hands throwing together)
  static bool isPlainSolo(const char* patt);
  // Whether the site marks a throw with an object letter ("5c", "[5c4c]", "(4xc,2c)", "3pc"), which
  // JuggleMaster would read as a throw of 11 to 27
  static bool hasObjectLetters(const char* site);
  // Whether a JuggleSaver site bounces a throw on the floor ("4B"), which only JuggleSaver juggles
  static bool hasBounce(const char* patt);
  // The siteswap JuggleMaster juggles for a solo site: no object letters, positions, snatches or spins
  // (new[]), or NULL for a site with several jugglers
  static char* juggleMasterSite(const char* site);
  // The object type every thrown object of a site has (OBJECT_BALL, ...), or OBJECT_DEFAULT
  static int singleObjectType(const char* site);
  // check if a pattern is JuggleSaver only
  static bool isJSOnly(char* patt);
};

#endif
