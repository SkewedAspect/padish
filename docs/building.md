# Building padish

These steps build padish on macOS, run its tests, and format and lint the code. The Linux release builds in Docker, as
[below](#linux-release). The style and architecture rules are in [conventions.md](conventions.md).

## Prerequisites

- Xcode command line tools (`xcode-select --install`)
- CMake 3.28 or newer
- Ninja
- ccache (optional; the build uses it automatically when it finds it)

```sh
brew install cmake ninja ccache
```

CMake downloads and builds the dependencies, wxWidgets 3.3.4, PCRE2 10.49 and doctest 2.5.3, from pinned release
archives and checks each archive's SHA-256. Nothing else needs installing.

## Building and testing

```sh
# Debug build with AddressSanitizer and UndefinedBehaviorSanitizer; runs the tests
cmake --workflow --preset debug-sanitized

# Release build; the app is at build/macos-release/Padish.app
cmake --workflow --preset macos-release
```

Each preset builds in its own folder under `build/`, so the first run of each one downloads and compiles wxWidgets,
which takes a few minutes.

## Linux release

The Linux release builds in Docker, in the Ubuntu 22.04 image from `scripts/linux/Dockerfile`, so it needs nothing newer
than 22.04's glibc 2.35. On an ARM Mac, Docker emulates x86_64, and the first build takes about 20 minutes.

```sh
node scripts/release/linux.ts
```

It builds the `linux-release` preset in `build/linux-release`, then packs
`build/release/padish-<version>-linux-x64.tar.gz`: a `padish` folder holding the binary, its fonts, the licence and the
third-party notices. The binary carries its own copy of the C++ runtime, so besides glibc it needs only GTK 3 and the
libraries under it.

## Updater

Velopack installs padish and updates it in place. The `macos-release`, `linux-release` and `debug-sanitized` presets
build it in by turning on `PADISH_UPDATER`; other builds leave it out unless configured with `-DPADISH_UPDATER=ON`. A
Windows build with it needs `velopack_libc.dll`, which the build puts beside `padish.exe`.

A copy Velopack didn't install, such as any development build, never looks for updates. An installed copy reads them
from padish's GitHub releases, or from `PADISH_UPDATE_FEED` when that is set: a folder or an HTTP address holding the
output of `vpk pack`, for trying an update without publishing it.

## Formatting and linting

clang-format and clang-tidy come from Homebrew's `llvm@23` (`brew install llvm@23`). CI runs the same commands, with
`--dry-run --Werror` in place of `-i` to check formatting without changing files.

```sh
LLVM="$(brew --prefix llvm@23)/bin"

# Format in place
git ls-files '*.h' '*.cpp' | xargs "$LLVM/clang-format" -i

# Lint; needs the compile commands and wxWidgets' generated headers from a configured build/debug-sanitized
cmake --preset debug-sanitized
"$LLVM/run-clang-tidy" -quiet -p build/debug-sanitized -clang-tidy-binary "$LLVM/clang-tidy" "$PWD/(src|tests)/"
```

The format command only sees files git knows about, so `git add` a new file before formatting it.

## Icons

The app's icon is [resources/padish.svg](../resources/padish.svg). Builds compile it in for other systems' window icons.
The Mac icon, `resources/macos/padish.icns`, is made from it by a script, which needs Inkscape
(`brew install --cask inkscape`):

```sh
scripts/makeMacIcon.sh
```

The icons of the Settings pages and the print preview's buttons are Font Awesome Free SVGs in `resources/icons/`,
compiled in by file name: `gear.svg` is `GEAR_ICON_SVG` in the generated `builtInIcons.h`. padish draws them in its own
colour, which replaces their `fill="currentColor"`, so another icon added there needs that fill too.

## Bug reports

Help > Report a Bug opens a new issue on GitHub with padish's version and the system it runs on filled in, and Help >
Padish on GitHub opens the project's page, which About Padish also links to on Windows and Linux. Both addresses come
from `HOMEPAGE_URL` in `CMakeLists.txt`, and the issue's form is `.github/ISSUE_TEMPLATE/bug.yml`.
