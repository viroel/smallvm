# WishIoT MicroBlocks Android IDE

This is the Android host for the existing MicroBlocks editor. The editor and
compiler remain in the normal `smallvm` directories; this directory owns only
the Android application and its replaceable editor boundary.

The build uses Android Gradle Plugin 9.0.1, Gradle 9.1, and JDK 25. AGP 9
provides built-in Kotlin support, so the project does not apply a separate
Kotlin Android Gradle plugin.

## Current phase

Milestone 1 starts with a WebView editor engine. A future native Kotlin block
editor can implement `EditorEngine` without changing the Activity, BLE layer,
or project-storage layer.

## Build assets

Build the browser IDE from `chromeApp/emscripten`, then run:

```bash
./android-tools/sync-microblocks-assets.sh
```

The Android host intentionally does not apply patches to MicroBlocks source.
Any future integration code must be committed as an isolated change with a
clear Android integration boundary.
