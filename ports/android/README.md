# Android

Runs on Android 8.0 and later, on 64-bit (arm64-v8a) and 32-bit (armeabi-v7a)
ARM devices. One APK contains both.

## Playing

1. Install the APK and start the app.
2. Select your ROM. The game data is extracted once, after that the ROM is no
   longer needed.
3. Press the launch button.

The controls appear on the screen. **≡** opens the save states and **»** is
turbo while you hold it. Controllers work as soon as they are connected and hide
the touch controls. The back gesture asks before it quits the game.

Saves, settings and MSU-1 packs are listed as **Lufia II Recompiled** in the
system's file manager. To copy a save from or to the PC, close the game and
exchange `saves/save.srm`. MSU-1 packs go to `msu`.

RetroAchievements, HD Mode 7 and shader presets are only in the desktop version
for now.

## Building

Requires the Android SDK (platform 36, build tools 36.0.0), NDK 28.2.13676358,
JDK 17 or later, Gradle 8.13, CMake 3.24 or later, Ninja and Python 3. The ROM is
not needed.

```bash
export ANDROID_HOME=/path/to/sdk
export LUFIA2_KEYSTORE=/path/to/key.jks LUFIA2_KEYSTORE_PASSWORD=... LUFIA2_KEY_ALIAS=...
ports/android/build.sh
```

The APK is in `build/android`. It is unsigned if `LUFIA2_KEYSTORE` is not set.
Arguments are passed to CMake.
