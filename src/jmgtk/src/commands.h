// The command table from the shared core (jm_commands) with the app's titles; each command is the action "win.<id>".
#pragma once

#include <optional>
#include <string>
#include <vector>

enum class Command {
  patternBrowser, siteswapEntry, previousPattern, nextPattern, previousCategory, nextCategory, randomize,
  pause, nextThrow, nextFrame, slower, faster, baseSpeed, nextObject,
  camera1, camera2, camera3, camera4, camera5, camera6,
  zoomIn, zoomOut, zoomReset, autoRotate, cameraMotion, follow, fullScreen,
  info, share, nextDiagram, siteswapOverlay, help,
};

enum class CommandGroup { patterns, playback, view, panels };

struct CommandInfo {
  Command command;
  const char* id;
  CommandGroup group;
  // The characters that run it alone, without Ctrl, Alt or Super; the first is the one shown
  std::u32string keys;
  const char* (*title)();
  // The menu bar's shortcuts on the Mac, as GTK accelerators
  std::vector<const char*> accels;
};

// The commands this platform has, in the order they are shown
const std::vector<CommandInfo>& all_commands();
const CommandInfo& command_info(Command command);
// The groups in the order they are shown
const std::vector<CommandGroup>& command_groups();
const char* command_group_title(CommandGroup group);
// The command a typed character runs; letters in either case
std::optional<Command> command_for_key(char32_t character);
// "win.<id>"
std::string command_action(Command command);
// The key shown for it: "Space" for " ", letters in capitals
std::string command_key_label(Command command);
// Its title with its key, for tooltips: "Next pattern (])"
std::string command_tooltip(Command command);

// The controls the quick bar can hold (Apple: QuickControl)
enum class QuickControl {
  category, pattern, speed, objects, scene, view, mode, engine, info, share, randomize, pause, diagram, siteswap,
  trails, fullScreen, help, settings,
};
// The controls this platform has, in the bar's order
const std::vector<QuickControl>& all_quick_controls();
const char* quick_control_id(QuickControl control);
const char* quick_control_title(QuickControl control);
// The pinned controls as saved: their ids, comma-separated; the default ones for none. A control the app did not
// have when they were saved (`known`, saved the same way; pins saved without it knew all but Scene) is pinned if it
// is by default.
std::vector<QuickControl> pinned_controls(const std::optional<std::string>& saved,
                                          const std::optional<std::string>& known);
std::string saved_controls(const std::vector<QuickControl>& pinned);

// The camera presets in the order they are shown, which camera1...camera6 choose (JM_CAMERA_*)
const std::vector<int>& camera_presets();
const char* camera_title(int preset);
