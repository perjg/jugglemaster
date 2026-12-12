/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

/* The siteswap generator's choices, as the apps keep them on the device and pass them to jm_generate */

#include "include/jm_core.h"

#include "core.h"

#include <math.h>

using namespace jmcore;

namespace {

// generator.h's GEN_ASYNC, GEN_SYNC, GEN_PASSING; GEN_BOUNCE_*; GEN_GROUND, GEN_PRIME, GEN_NO0, GEN_NO2
const char* kKinds[] = {"async", "sync", "passing"};
const char* kBounces[] = {"off", "lift", "force"};
const int kGround = 1, kPrime = 2, kNo0 = 4, kNo2 = 8;

struct Range {
  const char* key;
  int min, max, fallback;
};
const Range kRanges[] = {{"objects", 1, 12, 3}, {"period", 1, 10, 5}, {"maxThrow", 1, 15, 7}};

struct Flag {
  const char* key;
  bool fallback;
};
const Flag kFlags[] = {{"prime", true}, {"ground", false}, {"no0", true}, {"no2", true}};

const int kLimit = 500;

int IndexOf(const char* const* list, int n, const std::string& value) {
  for (int i = 0; i < n; i++)
    if (value == list[i]) return i;
  return -1;
}

// Options from the apps' storage: a whole number out of range is clamped to it, anything else not valid takes
// the default
Json Options(const Json& given) {
  Json o = Json::MakeObject();
  int kind = IndexOf(kKinds, 3, given.str("kind"));
  o.set("kind", kKinds[kind < 0 ? 0 : kind]);
  for (const Range& r : kRanges) {
    const Json* v = given.get(r.key);
    int n = r.fallback;
    if (v && v->kind == Json::Number && isfinite(v->n) && v->n == floor(v->n))
      n = v->n < r.min ? r.min : v->n > r.max ? r.max : (int)v->n;
    o.set(r.key, n);
  }
  o.set("multiplex", given.flag("multiplex", false));
  int bounce = IndexOf(kBounces, 3, given.str("bounce"));
  o.set("bounce", kBounces[bounce < 0 ? 0 : bounce]);
  for (const Flag& f : kFlags) o.set(f.key, given.flag(f.key, f.fallback));
  return o;
}

}  // namespace

extern "C" {

const char* jm_generator_options(const char* options) {
  return Returned(Options(ReadArgument(options)));
}

const char* jm_generator_schema(void) {
  Json ranges = Json::MakeObject();
  for (const Range& r : kRanges) {
    Json range = Json::MakeObject();
    range.set("min", r.min).set("max", r.max);
    ranges.set(r.key, range);
  }
  Json v = Json::MakeObject();
  v.set("defaults", Options(Json())).set("ranges", ranges).set("limit", kLimit);
  return Returned(v);
}

const char* jm_generator_args(const char* options) {
  Json o = Options(ReadArgument(options));
  bool multiplex = o.flag("multiplex");
  int flags = (o.flag("ground") ? kGround : 0) | (o.flag("prime") ? kPrime : 0) | (o.flag("no0") ? kNo0 : 0) |
              (o.flag("no2") ? kNo2 : 0);
  Json args = Json::MakeObject();
  args.set("kind", IndexOf(kKinds, 3, o.str("kind"))).set("objects", o.get("objects")->n);
  args.set("maxPeriod", o.get("period")->n).set("maxThrow", o.get("maxThrow")->n).set("multiplex", multiplex ? 2 : 1);
  // the engine bounces no multiplex
  args.set("bounce", multiplex ? 0 : IndexOf(kBounces, 3, o.str("bounce"))).set("flags", flags).set("limit", kLimit);
  return Returned(args);
}

}  // extern "C"
