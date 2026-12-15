# Core-TGBDual

Static TGB Dual engine for Apple platforms, built for
[Provenance](https://provenance-emu.com), the multi-system emulator for iPhone,
iPad and Apple TV
([App Store](https://apps.apple.com/us/app/provenance-app/id1596862805),
[source](https://github.com/Provenance-Emu/Provenance)). It plays Game Boy and
Game Boy Color games, with link cable emulation between two units.

Provenance's Swift and Objective-C++ wrappers live in the Provenance repository.
This repository builds only the emulator engine.

## Use

Add `https://github.com/Provenance-Emu/Core-TGBDual.git` at an exact version
and depend on the `libtgbdual` product. Headers install under `libtgbdual/`, so
`#include <libtgbdual/libtgbdual.h>` brings in the engine (`gb.h`) and its
libretro API (`libtgbdual/libretro.h`). Provenance's fork renames three libretro
entry points so they cannot clash with another libretro engine in the same
image: `retro_set_audio_sample_batch_tgbdual`, `retro_get_memory_data_tgbdual`
and `retro_get_memory_size_tgbdual`.

The module (`libtgbdual`) is C++ only, for Objective-C++
(`@import libtgbdual;` with `-fcxx-modules`) and Swift with C++
interoperability. Code that includes the headers must define the same macros as
the engine build (`__GCCUNIX__`, `__LIBRETRO__`, `FRONTEND_SUPPORTS_RGB565`,
`INLINE=inline`, `USE_STRUCTS`) and link `c++` itself.

| Platform | Minimum OS | Architectures |
| --- | --- | --- |
| iOS | 17 | arm64 device, arm64 and x86_64 simulator |
| tvOS | 17 | arm64 device, arm64 and x86_64 simulator |
| macOS | 14 | arm64 and x86_64 |
| Mac Catalyst | 17 | arm64 and x86_64 |
| visionOS | 1 | arm64 device and simulator |
| watchOS | 9 | arm64_32 device, arm64 and x86_64 simulator |

## Layout

- `tgbdual/`: the engine, the libretro port of TGB Dual with Provenance's
  changes, kept in this repository. There is no upstream repository to pin, so
  this repository's commit is the engine revision.
- `provenance/libtgbdual.h`: the umbrella header the module exports.
- `engine.json`: source allowlist, compiler flags, exported headers.
- `smoke/main.cpp`: test program. It boots a generated Game Boy cartridge
  through the libretro API, checks the picture, a 440 Hz tone on sound
  channel 2, and that a loaded save state replays the same frames and RAM.

## Build and release

The build and release tooling is shared by every `Core-*` repository and lives
in [Provenance-Emu/.github](https://github.com/Provenance-Emu/.github/tree/main/scripts/core), at the commit
pinned in `.github/workflows/package.yml`.

1. Change the engine and `engine.json` together.
2. Merge to `main`. **Package XCFramework** builds every slice, links the test
   program for every architecture, runs it on macOS and again as a SwiftPM
   consumer, then releases that exact ZIP as the next patch version.

The release waits five minutes after the merge; a second merge in that time
cancels it and releases both together. A merge that changes only CI, docs or
`smoke/` releases nothing. For a minor or major version, run **Package
XCFramework** by hand on `main` with the tag (`vMAJOR.MINOR.PATCH`); later
merges count up from it. The first release, v0.1.0, needs this once.

The release commit points `Package.swift` at the new archive and carries the
tag. It sits on no branch, so `Package.swift` on `main` keeps naming an older
release; depend on a version tag, not on the branch.

## License

TGB Dual is distributed under the GNU GPL version 2; see
`tgbdual/docs/COPYING-2.0.txt`, which also ships inside the XCFramework.
