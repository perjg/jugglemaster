# jmandroid

A native Android version of JuggleMaster / JuggleSaver, in Kotlin with Jetpack Compose and Material 3.

It runs on phones and tablets with Android 8.0 or later and OpenGL ES 3.

## Build and run

Needs a JDK (17 or later) and the Android SDK with the platform, the NDK and CMake that `app/build.gradle.kts`
names. On macOS:

```bash
brew install openjdk@21
export JAVA_HOME=/opt/homebrew/opt/openjdk@21/libexec/openjdk.jdk/Contents/Home
export ANDROID_HOME=$HOME/Library/Android/sdk
sdkmanager "platform-tools" "emulator" "platforms;android-37.2" "build-tools;36.0.0" \
  "ndk;29.0.14206865" "cmake;3.31.6"
```

Android Studio is not needed. With a device connected, or an emulator running (`emulator -avd <name>`):

```bash
cd src/jmandroid
./gradlew installDebug
adb shell am start -n net.jugglemaster.android/net.jugglemaster.MainActivity
```

The APK is `app/build/outputs/apk/debug/app-debug.apk`.

## Use

It works like the web and iPhone apps. The menu is a sheet from the bottom, or a panel at the side on a phone
held sideways and on a tablet. Drag on the juggler to turn the camera, drag with two fingers to move it, pinch
to zoom, double-tap for auto-rotate. With a keyboard, `?` lists the keys.

A `jugglemaster://` link opens its pattern and settings:

```bash
adb shell "am start -a android.intent.action.VIEW -d 'jugglemaster://?pattern=531&stage=park'"
```

## Develop

```bash
./gradlew lint                        # warnings are errors
./gradlew connectedDebugAndroidTest   # on the device or emulator connected; resets the app's state there
scripts/strings.py                    # writes strings.xml (en, nb) from the Apple apps' string catalog
```
