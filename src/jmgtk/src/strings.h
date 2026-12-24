// Every user-facing string, as the Apple apps word it (their keys in comments). tr() translates through
// gettext (po/); trc() for an English string that two places translate differently.
#pragma once

#include <glib.h>

#include <string>
#include <utility>
#include <vector>

#include "config.h"

inline const char* tr(const char* text) { return g_dgettext(GETTEXT_PACKAGE, text); }
inline const char* trc(const char* context, const char* text) { return g_dpgettext2(GETTEXT_PACKAGE, context, text); }

namespace str {

// quickbar.*
inline const char* category() { return tr("Category"); }
inline const char* pattern() { return tr("Pattern"); }
inline const char* speed() { return tr("Speed"); }
inline const char* objects() { return tr("Objects"); }
inline const char* scene() { return tr("Scene"); }
inline const char* view() { return tr("View"); }
inline const char* more() { return tr("More"); }
inline const char* space() { return tr("Space"); }
inline const char* helpHint() { return tr("Press ? for shortcuts"); }
inline const char* paused() { return tr("Paused"); }
inline const char* play() { return tr("Play"); }

// commands.*
inline const char* patternBrowser() { return tr("Pattern browser"); }
inline const char* siteswapEntry() { return tr("Enter a siteswap"); }
inline const char* previousPattern() { return tr("Previous pattern"); }
inline const char* nextPattern() { return tr("Next pattern"); }
inline const char* previousCategory() { return tr("Previous category"); }
inline const char* nextCategory() { return tr("Next category"); }
inline const char* randomize() { return tr("Random pattern"); }
// The quick bar's on/off control, which the randomize command does not mirror
inline const char* randomizeControl() { return tr("Randomize"); }
inline const char* pause() { return tr("Pause or play"); }
inline const char* nextThrow() { return tr("Next throw"); }
inline const char* nextFrame() { return tr("Next frame"); }
inline const char* slower() { return tr("Slower"); }
inline const char* faster() { return tr("Faster"); }
inline const char* baseSpeed() { return tr("Base speed (1×)"); }
inline const char* nextObject() { return tr("Next object type"); }
inline const char* camera1() { return tr("Camera: left"); }
inline const char* camera2() { return tr("Camera: front"); }
inline const char* camera3() { return tr("Camera: right"); }
inline const char* camera4() { return tr("Camera: high"); }
inline const char* camera5() { return tr("Camera: back"); }
inline const char* camera6() { return tr("Camera: top"); }
inline const char* zoomIn() { return tr("Zoom in"); }
inline const char* zoomOut() { return tr("Zoom out"); }
inline const char* zoomReset() { return tr("Reset zoom"); }
inline const char* autoRotate() { return tr("Auto-rotate"); }
inline const char* nextCameraMotion() { return tr("Camera: next motion"); }
inline const char* follow() { return tr("Camera: follow the next juggler"); }
inline const char* fullScreen() { return tr("Full screen"); }
inline const char* info() { return tr("Pattern info"); }
inline const char* share() { return tr("Share"); }
inline const char* nextDiagram() { return tr("Next diagram"); }
inline const char* siteswapOverlay() { return tr("Siteswap on screen"); }
inline const char* help() { return tr("Shortcuts and controls"); }

// commandGroups.*
inline const char* groupPatterns() { return tr("Patterns"); }
inline const char* groupPlayback() { return tr("Playback"); }
inline const char* groupView() { return tr("View"); }
inline const char* groupPanels() { return tr("Panels"); }

// camera.*
inline const char* cameraLeft() { return tr("Left"); }
inline const char* cameraFront() { return tr("Front"); }
inline const char* cameraRight() { return tr("Right"); }
inline const char* cameraHigh() { return tr("High"); }
inline const char* cameraBack() { return tr("Back"); }
inline const char* cameraTop() { return tr("Top"); }
inline const char* cameraMotion() { return tr("Camera motion"); }
inline const char* cameraFollow() { return tr("Follow"); }

// menu.*
inline const char* mode() { return tr("Mode"); }
inline const char* engine() { return tr("Engine"); }
inline const char* trails() { return tr("Trails"); }
inline const char* floor() { return tr("Floor"); }
inline const char* hands() { return tr("Hands"); }
inline const char* body() { return tr("Juggler"); }
inline const char* objectColors() { return tr("Object colors"); }
inline const char* stage() { return tr("Stage"); }
inline const char* objectLookBalls() { return tr("Ball style"); }
inline const char* objectLookClubs() { return tr("Club style"); }
inline const char* objectLookRings() { return tr("Ring style"); }
inline const char* objectDecoration() { return tr("Decoration"); }
inline const char* engineJuggleMaster() { return tr("JuggleMaster"); }
inline const char* engineJuggleSaver() { return tr("JuggleSaver"); }
// menu.engineOnly: "%s only", the engine's name
inline std::string engineOnly(const std::string& engine) {
  std::string text = tr("%s only");
  const auto at = text.find("%s");
  return at == std::string::npos ? text : text.replace(at, 2, engine);
}

// info.*
inline const char* infoTitle() { return tr("Pattern info"); }
inline const char* infoCategory() { return tr("Category"); }
inline const char* infoCredits() { return tr("Credits"); }
inline const char* infoEngine() { return tr("Engine"); }
inline const char* infoObjects() { return tr("Objects"); }
inline const char* infoJugglers() { return tr("Jugglers"); }
inline const char* infoRatios() { return tr("Height / dwell ratio"); }
inline const char* infoSite() { return tr("Site"); }
inline const char* infoShownSite() { return tr("On screen"); }
inline const char* infoJuggledSite() { return tr("Juggled as"); }
inline const char* infoStyle() { return tr("Style"); }
inline const char* infoStyleData() { return tr("Style data"); }

// The menu (menu.*)
inline const char* menu() { return tr("Menu"); }
inline const char* settings() { return tr("Settings"); }
// about.about
inline const char* about() { return tr("About"); }
inline const char* style() { return tr("Style"); }
inline const char* styleAsWritten() { return tr("As written"); }
inline const char* engineFixed() { return tr("Can't switch for this pattern"); }
inline const char* recent() { return tr("Recent"); }
inline const char* searchPlaceholder() { return tr("Search patterns…"); }
inline const char* searchNoResults() { return tr("No patterns match."); }
// menu.searchTruncated: "Showing first %1$lld of %2$lld matches."
inline std::string searchTruncated(int shown, int all) {
  std::string text = tr("Showing first %1 of %2 matches.");
  for (const auto& [mark, value] : {std::pair<const char*, int>{"%1", shown}, {"%2", all}}) {
    if (const auto at = text.find(mark); at != std::string::npos) text.replace(at, 2, std::to_string(value));
  }
  return text;
}
inline const char* patternsLoadError() { return tr("Failed to load patterns."); }
inline const char* patternsSelectCategory() { return tr("Select category"); }
inline const char* patternsSelectPattern() { return tr("Select pattern"); }
inline const char* patternsNoCategory() { return tr("Select a category"); }
inline const char* notationTitle() { return tr("Siteswap notation"); }
inline const std::vector<std::pair<const char*, const char*>>& notationRows() {
  static const std::vector<std::pair<const char*, const char*>> rows = {
      {nullptr, tr("Basics")},
      {"531", tr("Each number counts beats until the object lands.")},
      {"0 · 2", tr("Empty hand · Hold an object")},
      {"[33]", tr("Throw two objects from one hand at once.")},
      {"(4,4)", tr("Throw from both hands at once.")},
      {"(4x,4x)", tr("An x sends the throw to the other hand.")},
      {nullptr, tr("Objects and throws")},
      {"3b · 3c · 3r", tr("Ball · Club · Ring")},
      {"5c*2", tr("A club with two spins.")},
      {"3r!", tr("Pancake flip. Catch the ring flat.")},
      {"4B · 4BB", tr("One bounce · Two bounces")},
      {nullptr, trc("notation", "Passing")},
      {"J2:966", tr("Two jugglers share one siteswap.")},
      {"J3:8", tr("Three jugglers share one siteswap.")},
      {"3p 3", tr("Pass, then throw to yourself.")},
      {"4.5p 3 3", tr("A 4½-beat pass, then two throws to yourself.")},
      {"<3p 3 3|3p 3 3>", tr("Use | between jugglers’ sequences.")},
  };
  return rows;
}
inline const char* enterSiteswap() { return tr("Enter Siteswap"); }
inline const char* siteswapPlaceholder() { return tr("e.g., 3, 441, 534"); }
inline const char* filterJm() { return tr("JM"); }
inline const char* filterJs() { return tr("JS"); }
// menu.tabSite
inline const char* siteswap() { return tr("Siteswap"); }
inline const char* favorite() { return tr("Favorite"); }
inline const char* unfavorite() { return tr("Unfavorite"); }
inline const char* remove() { return tr("Remove"); }

// generator.*
inline const char* generatorTitle() { return tr("Generator"); }
inline const char* generatorKind() { return tr("Kind"); }
inline const char* generatorAsync() { return tr("Vanilla"); }
inline const char* generatorSync() { return tr("Sync"); }
inline const char* generatorPassing() { return tr("Passing"); }
inline const char* generatorObjects() { return tr("Objects"); }
inline const char* generatorPeriod() { return tr("Period up to"); }
inline const char* generatorMaxThrow() { return tr("Highest throw"); }
inline const char* generatorMultiplex() { return tr("Multiplex"); }
inline const char* generatorOff() { return tr("Off"); }
inline const char* generatorMultiplexTwo() { return tr("2 at once"); }
inline const char* generatorBounce() { return tr("Bounce"); }
inline const char* generatorLift() { return tr("Lift"); }
inline const char* generatorForce() { return tr("Force"); }
inline const char* generatorBounceHint() { return tr("Every throw of 3 or more bounces"); }
inline const char* generatorPrime() { return tr("Prime only"); }
inline const char* generatorPrimeHint() { return tr("No repeated state"); }
inline const char* generatorGround() { return tr("Ground state only"); }
inline const char* generatorGroundHint() { return tr("Starts from a cascade"); }
inline const char* generatorNo0() { return tr("No empty hands (0)"); }
inline const char* generatorNo2() { return tr("No holds (2)"); }
inline const char* generatorExcited() { return tr("excited"); }
inline const char* generatorExcitedHint() { return tr("Needs a transition in"); }
// generator.none, .timedOut, .countOne, .count, .first: what the list holds
inline std::string generatorCount(size_t count, bool more) {
  if (count == 0) return more ? tr("Nothing found in time") : tr("No patterns");
  std::string text = more ? tr("The first %d patterns")
                          : g_dngettext(GETTEXT_PACKAGE, "%d pattern", "%d patterns", static_cast<unsigned long>(count));
  if (const auto at = text.find("%d"); at != std::string::npos) text.replace(at, 2, std::to_string(count));
  return text;
}

// quickbar.edit, .editHint, .done
inline const char* editQuickBar() { return tr("Edit quick bar"); }
inline const char* editQuickBarHint() { return tr("Unchecked go under More"); }
inline const char* done() { return tr("Done"); }

// The header bar's main menu (the GTK app's own)
inline const char* mainMenu() { return tr("Main menu"); }
// menu.close
inline const char* close() { return tr("Close"); }

// The share sheet (share.*, sheet.*)
inline const char* copyLink() { return tr("Copy link"); }
inline const char* copied() { return tr("Copied!"); }
inline const char* scanHint() { return tr("Scan to open on another device"); }
inline const char* sheetTitle() { return tr("Pattern sheet"); }
inline const char* print() { return tr("Print"); }
inline const char* sheetStart() { return tr("Start (L|R)"); }
inline const char* sheetThrows() { return tr("Throws"); }
inline const char* sheetWords() { return tr("Words"); }
inline const char* sheetCrossing() { return tr("crossing pass"); }
inline const char* sheetStraight() { return tr("straight pass"); }
inline const char* sheetRightHand() { return tr("the right hand"); }
inline const char* sheetLeftHand() { return tr("the left hand"); }
inline const char* sheetBothHands() { return tr("both hands"); }

// Replaces %1, %2, ... in a translated text with the values
inline std::string filled(const char* text, const std::vector<std::string>& values) {
  std::string result = text;
  for (size_t i = 0; i < values.size(); ++i) {
    const std::string mark = "%" + std::to_string(i + 1);
    if (const auto at = result.find(mark); at != std::string::npos) result.replace(at, mark.size(), values[i]);
  }
  return result;
}
// sheet.objectsOne, sheet.objects
inline std::string sheetObjects(int count) {
  return count == 1 ? tr("1 object") : filled(tr("%1 objects"), {std::to_string(count)});
}
// sheet.jugglers, sheet.period
inline std::string sheetJugglers(int count) { return filled(tr("%1 jugglers"), {std::to_string(count)}); }
inline std::string sheetPeriod(int period) { return filled(tr("period %1"), {std::to_string(period)}); }
// sheet.startSolo: "Start with the right hand"
inline std::string sheetStartSolo(const std::string& hand) { return filled(tr("Start with %1"), {hand}); }
// sheet.startsOne, sheet.startsMany: "A starts with the right hand", "A and B start with both hands"
inline std::string sheetStarts(const std::string& who, bool many, const std::string& hand) {
  return filled(many ? tr("%1 start with %2") : tr("%1 starts with %2"), {who, hand});
}
// sheet.and: "A, B and C"
inline std::string sheetAnd(const std::string& list, const std::string& last) {
  return filled(tr("%1 and %2"), {list, last});
}
// sheet.word.*: what a passers' word means; nullptr for another word
inline const char* sheetWord(const std::string& word) {
  if (word == "zip") return tr("hand it straight across to your other hand");
  if (word == "flip") return tr("a low throw back to the same hand, or a hold");
  if (word == "zap") return tr("a fast, low pass");
  if (word == "self") return tr("a normal throw to yourself");
  if (word == "single") return tr("a pass with one spin");
  if (word == "heff") return tr("a high throw to the same hand, with two spins");
  if (word == "double") return tr("a pass with two spins");
  if (word == "trelf") return tr("a throw to yourself with three spins");
  if (word == "triple") return tr("a pass with three spins");
  return nullptr;
}

// The settings (menu.*)
inline const char* settingSpeed() { return trc("setting", "Speed"); }
inline const char* fixEngine() { return tr("Juggling Engine"); }
inline const char* showSiteswap() { return tr("Show Siteswap"); }
inline const char* diagram() { return tr("Diagram"); }
inline const char* diagramColors() { return tr("Diagram colors"); }
inline const char* diagramSide() { return tr("Diagram position"); }
inline const char* shadows() { return tr("Shadows"); }
inline const char* colorJugglers() { return tr("Color-coded jugglers"); }
inline const char* on() { return tr("On"); }
inline const char* off() { return tr("Off"); }
inline const char* feedWidth() { return tr("Feed width"); }
inline const char* randomizeInterval() { return tr("Randomize every"); }
inline const char* randomizeIntervalHint() { return tr("Time per pattern in Randomize"); }
inline const char* experimental() { return tr("Experimental"); }
inline const char* smoothChanges() { return tr("Pattern transitions"); }
inline const char* smoothChangesHint() { return tr("Blend into the next pattern"); }
inline const char* bodyAutoHint() { return tr("Auto shows the full body for bounces and in Hall, Theatre and Park"); }
inline const char* shadowsAutoHint() {
  return tr("Auto shows shadows for bounces and in Hall, Theatre and Park when the floor is visible. Night has no shadows.");
}
inline const char* sceneAutoHint() { return tr("Auto shows the floor for bounces and in Hall, Theatre and Park"); }
inline const char* trailsAirHint() { return tr("Dotted flight path"); }
inline const char* trailsFullHint() { return tr("Through the hands too"); }
inline const char* objectColorThrowHint() { return tr("Colored by next throw"); }
inline const char* objectColorThrowerHint() { return tr("Colored by hand or juggler"); }
// menu.stage*Hint (Plain has Studio's, as on the Mac); nullptr for a stage without one
inline const char* stageHint(const std::string& stage) {
  if (stage == "plain") return tr("Black background (3D)");
  if (stage == "studio") return tr("Backdrop and spotlight (3D)");
  if (stage == "night") return tr("Glowing objects (3D)");
  if (stage == "hall") return tr("Sports hall with a basketball court (3D)");
  if (stage == "theatre") return tr("Wooden stage and curtain (3D)");
  if (stage == "park") return tr("Grass, trees and drifting clouds (3D)");
  return nullptr;
}

// about.*
inline const char* aboutApp() { return tr("About JuggleMaster"); }
inline const char* aboutTagline() {
  return tr("A 3D juggling simulator with full vanilla, sync and multiplex siteswap support as well as passing and "
            "bounce pattern support. Full support for Prechac notation for passing as well as ladder and causal "
            "diagrams for any pattern.");
}
inline const char* aboutAuthors() { return tr("Authors"); }
inline const char* aboutRoleJmlib() {
  return tr("jmlib, the OpenGL ES rewrite with shaders, the expanded juggling engine, the web and Apple versions, "
            "JMPalm and JMPocket");
}
inline const char* aboutRoleJuggleMaster() { return tr("Original JuggleMaster (DOS, 1995–1996) and JuggleMaster Java"); }
inline const char* aboutRoleJuggleSaver() { return tr("JuggleSaver and Juggler3D, the 3D engine"); }
inline const char* aboutRoleJmdlx() { return tr("JMDlx (wxWidgets), AAJM and additions to jmlib"); }
inline const char* aboutContributors() { return tr("Contributors"); }
inline const char* aboutContributorsNote() { return tr("Code, ideas and help for jmlib, JMDlx and the earlier versions"); }
inline const char* aboutPatterns() { return tr("Patterns"); }
inline const char* aboutJmLibrary() { return tr("JuggleMaster library, started by Ken Matsuoka, with patterns by"); }
inline const char* aboutJsLibrary() { return tr("JuggleSaver library, compiled by Isaac Orr (1999), with patterns by"); }
inline const char* aboutPassingPatterns() { return tr("Passing and synchronous JuggleSaver patterns (2026) by"); }
inline const char* aboutPassingSources() { return tr("Passing patterns from, or based on,"); }
inline const char* aboutPassingSourcesNote() {
  return tr("They are written in our notation, and where the jugglers move, their places and moves are taken from "
            "the books' diagrams.");
}
inline const char* aboutCopyright() { return tr("Copyright"); }
inline const char* aboutCopyrightApps() { return tr("Web and Apple versions"); }
inline const char* aboutCopyrightPatterns() { return tr("Patterns compiled by Isaac Orr"); }
inline const char* aboutLicense() {
  return tr("The JuggleMaster library (jmlib) is distributed under the Modified BSD License.");
}
inline const char* aboutLibraryFiles() { return tr("Pattern library files"); }
inline const char* aboutLibraryFilesNote() {
  return tr("The library in the classic file formats, and the original files it was made from");
}
inline const char* aboutExportJm() { return tr("Export as JuggleMaster"); }
inline const char* aboutExportJs() { return tr("Export as JuggleSaver"); }
inline const char* aboutOriginalJm() { return tr("Original JuggleMaster library"); }
inline const char* aboutOriginalJs() { return tr("Original JuggleSaver library"); }
// The GTK app's own: a library file that could not be saved
inline const char* aboutSaveFailed() { return tr("Could not save the file"); }

// history.*: the Details text
inline const char* historyTitle() { return tr("Details"); }
inline const char* historyProjectPage() { return tr("Official Project Page"); }
inline const char* historyWebVersion() { return tr("Web version"); }
inline const char* historyEnhancements() { return tr("Major enhancements"); }
// history.p1 … p12
inline std::vector<const char*> historyParagraphs() {
  return {
      tr("JuggleMaster is a 3D siteswap simulator based on two separate juggling engines."),
      tr("The first is the original JuggleMaster engine, which started out as a DOS program and was created by Ken "
         "Matsuoka in the mid-90s. It is one of the earliest publicly available juggling simulators. It had support "
         "for vanilla, sync and multiplex siteswap from the start."),
      tr("This was the basis for the first version of jmlib, which is the portable C++ library everything here is "
         "built on top of."),
      tr("The JuggleMaster engine is based on integer math and is optimized to run quickly on the computers of its "
         "time."),
      tr("Later on, in the mid-2000s came JuggleSaver, which was a 3D juggling screensaver for Windows. The "
         "JuggleSaver engine is 3D, and it supported balls, clubs and rings with styling that let you control spin "
         "and orientation of the objects. A Linux screensaver version of this was also published as Juggler3D. "
         "JuggleSaver could only support vanilla siteswaps."),
      tr("The Juggler3D source code was added to jmlib as an additional engine. The same 3D engine was then used to "
         "render JuggleMaster patterns in 3D with balls, clubs or rings."),
      tr("A separate JavaScript port was also created (jmlib-js), but it stayed JuggleMaster and 2D only."),
      tr("Except for a few improvements to the JavaScript version, the project has been mostly idle for 20 years."),
      tr("In 2025, I started tinkering with it again, and ended up enhancing and adding many features."),
      tr("It now runs fully in browser via WebAssembly, and there are new native ports for Apple platforms (macOS, "
         "iPhone, iPad as well as tvOS for Apple TV. Note that I do not have the resources to actually publish these "
         "on the App Store at this time). There is also a Terminal UI version (inspired by the original aajm, created "
         "by Gary Briggs)."),
      tr("The JuggleSaver 3D engine is still the base: It has been ported to OpenGL ES to allow it to run via "
         "WebAssembly as well as on the Apple platforms. Other native ports can be built on this."),
      tr("The JuggleSaver engine is the most flexible one as it is fully 3D, so new features will mostly be built on "
         "top of this engine, but JuggleMaster support will stay. The pattern library is now one combined library "
         "with the engine switching dynamically."),
  };
}
// history.e1 … e8
inline std::vector<const char*> historyEnhancementItems() {
  return {
      tr("The JuggleSaver engine now fully supports sync and multiplex siteswap"),
      tr("Support for passing patterns (including Prechac notation)"),
      tr("Support for bouncing patterns"),
      tr("Support for behind the back throws"),
      tr("Support for ladder and causal diagrams"),
      tr("Streamlined pattern library with search"),
      tr("New object variants"),
      tr("Siteswap generator for solo and passing patterns"),
  };
}

// The title of a setting's choice (jm_state_schema's choices), or nullptr for one without a title
inline const char* choiceTitle(const std::string& setting, const std::string& value) {
  if (setting == "floor" || setting == "shadows" || setting == "body") {
    if (value == "auto") return tr("Auto");
    if (value == "on") return tr("On");
    if (value == "off") return tr("Off");
    if (value == "torso") return tr("Torso");
    if (value == "full") return tr("Full body");
  } else if (setting == "objectColoring") {
    if (value == "object") return tr("Per object");
    if (value == "throw") return tr("By throw");
    if (value == "thrower") return tr("Origin");
  } else if (setting == "stage") {
    if (value == "plain") return tr("Plain");
    if (value == "studio") return tr("Studio");
    if (value == "night") return tr("Night");
    if (value == "hall") return tr("Hall");
    if (value == "theatre") return tr("Theatre");
    if (value == "park") return tr("Park");
  } else if (setting == "trails") {
    if (value == "off") return tr("Off");
    if (value == "air") return tr("In the air");
    if (value == "full") return tr("Full path");
  } else if (setting == "mode") {
    if (value == "2d") return tr("2D");
    if (value == "3d") return tr("3D");
  } else if (setting == "object") {
    if (value.empty()) return tr("Mixed");
    if (value == "ball") return tr("Balls");
    if (value == "club") return tr("Clubs");
    if (value == "ring") return tr("Rings");
  } else if (setting == "ballStyle" || setting == "clubStyle" || setting == "ringStyle") {
    if (value == "random") return tr("Random");
    if (value == "solid") return tr("Solid");
    if (value == "beanbag") return tr("Beanbag");
    if (value == "stage") return tr("Stage");
    if (value == "silicone") return tr("Silicone");
    if (value == "standard") return tr("Standard");
    if (value == "slim") return tr("Slim");
    if (value == "fish") return tr("Fish");
    if (value == "two-tone") return tr("Two-tone");
  } else if (setting == "fixedEngine") {
    if (value.empty()) return tr("Pattern's set engine");
    if (value == "js") return tr("Force to JuggleSaver");
    if (value == "jm") return tr("Force to JuggleMaster");
  } else if (setting == "diagram") {
    if (value.empty()) return tr("Off");
    if (value == "ladder") return tr("Ladder");
    if (value == "causal") return tr("Causal");
  } else if (setting == "diagramColoring") {
    if (value == "plain") return trc("diagram colors", "Plain");
    if (value == "throw") return tr("By throw");
    if (value == "object") return tr("By object");
  } else if (setting == "diagramSide") {
    if (value == "bottom") return tr("Bottom");
    if (value == "left") return tr("Left");
    if (value == "right") return tr("Right");
  } else if (setting == "camera") {
    if (value == "still") return tr("Still");
    if (value == "rotate") return tr("Rotate");
    if (value == "glide") return tr("Glide");
    if (value == "sweep") return tr("Sweep");
    if (value == "zoom") return tr("Zoom");
    if (value == "random") return tr("Random");
  } else if (setting == "follow") {
    if (value == "off") return tr("Off");
    if (value == "all") return tr("All");
    // a juggler by their letter
    static const char* const kJugglers[] = {"A", "B", "C", "D", "E", "F", "G", "H"};
    if (value.size() == 1 && value[0] >= 'a' && value[0] <= 'h') return kJugglers[value[0] - 'a'];
  } else if (setting == "decoration") {
    if (value == "standard") return tr("Standard");
    if (value == "white-handle") return tr("White handle");
    if (value == "stripes") return tr("Stripes");
    if (value == "bands") return tr("Bands");
    if (value == "single") return tr("Single colour");
    if (value == "spiral") return tr("Spiral");
    if (value == "glitter") return tr("Glitter");
    if (value == "random") return tr("Random");
  }
  return nullptr;
}

}  // namespace str
