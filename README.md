# padish

padish is a small, fast plain-text editor in the spirit of classic Notepad, with no IDE features. It is written in
C++17 on wxWidgets, with Scintilla as the text control.

## Top Ten reasons to use padish

- It's cool.
- You're cool.
- No (known) vulnerabilities. (We haven't checked.)
- It's like notepad. Ish.
- Can't leak your passwords. (Unless they're stored in passwords.txt. In which case, bold choice.)
- Bears
- While not used by the Secretary of Defense (that we know of); it could absolutely be used to leak top secret planning to the press.
- Frankly, it's not like you've got anything else going on.
- I was told there'd be cake.
- Has not (yet) been proven to cause cancer outside of the state of California.
- Contains no off by one errors.

## Status

Version 0.0.0, an early build. Only macOS on Apple Silicon is supported for now.

## Themes

padish highlights syntax with a theme you choose in Settings: one theme for light mode and one for dark mode.
[docs/themes.md](docs/themes.md) lists the built-in themes and describes how to write your own.

## Building

Prerequisites:

- Xcode command line tools (`xcode-select --install`)
- CMake 3.28 or newer
- Ninja
- ccache (optional; the build uses it automatically when it finds it)

```sh
brew install cmake ninja ccache
```

CMake downloads and builds the dependencies, wxWidgets 3.3.4, PCRE2 10.49 and doctest 2.5.3, from pinned release
archives and checks each archive's SHA-256. Nothing else needs installing.

```sh
# Debug build with AddressSanitizer and UndefinedBehaviorSanitizer; runs the tests
cmake --workflow --preset debug-sanitized

# Release build; the app is at build/macos-release/Padish.app
cmake --workflow --preset macos-release
```

Each preset builds in its own folder under `build/`, so the first run of each one downloads and compiles wxWidgets,
which takes a few minutes.

## Icon

The icon is [resources/padish.svg](resources/padish.svg). Builds compile it in for other systems' window icons. The
Mac icon, `resources/macos/padish.icns`, is made from it by a script, which needs Inkscape
(`brew install --cask inkscape`):

```sh
scripts/makeMacIcon.sh
```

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

Style and architecture rules are in [docs/conventions.md](docs/conventions.md).

## License

MIT. See [LICENSE](LICENSE). The licences of third-party material padish includes are in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
