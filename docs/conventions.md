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
- Result types are `<Noun>Result`. Data passed between layers is a `<Noun>Model` struct, except for small values
  named for the one thing they hold, such as `FileStamp`, `FindOptions` and `TextChange`.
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
wxWidgets class they derive from instead: `EditorFrame` is a `wxFrame`, `PadishApp` is a `wxApp`. A client class that
derives from nothing, and a client namespace, is named for what it does: `SessionKeeper`, `SyntaxStyler`,
`AppSettings`, `DocumentLabels`. Multi-word directories are kebab-case: `resource-access`.

## Files and includes

- Source files are `.h` and `.cpp`. `#pragma once` goes after the file header.
- External headers (standard library, wxWidgets, doctest) come first, then a blank line, then padish headers grouped
  by layer under comment headers (`// Managers`, `// Engines`, ...).
- padish headers are included with paths relative to `src/`: `#include "clients/editorFrame.h"`.
- A class too long for one file splits by concern into `<class><Concern>.cpp`, declared in the class's one header:
  `editorFrameMenus.cpp` builds `EditorFrame`'s menus. IDs or constants both files need go in a header of their own,
  as `editorFrameCommands.h` holds the frame's command IDs.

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
  encoded, come back as `<Noun>Result`s.
- A result that is one of several outcomes is a `std::variant` of small structs, in a namespace named for the
  result: `DocumentLoadResult` is one of `DocumentLoad::Loaded`, `DocumentLoad::Failed`, `DocumentLoad::TooLarge`
  and `DocumentLoad::OutOfMemory`. Read it with `std::visit` and `Overloaded` (`utils/overloaded.h`), which doesn't
  compile while an outcome has no lambda, or with `std::get_if` where only one outcome matters.
- An enum padish lists or stores has its values listed in order right below it, as `LANGUAGES` lists `Language`,
  with a `static_assert` through `EnumUtil::isInEnumOrder()`. Formatting a value is a `switch`, so `-Wswitch` points
  at each one a new value needs. Reading a value loops over the list.
- wxWidgets' log is off, from `PadishApp::OnInit()`. Its GUI target shows errors in dialogs of its own, and logging
  can change the system's error code before padish reads it. padish reports what goes wrong through results and
  `DialogUtil`.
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

Testing and combining a library's flag constants isn't the bit manipulation that list means, and needs no comment.
`bugprone-signed-bitwise` rejects a signed operand that isn't a literal, so a getter's flags are cast to
`unsigned int` before they're tested, and so is the first of an enum's flags when three or more are combined:
`static_cast<unsigned int>(wxAUI_NB_TOP) | wxAUI_NB_TAB_MOVE | wxAUI_NB_SCROLL_BUTTONS`.

Code should be readable by an amateur, but every line has a cost. Between two equally clear options, take the one with
less code.

## Comments

- Comment only what the code can't say: why, not what.
- No comments that narrate the next line, restate names, describe plans or history, or talk to a reviewer.
- Comments go above code, never beside it.

## Architecture (iDesign)

| Layer | Directory | Holds |
|-------|-----------|-------|
| Clients | `src/clients/` | Who uses padish: the app, its windows, menus and dialogs, and the classes and namespaces that serve them through wxWidgets' GUI library, such as `EditorFrame`, `EditorView`, `SessionKeeper`, `SyntaxStyler`, `AppSettings` and `AppInfo` |
| Managers | `src/managers/` | What padish does: each owns the steps of a family of use cases and calls engines, resource access and other managers for them, such as `DocumentManager`, `SessionManager` and `UpdateManager` |
| Engines | `src/engines/` | How a piece of padish's work is done: free functions in a namespace with no state and no I/O, such as `EncodingEngine`, `SearchEngine` and `ModelineEngine` |
| Resource Access | `src/resource-access/` | All I/O, behind operations named for what padish needs, such as `FileResourceAccess` and `EditorSettingsResourceAccess` |
| Models | `src/models/` | Plain data passed between layers: models, results, and enums with their value lists |
| Utils | `src/utils/` | Code that would work unchanged in another wxWidgets app, and workarounds for library bugs, kept behind one function so only that function changes when the bug is gone, such as `DialogUtil`, `TextUtil` and `AppUtil`. padish's own facts, such as its data folder, version and links, belong to a client: `AppInfo` |

- Clients call managers. Managers call engines, resource access and other managers. Engines and resource access call
  neither each other nor anything above them. Models pass between all layers, and any layer may call utils.
- A manager is a namespace of free functions, unless it holds state: `UpdateManager` is a class, since it keeps the
  update's status between checks.
- Searching, replacing and diffing need the editor's text, which only a client can reach, so `DocumentManager`
  passes those calls on to their engines. Clients still call the manager.
- A util that needs wxWidgets' GUI library builds into the app, not `padishCore`, which the tests link without a GUI.
- Managers never touch Scintilla or other UI.
- Derive facts instead of storing copies. The modified flag comes from Scintilla's save point.

One recorded exception: `SettingsManager` and `SessionManager` use wxWidgets' `wxConfig` directly as their resource
access, because a class around it would only pass calls through. They take a `wxConfigBase&` so tests can pass a
temporary `wxFileConfig`. The settings config is a `SettingsResourceAccess`, a `wxFileConfig` that takes in what
another running copy saved, and `SettingsManager`'s writes take that type so none of them can skip it.

## Tests

- Tests use doctest and mirror `src/` under `tests/`. Helpers shared by several test files go in `tests/support/`.
- `tests/main.cpp` runs the tests after setting the same character locale as `PadishApp::OnInit()`, and turns
  logging off as it does.
- Engines, resource access, managers and the utils in `padishCore` are tested without a GUI.
- Resource access is tested against real temporary files, with no mocks.
- Everything runs under the `debug-sanitized` preset: `cmake --workflow --preset debug-sanitized`.
