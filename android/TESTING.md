# Local Android port validation

Validated on dev-builder, 17 December 2026, using NDK 27.2.12479018,
SDK/Build Tools 35, Java 21, and the verified USA GC6E01 disc.

- Personal ARM64 APK assembled successfully, including the compiled game module
  and uncompressed disc asset. The embedded disc SHA-256 matches its metadata.
- APK signature, AArch64 ELF architecture, packaged dependencies, game-module
  SONAME, required SDL/JNI exports, and 16 KB ELF load alignment passed
  `scripts/verify-android.py`.
- Android Java compilation and `:app:lintDebug` passed. SDL vendor-only lint
  exceptions are scoped in `android/app/lint.xml`.
- All ten standalone CTest checks passed: settings, gamepad input, idle waits,
  Linux RAM, UTF-8 paths, multitouch, background lifecycle, graphics preparation,
  real-time pacing after stalls, and mobile audio continuity/tempo/pause.
- The synthetic NDK game-module smoke test passed without replacing the real
  module packaged in the APK.
- The production P*DA theme rendered successfully through SDL's software renderer
  and its pause-menu preview was visually inspected. This is a layout preview,
  not an Android runtime screenshot.

The game module and Android host were built with three workers, IPO disabled,
and compiler/linker address space capped at 1.5 GiB per process. Gradle's heap
was capped at 1.5 GiB.

No emulator gameplay test was performed: KVM is unavailable and the user
cancelled that test. The first APK was installed on the S26; user testing
reported crackling audio and intermittent faster gameplay. Revision 2 bounds
clock catch-up, adds audio refill, and reworks the P*DA layout from the actual
screen reference. The user confirmed crackling improved but reported repeated
audio gaps and clarified that the startup screen was the UI needing replacement.
Revision 3 (app version 0.3) replaces that screen and removes repeated audio
pause/refill. SoundTouch adapts duration to queue depth without changing pitch.
Host tests cover sustained ~50-fields/s audio production, pitch preservation,
and continuous recovery after starvation. Phone listening still needs confirmation.
Cached pipeline warmup is implemented; a complete first-run game shader catalogue
is not available.

Local evidence is in ignored `build-personal-apk-final.log`,
`build-final-ctest.log`, `build-final-lint.log`, `build-final-smoke.log`, and
`build/android-pause-preview.png`. The personal APK and checksum are under
`artifacts/` and must remain outside source control.

Revision 3 evidence: `build-revision3.log`, `build-revision3-tests.log` and
`build-revision3-lint.log`. The attempted phone UI capture was black because
the S26 was dozing/locked, so it does not establish startup layout correctness.

## Performance investigation

A verbose S26 startup/intro run on version 0.3 measured renderer CPU costs around
1.5–3.3 ms per rendered frame, RAM snapshots around 0.13–0.51 ms, and effectively
zero renderer-slot wait time. Guest field reports still fell to about 50–53/s
before recovering to 59.94/s. Sampling in those reports repeatedly landed at
`0x800FEA98`, the background-task scan's generated back-edge return point.
The existing idle shortcut recognized only `0x800FEB9C`, a return point that
generated C commonly traverses internally instead of yielding to the host.

Revision 4 recognizes the scan yield as well, retaining its own PC/registers.
It verifies the original code signature, task membership, complete blocked-task
list, interrupt state, and earliest device deadline. Regression checks reject
runnable tasks, foreign nodes, changed code and pending interrupts. The phone
counter reports how many waits qualify and what fraction of guest cycles they
skip; a measured speedup must be established on-device before attributing the
slowdown entirely to this mismatch.

Before-change evidence is in `build/phone-performance-before-idle-fix.log`.
Simpleperf sampling was denied by the phone's perf-hardening policy; that policy
was left unchanged. Temporary verbose settings were restored after the measured
process exited.

The version 0.4 S26 comparison confirmed that the guarded idle shortcut qualifies:
it skipped about 79–81% of simulated guest cycles during the measured opening.
Successive 300-field windows reported 52.4, 56.1, 59.0 and 59.9 fields/s, with
zero audio starvation events and zero dropped audio frames in those windows.
This demonstrates the shortcut works and removes idle work; it does not prove
all startup dips or later gameplay slowdowns are eliminated. The phone returned
to HLHub immediately after the measurement, with the game background-paused.
Evidence: `build/phone-performance-after-idle-fix.log`, `build-revision4.log`,
`build-revision4-final.log`, and `build-revision4-tests.log`.

## Online research for remaining startup dips

- [Project ARM campaign](https://github.com/dougchansan/pkmn-colosseum-recomp/blob/main/docs/pi4-performance-2026-08-20.md):
  independently identifies the background scheduler as a hotspot. Its PGO figures
  are from a Pi and a same-scene profile, not predictions for this Android port.
- [Aurora-based warm-cache patch](https://github.com/StevensND/lm-nx/blob/main/patches/aurora/0226-warm-shader-cache-start.patch):
  documents aggressive cache pruning and repeated verification as warm-start
  problems. Our older Aurora has an analogous delete-unused-entries prune, but
  this other fork's patch is not a drop-in or proof it causes our measured dips.
- [SwitchWaker catalogue generation](https://github.com/centollOS/SwitchWaker/blob/main/docs/SWITCH_BUILD.md):
  records scenes, effects and models into a transferable pipeline list. The
  mechanism is useful; its Wind Waker pipeline data is not a Colosseum catalogue.
- [Khronos pipeline-cache sample](https://github.com/KhronosGroup/Vulkan-Samples/blob/main/samples/performance/pipeline_cache/README.adoc):
  recommends creating known pipelines early and persisting cache data.

Version 0.5 adds an opt-in startup profile with guest thread CPU, main-thread
input wait, pacing sleep, discarded clock debt and pipeline creation counters.
The profiling launch auto-exits after 900 fields. Its separate sampled mode is
for locating guest loops, not clean performance comparisons.

The warmed version 0.5 run began with 128 prepared pipelines and created no new
pipelines through 900 fields. The first 30 fields averaged 33.58 ms of guest CPU
per field. Fields 240–270 averaged about 21–22 ms, exceeding the 16.68 ms budget,
while renderer costs remained around 1.5–2 ms and input waits were small.
Dispatch sampling identified DCFlushRange in the initial interval and THP's
Huffman/MCU decompression routines during the movie. A few sampled reverb and
cache-maintenance routines remain additional work. No GPU cache was deleted for
these runs. Evidence: `build/startup-timing-warm1.log` and
`build/startup-guest-sampled.log`. The first test stalled after its guest thread
completed; it was backgrounded and stopped, returning to HLHub. Later capture
cleanup detects that completion marker rather than waiting indefinitely.

## Native movie decoding

Version 0.6 adds native THP JPEG decoding with libjpeg-turbo, including THP entropy
restuffing, YUV output, 8x4 I8 plane tiling, checked SDK frame prefixes and bounded
destination writes. Unsupported layouts fall back before modifying guest output.
The optional generated-entry host call reaches same-chunk calls too. The related
cache-flush correction uses the SDK's unsigned length comparison; a high-bit
length no longer declines into millions of guest cache-line operations.

All 12 host tests passed, including real cache-range callback/register checks
and synthetic JPEG-to-THP/YUV/tiling/fallback tests. All 10,081 frames from all
five disc movies decoded successfully on the host. A sampled opening-movie frame
compared against FFmpeg's THP decoder had mean absolute YUV error 0.0213, maximum
error 1, and 97.87% exact samples; its decoded image was visually inspected.
This does not claim bit-exact matching of the original SDK's floating-point IDCT.
Evidence: `build-native-movie-ctest.log`, `build-native-movie-all-tests.log`,
`build/native-movie-frame.png` and `build-native-movie-module.log`.

On the S26, version 0.6 decoded 205 movie frames natively with zero fallbacks.
The on-device image was inspected and kept the original 4:3 presentation.
A same-APK run with `profile_original_movies=true` used the guest decoder:

| 30-field window ending at | Native guest CPU ms/field | Original guest CPU ms/field |
| --- | ---: | ---: |
| 240 | 6.51 | 12.06 |
| 270 | 5.90 | 11.00 |
| 300 | 5.93 | 10.12 |
| 480 | 6.48 | 11.51 |
| 600 | 6.08 | 10.81 |

Both warmed runs reached near-full-speed pacing, with zero recorded audio
starvations or dropped audio frames. This shows lower CPU demand/headroom in
the measured movie sections, not a universal gameplay FPS gain or a listening
test. The native run included one screenshot capture. Device clock/thermal
state was not controlled across repeated paired trials, so these are short-run
diagnostics rather than a publication-grade benchmark.

The first 30-field interval dropped from 67,281,432 dispatches before the
cache-flush correction to 228,959 in both corrected runs. The original decoder
comparison retained that cache-flush correction to isolate movie decoding.
Evidence: `build/startup-native-movies.log`, `build/startup-original-movies.log`,
`build/native-movies-phone.png`, `build-revision6.log`, and `build-revision6-lint.log`.
The initial native capture was restarted after the wrapper misread a completion
line from an older session; corrected captures inspect only newly appended data.
After testing, diagnostic launch state was reset and HLHub was confirmed foreground.


## Bundled website package

Version 0.13-bundled was rebuilt on 22 December 2026 from source baseline
844cc0e and the existing tracked Android runtime patch. It retains native THP
movie decoding, the guarded idle-loop optimization, cache-flush correction,
real-time pacing, mobile audio handling, shader-cache preparation and the
native menus. No game-input changes were introduced for this package.

All 16 standalone host tests passed. Android assembly and lint passed, followed
by APK signature, AArch64 dependencies, 16 KB ELF alignment, JNI exports,
compiled game module and embedded ISO SHA-256 checks. The APK's native library
matches the stripped output of the current native build. Its signing
certificate matches the previous download, and the version code increases to 13.
This package was not retested on a phone. Evidence is recorded in
`build/bundled-current-report.json` and the adjacent build and test logs.

The build helper now replaces the stable download artifact after verification,
so the website's existing APK symlink follows subsequent successful builds.
