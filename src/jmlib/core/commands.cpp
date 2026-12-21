/*
 * JMLib - Portable JuggleMaster Library
 * Version 3.0
 * Copyright (c) Per Johan Groland 2026
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 */

/* The command table: what the quick bar, the keyboard and the help screen can do in every port */

#include "include/jm_core.h"

#include "core.h"

using namespace jmcore;

namespace {

const char* kGroups[] = {"patterns", "playback", "view", "panels"};

// The platform has a full-screen window
const char* kFullScreenWindow = "fullScreenWindow";

struct Command {
  const char* id;
  const char* group;
  const char* keys[2];  // the first is the one shown
  const char* needs;    // what the platform must have for it, or null
};

const Command kCommands[] = {
    {"patternBrowser", "patterns", {"p"}, nullptr},
    {"siteswapEntry", "patterns", {"s"}, nullptr},
    {"previousPattern", "patterns", {"["}, nullptr},
    {"nextPattern", "patterns", {"]"}, nullptr},
    {"previousCategory", "patterns", {"{"}, nullptr},
    {"nextCategory", "patterns", {"}"}, nullptr},
    {"favorite", "patterns", {"b"}, nullptr},
    {"randomize", "patterns", {"r"}, nullptr},
    {"pause", "playback", {" "}, nullptr},
    {"nextThrow", "playback", {"n"}, nullptr},
    {"nextFrame", "playback", {";"}, nullptr},
    {"slower", "playback", {","}, nullptr},
    {"faster", "playback", {"."}, nullptr},
    {"baseSpeed", "playback", {"/"}, nullptr},
    {"nextObject", "playback", {"o"}, nullptr},
    {"camera1", "view", {"1"}, nullptr},
    {"camera2", "view", {"2"}, nullptr},
    {"camera3", "view", {"3"}, nullptr},
    {"camera4", "view", {"4"}, nullptr},
    {"camera5", "view", {"5"}, nullptr},
    {"camera6", "view", {"6"}, nullptr},
    {"zoomIn", "view", {"+", "="}, nullptr},
    {"zoomOut", "view", {"-"}, nullptr},
    {"zoomReset", "view", {"0"}, nullptr},
    {"autoRotate", "view", {"a"}, nullptr},
    {"cameraMotion", "view", {"v"}, nullptr},
    {"follow", "view", {"j"}, nullptr},
    {"fullScreen", "view", {"f"}, kFullScreenWindow},
    {"info", "panels", {"i"}, nullptr},
    {"share", "panels", {"l"}, nullptr},
    {"nextDiagram", "panels", {"d"}, nullptr},
    {"siteswapOverlay", "panels", {"t"}, nullptr},
    {"passingEditor", "panels", {"e"}, nullptr},
    {"help", "panels", {"?"}, nullptr},
};

struct QuickControl {
  const char* id;
  const char* needs;
};

const QuickControl kQuickControls[] = {
    {"category", nullptr},
    {"pattern", nullptr},
    {"pause", nullptr},
    {"speed", nullptr},
    {"objects", nullptr},
    {"scene", nullptr},
    {"view", nullptr},
    {"mode", nullptr},
    {"engine", nullptr},
    {"info", nullptr},
    {"share", nullptr},
    {"favorite", nullptr},
    {"randomize", nullptr},
    {"diagram", nullptr},
    {"siteswap", nullptr},
    {"editor", nullptr},
    {"trails", nullptr},
    {"fullScreen", kFullScreenWindow},
    {"help", nullptr},
    {"settings", nullptr},
};

const char* kDefaultPinned[] = {"category", "pattern", "pause", "speed", "objects", "scene", "view", "share"};

}  // namespace

extern "C" {

const char* jm_commands(void) {
  Json groups = Json::MakeArray();
  for (const char* g : kGroups) groups.push(g);

  Json commands = Json::MakeArray();
  for (const Command& c : kCommands) {
    Json keys = Json::MakeArray();
    for (const char* k : c.keys)
      if (k) keys.push(k);
    Json command = Json::MakeObject();
    command.set("id", c.id).set("group", c.group).set("keys", keys);
    if (c.needs) command.set("needs", c.needs);
    commands.push(command);
  }

  Json controls = Json::MakeArray();
  for (const QuickControl& q : kQuickControls) {
    Json control = Json::MakeObject();
    control.set("id", q.id);
    if (q.needs) control.set("needs", q.needs);
    controls.push(control);
  }

  Json pinned = Json::MakeArray();
  for (const char* p : kDefaultPinned) pinned.push(p);

  Json table = Json::MakeObject();
  table.set("groups", groups).set("commands", commands).set("quickControls", controls).set("defaultPinned", pinned);
  return Returned(table);
}

}  // extern "C"
