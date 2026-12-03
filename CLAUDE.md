# padish

A C++17 text editor on wxWidgets and Scintilla. Read [docs/conventions.md](docs/conventions.md), the style and
architecture rules, before writing code. [docs/building.md](docs/building.md) has every build, test, format and lint
command; these are the ones used most:

```sh
# Build with AddressSanitizer and UndefinedBehaviorSanitizer, and run the tests
cmake --workflow --preset debug-sanitized

# Format, then lint (brew install llvm@23); linting needs the build above
LLVM="$(brew --prefix llvm@23)/bin"
git ls-files '*.h' '*.cpp' | xargs "$LLVM/clang-format" -i
"$LLVM/run-clang-tidy" -quiet -p build/debug-sanitized -clang-tidy-binary "$LLVM/clang-tidy" "$PWD/(src|tests)/"
```

clang-format only sees files git knows about, so `git add` a new file before formatting it.
