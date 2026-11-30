# padish

Read [docs/conventions.md](docs/conventions.md) before writing code. It is the style and architecture rulebook.

## Commands

```sh
# Debug build with ASan and UBSan, then run the tests
cmake --workflow --preset debug-sanitized

# Release build: build/macos-release/Padish.app
cmake --workflow --preset macos-release

# Format and lint (brew install llvm@23); lint needs build/debug-sanitized, which the first command creates
LLVM="$(brew --prefix llvm@23)/bin"
git ls-files '*.h' '*.cpp' | xargs "$LLVM/clang-format" -i
"$LLVM/run-clang-tidy" -quiet -p build/debug-sanitized -clang-tidy-binary "$LLVM/clang-tidy" "$PWD/(src|tests)/"

# After changing resources/padish.svg, remake the Mac icon (needs Inkscape)
scripts/makeMacIcon.sh

# Large files for testing by hand, in build/samples: text10MB.txt, text100MB.txt, longLine50MB.txt
scripts/makeLargeSamples.py
```

The format command only sees files git knows about, so `git add` a new file before formatting it.

## File headers

Every new .h and .cpp file starts with the house header and ends with a dash line:

```cpp
//----------------------------------------------------------------------------------------------------------------------
// Title
//----------------------------------------------------------------------------------------------------------------------

...

//----------------------------------------------------------------------------------------------------------------------
```

The dash line is 120 characters. Copy it from an existing file; never count dashes by hand.

## Restrictions

- Don't touch `baseline/`. It holds untracked measurement work.
- Don't commit or push unless asked.
