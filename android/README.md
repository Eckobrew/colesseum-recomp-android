# Android port

Build for Android 9+ (API 28), ARM64 (`arm64-v8a`), targeting API 35.
The standalone host uses GXRuntime, Aurora/Dawn and SDL 3.4.10. It does not
build Dolphin's desktop runner.

## Build on dev-builder

Requirements: Android SDK/platform and Build Tools 35, NDK 27.2.12479018,
CMake 3.31.6, Ninja, Java 17+ (Java 21 is installed), Python 3, Git, and network
access for pinned upstream dependencies and the Gradle wrapper.

```sh
cd /home/user/projects/pokemon-colleseum-recomp
./scripts/build-android.sh
# With your own original USA GC6E01 ISO:
./scripts/build-android.sh --iso /absolute/path/to/GC6E01.iso
```

The default build parallelism is 2 and game-module IPO is off. Game-module
and native-host compilers/linkers have a 2 GiB address-space limit (1.5 GiB when requesting three
or more jobs), debug information is disabled, and module parallelism is reduced
further when available memory requires it. Three jobs therefore have a combined
compiler address-space ceiling of 4.5 GiB. Override with
`--jobs N` and optionally `--ipo`. `ANDROID_HOME` and `ANDROID_NDK_HOME` can
point to an alternative SDK and NDK installation.

Output: `android/app/build/outputs/apk/debug/app-debug.apk`.
The script builds Linux setup tools and the native Android host with CMake,
stages SDL Java from that exact fetched release, packages the native libraries
and optionally the disc with Gradle, and checks the APK signature, architecture, dependencies and JNI
exports. Direct Gradle externalNativeBuild integration is also configured;
run the helper first to stage the patched SDL Java files.

An initial build without a disc produces a host APK with a missing-module
message. The ISO option verifies and extracts the disc, applies the repository's
widescreen patches and native substitutions, generates C code on Linux, and
cross-compiles `libgGC6E01_recomp.so` with checked guest memory. The first game
module compile is expensive. Generated C is cached using the patched DOL,
recompiler binary, and emitter settings so unchanged game code stays incremental. The game module
is packaged in the APK's native library directory. By default, `--iso` also
embeds the verified disc as an uncompressed APK asset. On first launch the app
unpacks it into its own storage with a progress indicator and verifies SHA-256.
Subsequent launches reuse that copy. No separate ISO needs to be placed on the
phone and no file picker is shown. Allow roughly 1.4 GB for that unpacked copy
in addition to the installed APK. For a smaller APK using an external disc,
add `--external-disc`.

A previously generated module and bundled disc are retained on subsequent builds without `--iso`.
To build a host-only APK again, move the game module out of
`android/app/src/main/jniLibs/arm64-v8a/` and use `--external-disc` to clear the bundled asset.
Generated game code, modules and disc data are ignored by Git. APKs containing
your generated game module are personal builds; do not redistribute them.

If your source is RVZ, unzip its archive and convert it with Dolphin's tool
before using `--iso` (preserve the original disc bytes by leaving scrubbing off):

```sh
/usr/games/dolphin-tool convert -i input.rvz -o local_assets/game.iso -f iso
./scripts/build-android.sh --iso "$PWD/local_assets/game.iso"
```

## Install and launch

```sh
adb install -r android/app/build/outputs/apk/debug/app-debug.apk
```

With a bundled personal build, launch the app and let it prepare the game data.
The following picker/fallback instructions apply only to `--external-disc` builds.

Choose your USA ISO/GCM using the system document picker. Prefer a local file:
the document provider must support random access. The app persists read access
and reads through file descriptors, without copying the entire image. If access
is revoked, choose the image again. Alternatively:

```sh
adb push /path/to/GC6E01.iso /sdcard/Android/data/com.colosseum.recomp/files/game.iso
```

Settings, `MemoryCardA.USA.raw` and `standalone.log` live in that app files
folder (internal files are used if external app storage is unavailable).
Android removes app files on uninstall; copy memory cards out before uninstalling.

The Android startup and pause/settings screens follow Colosseum's P*DA screen:
an angular gunmetal surround, full-width LCD title strip, green scanlines,
white navigation text, and triangular green cursors. Settings scroll to fit
landscape phone displays.

Touch controls include main/C sticks, D-pad, A/B/X/Y/Z, L/R and Start.
The Menu button and Android Back open the pause menu. Touch visibility supports
Auto (hide when a physical gamepad is attached), On and Off; opacity is adjustable.
Use Save settings to retain changes. External-disc builds also offer Change
disc image, which stores a choice for the next launch. Backgrounding opens pause and requests settings/card persistence.

The host discards accumulated wall-clock debt after stalls rather than speeding
up to replay it. Mobile audio targets 180 ms of buffering and uses SoundTouch
to adapt audio duration to modest guest slowdowns while preserving pitch.
Playback stays running after startup; the previous repeated pause/refill
recovery has been removed. Explicit game pause clears stale audio before resume.
Arbitrarily long renderer or game stalls can still exhaust buffered sound.

SoundTouch 2.3.3 is fetched from the official repository at commit
`e83424d5928ab8513d2d082779c275765dee31b9`; its LGPL 2.1 license is in the
fetched source's `COPYING.TXT`. See the [SoundTouch project](https://soundtouch.surina.net/).

Movies use a native libjpeg-turbo decoder for the original GC6E01 640x480 THP
video frames. The host restores THP's omitted JPEG entropy escapes, decodes YUV,
and writes the GameCube's tiled image planes back into the existing player.
Movie size, aspect and presentation remain unchanged. Unsupported inputs decline
to the original guest decoder without modifying its output buffers.
libjpeg-turbo 3.0.4 is pinned at `f29eda648547b36aa594c4116c7764a6c8a079b9` and
built statically with ARM NEON enabled. Its source contains its license notices.
The Android game-module helper adds one optional host-call guard to the generated
THP SDK entry, covering direct calls inside a generated chunk without rebuilding
all other game chunks. Rebuild the personal module once when updating from a
version without that guard.

## Graphics preparation on the phone

Before guest execution starts, the P*DA loading screen prepares the renderer and
waits for its saved pipeline queue to finish compiling for the current device.
Aurora stores portable pipeline descriptions and Dawn's device-specific GPU
cache in the app's private storage. Pipeline description writes are drained when
the app pauses and before exit.

On a fresh install, built-in renderer shaders are prepared during initialization.
New game effects are learned as they are first encountered and warmed before
play on later launches. A complete first-run shader catalogue is not available,
so this preparation does not promise to eliminate every first-encounter hitch.

## Verification

```sh
cmake --build build/host-tools --target colosseum-host-tests colosseum-pad-tests colosseum-idle-tests colosseum-path-tests colosseum-ram-tests colosseum-touch-tests colosseum-lifecycle-tests colosseum-graphics-prepare-tests colosseum-pacing-tests colosseum-audio-tests colosseum-cache-tests colosseum-thp-tests colosseum-pipe-log-tests colosseum-native-menu-tests colosseum-menu-font-tests -j3
ctest --test-dir build/host-tools --output-on-failure -R '^standalone-'
python3 scripts/smoke-android-module.py
python3 scripts/verify-android.py android/app/build/outputs/apk/debug/app-debug.apk
```

The smoke test uses synthetic PPC code and does not install its dummy library
into the APK. Build/ABI checks cannot establish gameplay correctness. Boot,
audio, Bluetooth/USB gamepads, multitouch, save persistence and repeated
background/surface recreation require a real device and the original disc.

Runtime changes are carried directly in the `Eckobrew/RecompCore-ModernGekko`
(`android-gxruntime-fixes`) submodule fork referenced by `Eckobrew/ModernGekko`
(`android-gxruntime-fixes`).
SDL Java is staged automatically and is not maintained as a forked source copy.

### Startup profiling (debug APK only)

Launch with `adb shell am start -n com.colosseum.recomp/.ColosseumActivity --ez profile_startup true`.
This enables per-window guest CPU, input rendezvous, pacing, and graphics-pipeline
counters, then exits after 900 guest fields. `--ez profile_sample_guest true`
also samples dispatch addresses; that adds overhead, so use a separate unsampled
run for timing comparisons. These flags do not edit persistent settings and
are ignored by release APKs. Preserve an existing play session before profiling.
`--ez profile_original_movies true` keeps the original guest movie decoder for a
same-binary comparison. Normal launches always use native decoding when supported.

### Launcher icons

The repository ships two original vector adaptive icons (`108dp` viewport) plus an
Android 13+ Material You `<monochrome>` layer:

- `standard` (default): full-color Pokémon Colosseum emblem — crimson Poké Ball
  dome over a 3-arch silver-stone Colosseum amphitheater on a deep Shadow-indigo
  radial backdrop.
- `pix`: Pix Material You monoline style (`#2A2F42` matte slate-indigo circle with
  `#B9C6ED` rounded monoline strokes).

Select a style per build with `./scripts/build-android.sh --icon-style pix` (or
`./gradlew :app:assembleDebug -PiconStyle=pix`), `COLOSSEUM_ICON_STYLE=pix`, or by
writing `pix` to the gitignored `local_assets/branding/icon-style.txt`.

### Presentation and app menus

The app-owned preparation and pause screens follow Colosseum's P★DA layout:
scanline LCD, gunmetal casing, white menu text, green cursors and framed settings.
Reference: https://blisy.net/gc/images/snaglist.png (reference only; not bundled).
Display, Sound and Controls have separate pages. Tap a row, or focus it with a
controller and press A, to cycle a value. Changes are saved while paused.

Gameplay widescreen widens the 3D view. The separate Movies option defaults to
Original (4:3). Stretch to screen displays the entire prerecorded frame across
the display without cropping; this changes its proportions. It does not widen
the movie's camera view or alter the native decoder's source resolution.

### Android shutdown logging

The pipe log reader uses descriptor reads, not a blocking stdio input stream.
This avoids the Android libc FILE-lock deadlock with global stdio flushes at
exit. Saves and pipeline writes are completed before the process exits. A host
regression test covers flushing while the log pipe is idle, fragmented/long
messages, and EOF; the same test can be cross-compiled for Android libc.

## Native game options

Version 0.9 extends the opening Options screen and the native gameplay Start menu.
The field menu has CLOSE, confirmed EXIT (without saving), and native SETTINGS. See
[NATIVE-MENU.md](NATIVE-MENU.md) for controls, scrolling controls and build details.
