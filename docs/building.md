# Building padish

These steps build padish on macOS, run its tests, and format and lint the code. The release packages for every platform
are in [releasing.md](releasing.md), and the style and architecture rules in [conventions.md](conventions.md).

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

## Updater

Velopack installs padish and updates it in place. The `macos-release`, `linux-release` and `debug-sanitized` presets
build it in by turning on `PADISH_UPDATER`; other builds leave it out unless configured with `-DPADISH_UPDATER=ON`. A
Windows build with it needs `velopack_libc.dll`, which the build puts beside `padish.exe`.

A copy Velopack didn't install, such as any development build, never looks for updates. An installed copy reads them
from padish's GitHub releases. To try an update without publishing it, configure with
`-DPADISH_UPDATE_FEED_OVERRIDE=ON`, and the copy reads them from `PADISH_UPDATE_FEED` when that is set: a folder or an
HTTP address holding the output of `vpk pack`. Release builds leave the override out, since anything that can set the
user's environment could otherwise send every update from its own feed.

An installed copy applies a downloaded update as it quits, and never while another copy of padish is running: on
Windows, Velopack's updater stops every running copy to replace its files, which would lose that copy's unsaved text.
Every copy that can update holds a shared lock on `instances.lock` in the settings folder, so the one quitting can tell.
It locks `instances.check.lock` while it checks, so two copies quitting at once each see the other and neither updates.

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

## CI

[`ci.yml`](../.github/workflows/ci.yml) runs on every push to `main` and every pull request. It checks formatting and
lint, runs the sanitized tests on macOS and on Linux, and builds every download: the universal macOS app, Linux x64,
Windows 10 and 11 on x64 and ARM64, Windows 7, and XP. The Linux jobs run in the Ubuntu 22.04 image from
`scripts/linux`. The Windows builds are cross-compiled in the image from `scripts/cross`, without the tests, which call
POSIX functions.

Each run keeps its builds as artifacts, on the run's page under Actions, for trying a change on a machine that can't
build padish.

## Icons

The app's icon is [resources/padish.svg](../resources/padish.svg). Builds compile it in for other systems' window icons.
Scripts make each platform's icon file from it, and need Inkscape (`brew install --cask inkscape`):

```sh
# resources/macos/padish.icns
scripts/makeMacIcon.sh

# resources/windows/padish.ico, with bitmaps for the small sizes, since XP can't read PNG ones
node scripts/makeWindowsIcon.ts

# resources/linux/padish.png, the AppImage's icon
node scripts/makeLinuxIcon.ts
```

The icons of the Settings pages and the print preview's buttons are Font Awesome Free SVGs in `resources/icons/`,
compiled in by file name: `gear.svg` is `GEAR_ICON_SVG` in the generated `builtInIcons.h`. padish draws them in its own
colour, which replaces their `fill="currentColor"`, so another icon added there needs that fill too.

## Bug reports

Help > Report a Bug opens a new issue on GitHub with padish's version and the system it runs on filled in, and Help >
Padish on GitHub opens the project's page, which About Padish also links to on Windows and Linux. Both addresses come
from `HOMEPAGE_URL` in `CMakeLists.txt`, and the issue's form is `.github/ISSUE_TEMPLATE/bug.yml`.
