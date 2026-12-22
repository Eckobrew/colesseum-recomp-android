#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
JOBS=2
ISO=""
BUNDLE_DISC=1
IPO=()
ICON_STYLE=""
while (($#)); do
  case "$1" in
    --iso) ISO="${2:?--iso requires a path}"; shift 2 ;;
    --jobs) JOBS="${2:?--jobs requires a positive integer}"; shift 2 ;;
    --external-disc) BUNDLE_DISC=0; shift ;;
    --ipo) IPO=(--ipo); shift ;;
    --icon-style) ICON_STYLE="${2:?--icon-style requires standard or pix}"; shift 2 ;;
    -h|--help) echo "Usage: $0 [--iso GC6E01.iso] [--jobs 2] [--ipo] [--external-disc] [--icon-style standard|pix]"; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; exit 2 ;;
  esac
done
[[ "$JOBS" =~ ^[1-9][0-9]*$ ]] || { echo 'Invalid --jobs' >&2; exit 2; }
export ANDROID_HOME="${ANDROID_HOME:-/opt/android-sdk}"
export ANDROID_NDK_HOME="${ANDROID_NDK_HOME:-$ANDROID_HOME/ndk/27.2.12479018}"
[[ -f "$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" ]] || { echo 'NDK 27.2.12479018 is required' >&2; exit 1; }
# Only the code generator is needed from Dolphin; skip its desktop dependencies.
git submodule update --init lib/ModernGekko
git -C lib/ModernGekko submodule update --init vendor/dolphin
git -C lib/ModernGekko/vendor/dolphin submodule update --init DolRecomp
python3 scripts/prepare-android.py
cmake -Wno-deprecated -S tools/aurora-mirror -B build/host-tools -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DAURORA_DAWN_PROVIDER=package -DSDL_UNIX_CONSOLE_BUILD=ON
cmake --build build/host-tools --target colosseum-setup-tools --parallel "$JOBS"
if [[ -n "$ISO" ]]; then
  python3 scripts/build-android-module.py "$ISO" --tools build/host-tools --ndk "$ANDROID_NDK_HOME" --jobs "$JOBS" "${IPO[@]}"
  if [[ "$BUNDLE_DISC" == 1 ]]; then
    python3 scripts/bundle-android-disc.py "$ISO"
  fi
fi
if [[ "$BUNDLE_DISC" == 0 ]]; then
  rm -f android/app/build/generated/assets/game.iso android/app/build/generated/assets/game.iso.sha256
fi
# Configure once outside Gradle to stage Java from the very same SDL release.
cmake -Wno-deprecated -S tools/aurora-mirror -B build/android-native -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON -DANDROID_STL=c++_shared \
  -DCMAKE_BUILD_TYPE=Release -DAURORA_SDL3_LINKAGE=static -DAURORA_DAWN_PROVIDER=package
python3 scripts/prepare-android.py --sdl-source build/android-native/_deps/sdl-src
COMPILER_MEMORY_MB=2048
if ((JOBS >= 3)); then COMPILER_MEMORY_MB=1536; fi
COLOSSEUM_COMPILER_MEMORY_MB="$COMPILER_MEMORY_MB" python3 scripts/limited-compiler.py \
  cmake --build build/android-native --target main --parallel "$JOBS"
mkdir -p android/app/build/generated/jniLibs/arm64-v8a
cp build/android-native/libmain.so android/app/build/generated/jniLibs/arm64-v8a/
cp "$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so" android/app/build/generated/jniLibs/arm64-v8a/
# Gradle packages the CMake output; direct Gradle builds can use externalNativeBuild.
CMAKE_BIN="$(command -v cmake)"
printf 'sdk.dir=%s\ncmake.dir=%s\n' "$ANDROID_HOME" "$(dirname "$(dirname "$CMAKE_BIN")")" > android/local.properties
export CMAKE_BUILD_PARALLEL_LEVEL="$JOBS"
GRADLE_ARGS=(:app:assembleDebug -PprebuiltNative -Dorg.gradle.jvmargs="-Xmx1536m -Dfile.encoding=UTF-8")
if [[ -n "$ICON_STYLE" ]]; then
  GRADLE_ARGS+=("-PiconStyle=$ICON_STYLE")
fi
(cd android && ./gradlew --no-daemon "${GRADLE_ARGS[@]}")
python3 scripts/verify-android.py android/app/build/outputs/apk/debug/app-debug.apk
# Publish only after verification, preserving the download site's stable symlink.
mkdir -p artifacts
cp android/app/build/outputs/apk/debug/app-debug.apk artifacts/colosseum-recomp-android-arm64-personal.apk.partial
mv artifacts/colosseum-recomp-android-arm64-personal.apk.partial artifacts/colosseum-recomp-android-arm64-personal.apk
sha256sum artifacts/colosseum-recomp-android-arm64-personal.apk > artifacts/colosseum-recomp-android-arm64-personal.apk.sha256
if [[ -z "$ISO" && -f android/app/src/main/jniLibs/arm64-v8a/libgGC6E01_recomp.so ]]; then
  echo 'APK includes the previously generated personal game module.'
fi
echo "APK: $ROOT/android/app/build/outputs/apk/debug/app-debug.apk"
