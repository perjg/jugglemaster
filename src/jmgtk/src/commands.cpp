#include "commands.h"

#include <glib.h>

#include <algorithm>
#include <cwctype>
#include <iterator>

#include "core/json.h"
#include "jm_capi.h"
#include "jm_core.h"
#include "strings.h"

namespace {
using G = CommandGroup;

// What the app knows of each command: its title and the Mac's menu bar shortcuts
struct Known {
  Command command;
  const char* id;
  const char* (*title)();
  std::vector<const char*> accels;
};

const std::vector<Known>& known_commands() {
  static const std::vector<Known> known = {
      {Command::patternBrowser, "patternBrowser", str::patternBrowser, {}},
      {Command::siteswapEntry, "siteswapEntry", str::siteswapEntry, {}},
      {Command::previousPattern, "previousPattern", str::previousPattern, {"<Primary>bracketleft"}},
      {Command::nextPattern, "nextPattern", str::nextPattern, {"<Primary>bracketright"}},
      {Command::previousCategory, "previousCategory", str::previousCategory, {"<Primary><Shift>braceleft"}},
      {Command::nextCategory, "nextCategory", str::nextCategory, {"<Primary><Shift>braceright"}},
      {Command::randomize, "randomize", str::randomize, {"<Primary><Alt>s"}},
      {Command::pause, "pause", str::pause, {"<Primary><Alt>p"}},
      {Command::nextThrow, "nextThrow", str::nextThrow, {"<Primary><Alt>n"}},
      {Command::nextFrame, "nextFrame", str::nextFrame, {"<Primary><Alt>semicolon"}},
      {Command::slower, "slower", str::slower, {"<Primary><Alt>comma"}},
      {Command::faster, "faster", str::faster, {"<Primary><Alt>period"}},
      {Command::baseSpeed, "baseSpeed", str::baseSpeed, {"<Primary><Alt>slash"}},
      {Command::nextObject, "nextObject", str::nextObject, {"<Primary><Alt>o"}},
      {Command::camera1, "camera1", str::camera1, {"<Primary><Alt>1"}},
      {Command::camera2, "camera2", str::camera2, {"<Primary><Alt>2"}},
      {Command::camera3, "camera3", str::camera3, {"<Primary><Alt>3"}},
      {Command::camera4, "camera4", str::camera4, {"<Primary><Alt>4"}},
      {Command::camera5, "camera5", str::camera5, {"<Primary><Alt>5"}},
      {Command::camera6, "camera6", str::camera6, {"<Primary><Alt>6"}},
      {Command::zoomIn, "zoomIn", str::zoomIn, {"<Primary>plus", "<Primary>equal"}},
      {Command::zoomOut, "zoomOut", str::zoomOut, {"<Primary>minus"}},
      {Command::zoomReset, "zoomReset", str::zoomReset, {"<Primary>0"}},
      {Command::autoRotate, "autoRotate", str::autoRotate, {"<Primary><Alt>r"}},
      {Command::cameraMotion, "cameraMotion", str::nextCameraMotion, {"<Primary><Alt>v"}},
      {Command::follow, "follow", str::follow, {"<Primary><Alt>j"}},
      {Command::fullScreen, "fullScreen", str::fullScreen, {"F11"}},
      {Command::info, "info", str::info, {"<Primary>i"}},
      {Command::share, "share", str::share, {"<Primary><Alt>l"}},
      {Command::nextDiagram, "nextDiagram", str::nextDiagram, {}},
      {Command::siteswapOverlay, "siteswapOverlay", str::siteswapOverlay, {}},
      {Command::help, "help", str::help, {"<Primary>slash", "<Primary>question"}},
  };
  return known;
}

const char* const kQuickControlIds[] = {"category", "pattern", "speed",     "objects", "scene",   "view",
                                        "mode",     "engine",  "info",      "share",   "randomize", "pause",
                                        "diagram",  "siteswap", "trails",   "fullScreen", "help", "settings"};

std::optional<CommandGroup> group_named(const std::string& name) {
  if (name == "patterns") return G::patterns;
  if (name == "playback") return G::playback;
  if (name == "view") return G::view;
  if (name == "panels") return G::panels;
  return std::nullopt;
}

std::optional<QuickControl> quick_control_named(const std::string& id) {
  for (size_t i = 0; i < std::size(kQuickControlIds); ++i) {
    if (id == kQuickControlIds[i]) return static_cast<QuickControl>(i);
  }
  return std::nullopt;
}

// Whether this platform has what a command or control needs: a GTK window can go full screen
bool on_platform(const jmcore::Json& entry) {
  const std::string needs = entry.str("needs");
  return needs.empty() || needs == "fullScreenWindow";
}

std::u32string utf32(const std::string& text) {
  std::u32string result;
  for (const char* at = text.c_str(); *at; at = g_utf8_next_char(at)) result += g_utf8_get_char(at);
  return result;
}

struct Table {
  std::vector<CommandGroup> groups;
  std::vector<CommandInfo> commands;
  std::vector<QuickControl> controls;
  std::vector<QuickControl> pinned;
};

const Table& table() {
  static const Table table = [] {
    jmcore::Json json;
    jmcore::ParseJson(jm_commands(), &json);
    Table made;
    if (const jmcore::Json* groups = json.get("groups")) {
      for (const auto& group : groups->items) {
        if (const auto known = group_named(group.s)) made.groups.push_back(*known);
      }
    }
    if (const jmcore::Json* commands = json.get("commands")) {
      for (const auto& entry : commands->items) {
        const auto known = std::find_if(known_commands().begin(), known_commands().end(),
                                        [&](const Known& k) { return entry.str("id") == k.id; });
        const auto group = group_named(entry.str("group"));
        if (known == known_commands().end() || !group || !on_platform(entry)) continue;
        std::u32string keys;
        if (const jmcore::Json* list = entry.get("keys")) {
          for (const auto& key : list->items) keys += utf32(key.s);
        }
        made.commands.push_back({known->command, known->id, *group, keys, known->title, known->accels});
      }
    }
    if (const jmcore::Json* controls = json.get("quickControls")) {
      for (const auto& entry : controls->items) {
        const auto control = quick_control_named(entry.str("id"));
        if (control && on_platform(entry)) made.controls.push_back(*control);
      }
    }
    if (const jmcore::Json* pinned = json.get("defaultPinned")) {
      for (const auto& id : pinned->items) {
        const auto control = quick_control_named(id.s);
        if (control && std::find(made.controls.begin(), made.controls.end(), *control) != made.controls.end()) {
          made.pinned.push_back(*control);
        }
      }
    }
    return made;
  }();
  return table;
}
}  // namespace

const std::vector<CommandInfo>& all_commands() { return table().commands; }

const CommandInfo& command_info(Command command) {
  const auto& commands = all_commands();
  const auto found = std::find_if(commands.begin(), commands.end(),
                                  [command](const CommandInfo& info) { return info.command == command; });
  if (found == commands.end()) g_error("jm_commands has no command %s", known_commands()[static_cast<size_t>(command)].id);
  return *found;
}

const std::vector<CommandGroup>& command_groups() { return table().groups; }

const char* command_group_title(CommandGroup group) {
  switch (group) {
    case G::patterns: return str::groupPatterns();
    case G::playback: return str::groupPlayback();
    case G::view: return str::groupView();
    case G::panels: return str::groupPanels();
  }
  return "";
}

std::optional<Command> command_for_key(char32_t character) {
  const char32_t lower = static_cast<char32_t>(std::towlower(static_cast<wint_t>(character)));
  for (const char32_t wanted : {lower, character}) {
    for (const auto& info : all_commands()) {
      if (info.keys.find(wanted) != std::u32string::npos) return info.command;
    }
  }
  return std::nullopt;
}

std::string command_action(Command command) { return std::string("win.") + command_info(command).id; }

std::string command_key_label(Command command) {
  const std::u32string& keys = command_info(command).keys;
  if (keys.empty()) return "";
  if (keys[0] == U' ') return str::space();
  char text[8] = {};
  g_unichar_to_utf8(g_unichar_toupper(keys[0]), text);
  return text;
}

std::string command_tooltip(Command command) {
  return std::string(command_info(command).title()) + " (" + command_key_label(command) + ")";
}

const std::vector<QuickControl>& all_quick_controls() { return table().controls; }

const char* quick_control_id(QuickControl control) { return kQuickControlIds[static_cast<size_t>(control)]; }

const char* quick_control_title(QuickControl control) {
  switch (control) {
    case QuickControl::category: return str::category();
    case QuickControl::pattern: return str::pattern();
    case QuickControl::speed: return str::speed();
    case QuickControl::objects: return str::objects();
    case QuickControl::scene: return str::scene();
    case QuickControl::view: return str::view();
    case QuickControl::mode: return str::mode();
    case QuickControl::engine: return str::engine();
    case QuickControl::info: return command_info(Command::info).title();
    case QuickControl::share: return command_info(Command::share).title();
    case QuickControl::randomize: return str::randomizeControl();
    case QuickControl::pause: return command_info(Command::pause).title();
    case QuickControl::diagram: return command_info(Command::nextDiagram).title();
    case QuickControl::siteswap: return command_info(Command::siteswapOverlay).title();
    case QuickControl::trails: return str::trails();
    case QuickControl::fullScreen: return command_info(Command::fullScreen).title();
    case QuickControl::settings: return str::settings();
    case QuickControl::help: return command_info(Command::help).title();
  }
  return "";
}

namespace {
std::vector<std::string> split_ids(const std::string& saved) {
  std::vector<std::string> ids;
  size_t start = 0;
  while (start <= saved.size()) {
    const size_t comma = std::min(saved.find(',', start), saved.size());
    ids.push_back(saved.substr(start, comma - start));
    start = comma + 1;
  }
  return ids;
}
}  // namespace

std::vector<QuickControl> pinned_controls(const std::optional<std::string>& saved,
                                          const std::optional<std::string>& known) {
  if (!saved) return table().pinned;
  const std::vector<std::string> ids = split_ids(*saved);
  const std::optional<std::vector<std::string>> knew =
      known ? std::optional(split_ids(*known)) : std::nullopt;
  const auto contains = [](const std::vector<std::string>& list, QuickControl control) {
    return std::find(list.begin(), list.end(), quick_control_id(control)) != list.end();
  };
  const auto& defaults = table().pinned;
  std::vector<QuickControl> pinned;
  for (QuickControl control : all_quick_controls()) {
    const bool was_known = knew ? contains(*knew, control) : control != QuickControl::scene;
    const bool by_default = std::find(defaults.begin(), defaults.end(), control) != defaults.end();
    if (contains(ids, control) || (!was_known && by_default)) pinned.push_back(control);
  }
  return pinned;
}

std::string saved_controls(const std::vector<QuickControl>& pinned) {
  std::string saved;
  for (QuickControl control : pinned) saved += (saved.empty() ? "" : ",") + std::string(quick_control_id(control));
  return saved;
}

const std::vector<int>& camera_presets() {
  static const std::vector<int> presets = {JM_CAMERA_LEFT, JM_CAMERA_FRONT, JM_CAMERA_RIGHT,
                                           JM_CAMERA_HIGH, JM_CAMERA_BACK,  JM_CAMERA_TOP};
  return presets;
}

const char* camera_title(int preset) {
  switch (preset) {
    case JM_CAMERA_LEFT: return str::cameraLeft();
    case JM_CAMERA_FRONT: return str::cameraFront();
    case JM_CAMERA_RIGHT: return str::cameraRight();
    case JM_CAMERA_HIGH: return str::cameraHigh();
    case JM_CAMERA_BACK: return str::cameraBack();
    case JM_CAMERA_TOP: return str::cameraTop();
  }
  return "";
}
