# Themes

A theme sets the editor's colours: the background, the text, the caret, the selection, the line-number margin, and the
colour, bold and italic of each kind of highlighted text. padish has eight built-in themes, and you can add your own as
`.ini` files.

- [Choosing a theme](#choosing-a-theme)
- [Built-in themes](#built-in-themes)
- [Adding your own themes](#adding-your-own-themes)
- [Theme files](#theme-files)
- [Roles](#roles)

## Choosing a theme

Open Settings (Padish > Settings…, or ⌘,). The General page has two lists: padish uses the Light Mode Theme while macOS
is in light mode and the Dark Mode Theme while it's in dark mode, and switches between them when macOS does. The
defaults are Padish Light and Padish Dark. Both lists show every theme, and a theme you choose applies at once to every
tab in every window.

## Built-in themes

- Gruvbox Dark
- Gruvbox Light
- Padish Dark
- Padish Light
- Solarized Dark
- Solarized Light
- Tomorrow
- Tomorrow Night

Padish Light and Padish Dark style only highlighted text, so the editor keeps the system's background, text and
selection colours.

The source files of all eight are in the repository's [resources/themes/](../resources/themes/) folder. To start a
theme of your own from one of them, copy it into your themes folder and give it a new name.

## Adding your own themes

Your themes are `.ini` files in the themes folder, `~/Library/Application Support/padish/themes/`. The Open Themes
Folder button below the theme lists opens it in Finder, and creates it first if it doesn't exist.

- A theme's name is its file name without the extension: `Paper.ini` is listed as Paper. The extension can be in any
  case, so `Paper.INI` works too.
- A file with the same name as a built-in theme, in the same capitalisation, replaces it. `Tomorrow.ini` replaces
  Tomorrow; `tomorrow.ini` is listed as a separate theme.
- The lists are read again whenever the Settings window comes to the front, so a file you add while Settings is open
  is listed when you switch back to it.

### Seeing changes to a theme

padish reads the file of the theme in use when a tab opens, when any setting changes, and when macOS switches between
light and dark mode. After you edit the theme you're using, choose another theme and then yours again to see the change.

### When a theme's file is deleted

If the file of the theme you chose is gone, padish uses Padish Light or Padish Dark in its place, and the list in
Settings shows that theme. Your setting keeps the old name, so the theme comes back if the file does.

### Encoding

Save a theme file as UTF-8, with or without a byte order mark, or as UTF-16 with a byte order mark, which is how Windows
Notepad saves UTF-16. A file that isn't valid UTF-8 and has no byte order mark is read as Windows-1252.

## Theme files

This file, saved as `Paper.ini` in the themes folder, is a complete theme:

```ini
; Paper: dark text on warm white.

[editor]
background = #fbf8f1
text = #2e2a24
caret = #c2410c
selection = #e8dcc4

[roles]
comment = #8a8170 italic
string = #2f6f3e
number = #9a3412
keyword = #7c2d92 bold
type = #1d4f91
preprocessor = #8a5a00
tag = #1d4f91
attribute = #8a5a00
heading = bold
link = #1d4f91
inserted = #2f6f3e
deleted = #b91c1c
error = #b91c1c bold
```

It leaves out the line-number colours and the `operator` role, so those get the defaults described below.

A theme file is in INI format, with two sections, `[editor]` and `[roles]`. Both are optional. Lines that start with `;`
are comments.

Colours are written `#rrggbb`: a `#` followed by six hex digits, in upper or lower case.

### The `[editor]` section

Each key takes one colour.

| Key | Sets the colour of | If the theme leaves it out |
|-----|--------------------|----------------------------|
| `background` | The editor's background | The system's background colour for text |
| `text` | Text that isn't highlighted, and roles with no colour | The system's text colour |
| `caret` | The caret | The text colour |
| `selection` | The background of selected text. Selected text keeps its own colours. | The system's selection colour |
| `lineNumberBackground` | The line-number margin | The text colour, blended 6% into the background |
| `lineNumberText` | The line numbers | Halfway between the text colour and the line-number background |

### The `[roles]` section

Each key is a role, a kind of highlighted text; [Roles](#roles) lists them. A value is a colour, the word `bold`, the
word `italic`, or a mix of them, separated by spaces. The colour comes first if there is one. `bold` and `italic` are
lowercase and can go in either order.

```ini
keyword = #9b2393 bold
comment = italic
string = #c41a16
heading = #0b4f79 italic bold
```

A role with no colour uses the text colour. A role the theme doesn't list is plain text: the text colour, neither bold
nor italic.

### Keys and values padish skips

padish skips a key it doesn't know. If any part of a value can't be read, padish skips the whole value and treats the
key as left out. Comments only work on their own line, so this value is skipped and keywords are plain text:

```ini
keyword = #ff0000 ; red
```

These values are skipped too: `#f00` (three digits), `Bold` (capital B), `bold #ff0000` (colour after a word), and
`background = #ffffff bold` (an `[editor]` key takes only a colour).

## Roles

padish matches each language's highlighting to the same set of roles, so one theme colours every language. `comment`,
`string`, `number` and `keyword` cover what their names say in every language that has them, plus the extras listed
here. C-family languages are C, C++, C#, Go, Java, JavaScript, TypeScript and Swift, which padish highlights the same
way.

- `comment`: comments. Also Markdown block quotes, Perl and Ruby documentation (POD), data after `__END__` or
  `__DATA__` in Perl and Ruby, and lines in a diff that aren't part of a change, such as `Only in ...`.
- `string`: strings and character literals, including raw strings, template literals and here-documents. Also regular
  expression literals in JavaScript, TypeScript, Perl and Ruby (`/ab+c/`), HTML attribute values, CDATA sections,
  Markdown code spans and code blocks, and YAML block text (the indented lines after `key: |` or `key: >`).
- `number`: numbers. Also Ruby symbols (`:name`), CSS property values (`10px`, `red`), and TOML dates and times.
- `keyword`: words in the language's keyword list (`if`, `return`, `class`), and the constants of JSON, YAML and TOML
  (`true`, `false`, `null`). Also HTML entities (`&amp;`), the word after `<!` in a declaration (`DOCTYPE`), CSS
  pseudo-classes, pseudo-elements and `!important`, makefile targets, CMake commands (`add_executable`), and the
  `diff` and `Index:` lines in a diff.
- `type`: types and built-in names: types in C, C++, C#, Go, Java, Swift, Rust and SQL (`size_t`, `String`, `Vec`,
  `varchar`), built-in objects in JavaScript and TypeScript (`Promise`, `console`), and built-in functions in Python, Go
  and Lua (`print`, `len`). Also the class name after `class` in Python and Ruby, Ruby module names, CSS class and ID
  selectors (`.note`, `#main`), external commands in batch files (`xcopy`, `git`), CMake variable references
  (`${NAME}`), YAML anchors and aliases (`&base`, `*base`), and changed lines (starting with `!`) in a diff.
- `preprocessor`: preprocessor lines in C-family languages (`#include`, `#if`). Also Python decorators (`@property`),
  the `<?xml ?>` declaration and the `<?php`, `?>`, `<%` and `%>` markers in HTML, XML and PHP, CSS at-rules
  (`@media`, `@import`), batch labels (`:loop`), diff position lines (`@@ -1,4 +1,5 @@`), makefile lines that start
  with `!` (`!include`), and Rust macros (`println!`).
- `operator`: operators and punctuation in most languages. Also the `@` that hides a command in a batch file
  (`@echo off`), Markdown list markers (`-`, `1.`) and horizontal rules (`---`), and the `=` in INI files.
- `tag`: HTML and XML tags, including ones HTML doesn't define (`<div>`, `</div>`, `<my-widget>`), the `<!` and `>`
  around a declaration such as `<!DOCTYPE html>`, and CSS element selectors (`p`, `h1`).
- `attribute`: HTML and XML attributes (`href`), the name after the keyword in a declaration (`html` in
  `<!DOCTYPE html>`), CSS properties (`color`) and attribute selectors (`[href]`), JSON property names, INI and TOML
  keys, YAML keys, CMake parameters (`PRIVATE`, `REQUIRED`), and Rust lifetimes (`'a`).
- `heading`: Markdown headings, INI sections (`[editor]`) and TOML tables, YAML document markers (`---` and `...`), and
  the file lines at the top of a diff (`--- a/main.c`, `+++ b/main.c`).
- `link`: Markdown links.
- `inserted` and `deleted`: added (`+`) and removed (`-`) lines in a diff.
- `error`: text padish can't make sense of, such as a string with no closing quote. C-family languages, Python, JSON,
  Lua, Perl, Ruby, shell scripts, YAML, TOML and Rust have it, as does JavaScript inside HTML. In a makefile it marks
  an unclosed `$(`, in YAML a tab in the indentation, and in HTML or XML a `<!` declaration padish doesn't know.
