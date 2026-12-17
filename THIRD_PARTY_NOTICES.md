# Third-party notices

Pokemon Colosseum Recomp version 1.3.3 combines original project source and
patches with upstream open-source projects that are fetched at setup time.
Copyright and license notices in upstream source files remain in effect.

## Project source and patches

Copyright (C) 2026 Douglas Whittingham

The original project source and patches are licensed under the GNU General
Public License, version 3 or (at your option) any later version. See `LICENSE`.

## Upstream projects

- [DolRecomp](https://github.com/ExpansionPak/DolRecomp) is distributed under
  the GNU General Public License; its files retain their SPDX identifiers and
  copyright notices.
- [ModernGekko](https://github.com/ExpansionPak/ModernGekko) is distributed
  under the GNU General Public License and contains Dolphin-derived runtime
  code; its files retain their SPDX identifiers and copyright notices.
- [RecompCore](https://github.com/ExpansionPak/RecompCore) states that most
  original Dolphin source is GPL-2.0-or-later and that the repository as a
  whole is GPLv3-compatible. Per-file SPDX identifiers and the upstream
  `LICENSES` directory specify additional licenses. Binary artifacts include
  copies of these licenses and notice files from vendored dependencies under
  `licenses/`.

- Roboto Medium (`Sys/Resources/Roboto-Medium.ttf`), the launcher's font until
  the game's own fonts are read from the player's disc, is Copyright 2011
  Google Inc. and licensed under the Apache License, Version 2.0; it is taken
  unmodified from Dear ImGui's `misc/fonts`. Binary packages carry the license
  under `licenses/Roboto/`.
- [Zig](https://ziglang.org) 0.14.1 is not distributed with this project. The
  launcher downloads it from ziglang.org, checks it against the published
  SHA-256, and uses its bundled Clang/LLD toolchain to build the game module on
  the player's machine; it remains under its own licenses (MIT for Zig, with
  the licenses of its bundled LLVM and C library components).
- Binary packages carry, under `Tools/ModuleSource/`, the ModernGekko and
  Dolphin-derived runtime sources (GPL) that are compiled into the locally
  built game module.

The setup scripts identify the upstream revisions used by this release and
apply the game-specific host patches. When distributing object code, provide
the complete corresponding source for the exact binary being distributed,
including this project's matching revision, the upstream revisions and patches
used to build it, this notice, the applicable licenses, and build instructions.
Pointing only to a moving default branch is insufficient for a reproducible
source offer.

## Android port dependencies

The Android port retains the upstream GPL-3.0-or-later project license. Its
runtime changes are supplied as `android/patches/gxruntime-android.patch`
against the pinned public submodules; locally modified submodule commits are
not required. Exact revisions and source hashes are recorded in
`android/dependency-pins.json`.

- Aurora: MIT license; copyright notices retained in the upstream source and
  `third_party/notices/android/Aurora/LICENSE`.
- SDL 3.4.10: zlib license; see `third_party/notices/android/SDL3/LICENSE.txt`.
- SoundTouch 2.3.3: copyright Olli Parviainen and contributors, LGPL 2.1;
  see `third_party/notices/android/SoundTouch/COPYING.TXT`.
- libjpeg-turbo 3.0.4: the libjpeg-turbo, Independent JPEG Group and applicable
  component notices/licenses; see `third_party/notices/android/libjpeg-turbo/`.
  It is fetched from its pinned upstream source and built statically.
- Gradle 8.11.1 wrapper: Apache License 2.0 and applicable notices; see
  `third_party/notices/android/Gradle/`. The wrapper JAR is the only checked-in
  build-tool binary. The Gradle distribution and Android SDK/NDK are fetched or
  installed separately rather than copied into this repository.
- Dawn and its dependencies retain their upstream notices, including the
  existing `third_party/notices/dawn/` directory and notices in fetched sources.

No third-party source license in this section grants rights to Nintendo game
data. The personal APK, disc, extracted assets, generated game code/module,
memory cards and captured game images remain excluded from version control.

## Optional community assets

The community HD texture pack for Pokemon Colosseum is the work of **Sephie**
and is published by its author at <https://www.reddit.com/r/DolphinEmulator/s/IgXkBDodBC>.
It is **not** distributed with this project in source or binary form; the
launcher only loads it if a player installs it themselves. All rights in that
pack remain with its author.

## Game data and marks

No disc image, extracted game data, cryptographic key, save data, generated
recompilation module, or replacement game texture is part of the source
release. Those materials must not be added to a public source archive.

Pokemon, Pokemon Colosseum, Nintendo, Game Freak, and Creatures are trademarks
or copyrights of their respective owners. This project is an unaffiliated fan
project and is not endorsed by those owners.
