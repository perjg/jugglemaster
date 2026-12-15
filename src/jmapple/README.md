# jmapple

A native SwiftUI version of JuggleMaster / JuggleSaver.

It includes the following versions:
* macOS (desktop)
* iPhone
* iPad (experimental)
* Apple TV
* macOS screensaver

Requirements: Xcode, XcodeGen (`brew install xcodegen`), and `swift format` for linting. Minimum OS:
iOS/iPadOS 18, tvOS 18, macOS 15.

## Layout

```
project.yml   XcodeGen spec; JuggleMaster.xcodeproj is generated (make project), not committed
JMKit/        Swift package, no engine: the shared core (JMCore, a link to src/jmlib/core) and its Swift
              side: pattern library, recents, AppState (URL links), shuffler
JugglerKit/   framework: Engine (C API wrapper), JugglerModel, GL hosting, shared views, strings
App/          iPhone, iPad and Mac app
TV/           Apple TV app
Saver/        macOS screensaver
AppUITests/ TVUITests/ MacUITests/
Resources/    InfoPlist strings, privacy manifest
scripts/      xcodebuild output filter, string catalog helper, icons
```

The pattern files are taken from `data/`, not copied. jmlib keeps renderer state in file-level statics,
so there is one engine per process.

## Commands

```bash
make help
make project                                     # regenerate the Xcode project
make build                                       # tvOS, iOS, macOS and the screensaver
make build-mac | build-ios | build-tv | build-saver
make run-mac                                     # build and run the Mac app
make test                                        # kit, mac, mac-ui, tv, ios, ipad
make test-kit                                    # JMKit only (swift test, fast)
make lint | format
make install-saver                               # to ~/Library/Screen Savers
make install-tv TV_DEVICE=<udid>                 # build, install and launch on an Apple TV
```

Simulators are picked automatically; override them with `TV_SIM`, `IOS_SIM` and `IPAD_SIM`.
