# Conventions

Style and architecture rules for padish's C++ code.

## Formatting

`.clang-format` (LLVM 23) enforces these:

- Allman braces
- 4-space indent
- 120 columns
- No space between a keyword and its parenthesis: `if(`, `for(`, `while(`, `switch(`
- Braces always, and every block spans lines, even one holding a single statement. Only an empty block stays on one
  line: `{ }`
- Spaces inside braced lists: `{ 1, 2, 3 }`
- Pointers and references bind to the type: `std::string& text`
- Enums put one member per line and end with a trailing comma (clang-tidy checks the comma)

File headers and section breaks use 120-character `//` dash lines. A file starts with the header and ends with a dash
line:

```cpp
//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#pragma once

...

//----------------------------------------------------------------------------------------------------------------------
// Section Name
//----------------------------------------------------------------------------------------------------------------------

...

//----------------------------------------------------------------------------------------------------------------------
```

Headers are title-only unless there is a constraint the code can't show.

## Naming

`.clang-tidy`'s `readability-identifier-naming` enforces part of this.

- camelCase: variables, functions, methods, parameters and file names.
- PascalCase: classes, structs, enums, type aliases and namespaces.
- SCREAMING_SNAKE: namespace-level constants, `static` constants (including ones inside a function), and enum
  members: `UTF8_BOM`, `WINDOWS_1252`.
- Other constants declared inside a function are camelCase.
- Acronyms stay uppercase inside an identifier (`documentID`, `toUTF8`). They are lowercase only when the identifier
  starts with one.
- An identifier that refers to another record is `<noun>ID`.
- Private fields and private methods take a `_` prefix: `_filePath`, `_detectEncoding()`. A leading underscore
  followed by a lowercase letter is legal inside a class.
- Result types are `<Noun>Result`.
- Overrides of wxWidgets virtual functions keep wxWidgets' names: `OnInit()`.

Booleans:

- State is a bare adjective or participle: `modified`, `visible`.
- Predicates use `is`, `has` or `can`: `isReadOnly`, `hasBOM`.
- Option flags use `use`, `include`, `show` or `skip`: `useWordWrap`, `showLineNumbers`.
- No negated names.

Functions start with a verb. These are the preferred ones, not a closed list:

| Verb | Use |
|------|-----|
| `get` | one thing by its key, from memory or storage |
| `list` | all of something |
| `find` | a search by criteria; may come back empty |
| `load` | pull from a source into memory |
| `save` | persist the current state |
| `open` / `close` | windows and modal dialogs |
| `build` | construct an object from input, including from text |
| `parse` / `format` | text to a value / a value to display text |
| `to<X>` / `from<X>` | conversions to and from an encoding: `toUTF8` |
| `detect` | where it is the accurate word: `_detectEncoding()` |
| `on<Action>` | event handlers |

The directory carries the role, the file carries the noun, and the class carries both: `src/managers/document.h`
declares `DocumentManager`; `src/engines/encoding.h` declares `namespace EncodingEngine`. Clients are named for the
wxWidgets class they derive from instead: `EditorFrame` is a `wxFrame`, `PadishApp` is a `wxApp`. Multi-word
directories are kebab-case: `resource-access`.

## Files and includes

- Source files are `.h` and `.cpp`. `#pragma once` goes after the file header.
- External headers (standard library, wxWidgets, doctest) come first, then a blank line, then padish headers grouped
  by layer under comment headers (`// Managers`, `// Engines`, ...).
- padish headers are included with paths relative to `src/`: `#include "clients/editorFrame.h"`.

```cpp
#include <string>
#include <wx/filename.h>

// Managers
#include "managers/document.h"

// Engines
#include "engines/encoding.h"
```

## C++ rules

- C++17. Use wxWidgets' file, path and thread classes (`wxFile`, `wxFileName`, `wxThread`) instead of
  `std::filesystem` and `std::thread`; a later Windows XP build depends on this.
- padish code doesn't throw. Expected failures, such as a missing file, no permission, or text that can't be
  encoded, come back as `<Noun>Result` structs.
- Events use `Bind()` with lambdas, never wxWidgets' event-table macros. Lambdas list their captures explicitly.
- `new` is only for this fixed list of things wxWidgets deletes: windows, sizers, menus and AUI art providers. A child
  window passed a parent is deleted by that parent; a top-level window (no parent) is deleted by wxWidgets after it
  closes; a sizer passed to `SetSizer()` is deleted by that window; a menu by the menu bar or menu it's added to; an
  art provider by the notebook given it. Everything else is a value or a `std::unique_ptr`, including what else
  wxWidgets takes ownership of, such as a drop target, a data object, a printout or the settings config: it's made
  with `std::make_unique` and handed over with `release()`.
- Text goes into and out of Scintilla only as raw bytes: `AddTextRaw` in, `GetCharacterPointer` with `GetLength` out
  (`GetTextRaw` makes one more copy). Never use `SetText` or `GetText`: they stop at the first NUL byte and convert to
  a wxString that takes 4 bytes per character. One exception: text dropped on a tab arrives as a wxString and goes in
  through `DoDropText`, which moves a selection dragged within the tab.

Banned:

- Nested ternaries
- `goto`
- Default lambda captures (`[=]`, `[&]`)
- `auto` where the type isn't spelled on the same line; iterators, lambdas, `std::make_unique` and structured bindings
  are fine
- Wrappers that only rename a library call
- Interfaces (abstract base classes) with only one implementation. Inheritance itself is allowed.

Allowed only with a comment saying why. The reason must be performance or correctness, never brevity.

- Templates or macros we write
- Operator overloading
- `reinterpret_cast` and `const_cast`
- Pointer arithmetic
- Bit manipulation
- Move-only signatures

Code should be readable by an amateur, but every line has a cost. Between two equally clear options, take the one with
less code.

## Comments

- Comment only what the code can't say: why, not what.
- No comments that narrate the next line, restate names, describe plans or history, or talk to a reviewer.
- Comments go above code, never beside it.

## Architecture (iDesign)

| Layer | Directory | Holds |
|-------|-----------|-------|
| Clients | `src/clients/` | The wxApp, windows, menus, dialogs, `EditorView` (the Scintilla control as tabs and the Settings previews show it), and `SyntaxStyler`, which sets Scintilla's lexer and applies themes |
| Managers | `src/managers/` | Coordination of engines and resource access: `DocumentManager`, `SessionManager`, `SettingsManager`, `ThemeManager` |
| Engines | `src/engines/` | Pure logic as free functions in a namespace, with no state and no I/O: encoding and line-ending detection and conversion, searching and replacing, finding where two texts differ, language detection (`LanguageEngine`), theme parsing (`ThemeEngine`), resolving a tab's editor settings (`EditorSettingsEngine`), reading vim and Emacs modelines (`ModelineEngine`) |
| Resource Access | `src/resource-access/` | All I/O: `FileResourceAccess`, `SettingsResourceAccess`, `UpdateResourceAccess` |
| Models | `src/models/` | Plain data passed between layers: `DocumentModel`, `SessionModel`, `SettingsModel`, `ThemeModel`, `ModelineModel`, `EditorSettingsModel`, `EditorOverridesModel`, the `Language` enum |
| Utils | `src/utils/` | Helpers any layer may call, and workarounds for library bugs, kept behind one function so only that function changes when the bug is gone: `AppUtil`, `ColourUtil`, `ConfigUtil`, `DialogUtil`, `FontUtil`, `IconUtil`, `PrintUtil`, `SpinCtrlUtil`, `UrlUtil` |

- Clients call managers. Managers call engines and resource access. Engines and resource access call neither each
  other nor anything above them. Models pass between all layers, and any layer may call utils.
- A util that needs wxWidgets' GUI library builds into the app, not `padishCore`, which the tests link without a GUI.
- Managers never touch Scintilla or other UI.
- Derive facts instead of storing copies. The modified flag comes from Scintilla's save point.

One recorded exception: `SettingsManager` and `SessionManager` use wxWidgets' `wxConfig` directly as their resource
access, because a class around it would only pass calls through. They take a `wxConfigBase&` so tests can pass a
temporary `wxFileConfig`. The settings config is a `SettingsResourceAccess`, a `wxFileConfig` that takes in what
another running copy saved, and `SettingsManager`'s writes take that type so none of them can skip it.

## Tests

- Tests use doctest and mirror `src/` under `tests/`. Helpers shared by several test files go in `tests/support/`.
- `tests/main.cpp` runs the tests after setting the same character locale as `PadishApp::OnInit()`.
- Engines, resource access, managers and the utils in `padishCore` are tested without a GUI.
- Resource access is tested against real temporary files, with no mocks.
- Everything runs under the `debug-sanitized` preset: `cmake --workflow --preset debug-sanitized`.
