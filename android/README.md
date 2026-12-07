# WishIoT MicroBlocks Android IDE

This directory contains the Android host for the existing MicroBlocks editor.
It currently embeds the browser editor in a WebView and provides a native BLE
bridge for communicating with the ESP32. The existing MicroBlocks source and
compiler remain outside this directory.

The Android project is intentionally isolated so the WebView editor can later
be replaced by a native Kotlin block editor without changing the Activity or
BLE boundary.

## Toolchain

The project is configured for:

- JDK 25. Set `JAVA_HOME` to the JDK 25 installation used by Gradle.
- Android SDK Platform 35.
- Android SDK Build-Tools 35.x.
- Android SDK Platform-Tools, including `adb`.
- Android Gradle Plugin 9.0.1, downloaded by Gradle.
- Gradle 9.1, provided by the checked-in Gradle wrapper.

Android Studio is optional. It is useful for installing the SDK packages,
opening the project, viewing Logcat, and debugging on a device. A command-line
installation is sufficient for building and installing the APK.

The Android project has no external runtime library dependencies in its
`dependencies` block; it uses Android framework APIs and the checked-in
MicroBlocks WebView assets.

### Android Studio installation

Install the latest Android Studio and, in SDK Manager, install:

1. Android SDK Platform 35
2. Android SDK Build-Tools 35.x
3. Android SDK Platform-Tools
4. Android SDK Command-line Tools (latest), if command-line SDK management is
   desired

The SDK location is normally shown by Android Studio under SDK Manager. The
command-line tools use that location through `ANDROID_SDK_ROOT`.

### Command-line installation

After installing the Android SDK Command-line Tools, set the SDK environment
variables. Adjust the path for the local machine:

```bash
export ANDROID_SDK_ROOT="$HOME/Android/Sdk"
export PATH="$ANDROID_SDK_ROOT/platform-tools:$ANDROID_SDK_ROOT/cmdline-tools/latest/bin:$PATH"
export JAVA_HOME="/path/to/jdk-25"
```

Install the required SDK packages:

```bash
sdkmanager "platform-tools" "platforms;android-35" "build-tools;35.0.0"
yes | sdkmanager --licenses
```

If the installed Build-Tools revision is a newer 35.x release, it can be used
instead of `35.0.0`.

## Source layout

Important files and directories are:

```text
smallvm/
├── android/
│   ├── app/src/main/java/org/wishiot/microblocks/
│   │   ├── MainActivity.kt              # Android entry point and permissions
│   │   ├── EditorEngine.kt               # Replaceable editor interface
│   │   ├── WebViewEditorEngine.kt        # Current WebView implementation
│   │   └── AndroidBleBridge.kt            # Native BLE/WebView bridge
│   ├── app/src/main/assets/
│   │   ├── android-ble.js                # navigator.bluetooth WebView shim
│   │   └── microblocks/                  # Synchronized browser IDE assets
│   ├── app/build.gradle.kts
│   └── gradlew                            # Gradle wrapper entry point
├── android-tools/
│   └── sync-microblocks-assets.sh         # Copies browser assets into APK
├── chromeApp/emscripten/                  # MicroBlocks browser build inputs
└── chromeApp/webapp/                      # Generated browser IDE assets
```

Do not edit generated files under `android/app/src/main/assets/microblocks/`
directly. Update the MicroBlocks browser build, then synchronize the assets.

## Build the APK

From the `smallvm` repository root:

```bash
cd android
./gradlew assembleDebug
```

The debug APK is written to:

```text
android/app/build/outputs/apk/debug/app-debug.apk
```

The first build may download the Gradle distribution and Android Gradle Plugin.
Those downloads are build dependencies, not runtime libraries included in the
APK.

## Update the embedded MicroBlocks IDE

When the MicroBlocks browser IDE changes, rebuild its generated assets first,
then copy them into the Android project:

```bash
cd chromeApp/emscripten
# Run the normal MicroBlocks browser build here.

cd ../..
./android-tools/sync-microblocks-assets.sh
cd android
./gradlew assembleDebug
```

The Android integration code is kept in `android/` and `android-tools/`; no
patch is applied to the main MicroBlocks source tree.

## Install and run with adb

Enable Developer options and USB debugging on an Android device, connect it,
and verify that it is visible:

```bash
adb devices
```

Install or update the debug APK:

```bash
adb install -r app/build/outputs/apk/debug/app-debug.apk
adb shell am start -n org.wishiot.microblocks/.MainActivity
```

The app requires Android 8.0/API 26 or newer. Android 12/API 31 or newer also
requires the runtime Bluetooth permissions requested by the app. BLE testing
should be done on a physical device; an emulator normally cannot reproduce
the ESP32 BLE workflow.

## Debugging

### Android Studio

1. Open the `android/` directory as an existing Android Studio project.
2. Let Gradle sync finish.
3. Connect a USB-debuggable Android device.
4. Select the `app` configuration and run it.
5. Use the Logcat tool window and filter by `MicroBlocksWebView` or
   `BluetoothGatt`.

If Android Studio selects a different JDK, configure Gradle to use the JDK 25
installation, or build from a terminal with `JAVA_HOME` explicitly set.

### Command line logs

Clear old logs and watch the app and Bluetooth stack:

```bash
adb logcat -c
adb logcat -s MicroBlocksWebView BluetoothGatt AndroidRuntime
```

Useful messages include BLE scan failures, permission errors, connection state
changes, service discovery, writes, and MicroBlocks download errors.

For WebView JavaScript console errors, filter for `MicroBlocksWebView`. The
app maps the local editor to `https://microblocks.local/`, so messages may show
that origin in their source location.

## Common checks

- If Gradle cannot find the SDK, set `ANDROID_SDK_ROOT` or open the project in
  Android Studio once so it can create `android/local.properties`.
- If BLE scanning fails, grant Nearby devices permission to the app and ensure
  Bluetooth is enabled.
- If the editor loads but Web Bluetooth is unavailable, verify that this APK's
  native BLE bridge is installed; the app does not depend on Chrome's Web
  Serial implementation.
- If the embedded editor is stale, rerun
  `android-tools/sync-microblocks-assets.sh` and rebuild the APK.
