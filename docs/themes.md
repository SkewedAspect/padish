# Themes

A theme sets the editor's colours: the background, the text, the caret, the selection, the line-number margin, and the
colour, bold and italic of each kind of highlighted text. padish has 44 built-in themes, and you can add your own as
`.ini` files.

- [Choosing a theme](#choosing-a-theme)
- [Built-in themes](#built-in-themes)
- [Adding your own themes](#adding-your-own-themes)
- [Theme files](#theme-files)
- [Roles](#roles)
- [Converted themes](#converted-themes)

## Choosing a theme

Open Settings (Padish > Settings…, or ⌘,). The Editor page has two lists: padish uses the Light Mode Theme while
it's in light mode and the Dark Mode Theme while it's in dark mode. The defaults are Padish Light and Padish Dark. A
theme you choose applies at once to every tab in every window.

Appearance, on the General page, decides padish's mode: Match System, the default, follows macOS and switches when
macOS does, while Light and Dark keep padish's windows in that mode whatever macOS is in.

The preview at the bottom of the page shows the theme for the mode padish is in now. To preview the other list's
theme, switch padish to that mode with Appearance: the preview follows, as the windows do. A theme takes the colours it
leaves out, such as Padish Light's background, from the system, so the preview can't show another mode's theme the way
that mode would.

Both lists are in name order, ignoring case, with your own themes sorted in among the built-in ones. The Light Mode
Theme list shows the themes for light mode and the Dark Mode Theme list the themes for dark mode, as each theme's file
says ([The `[theme]` section](#the-theme-section)). A theme whose file doesn't say is in both lists. Check Show All
Themes, below the lists, to list every theme in both; it isn't saved, so it's unchecked again after padish restarts. A
list always shows the theme chosen in it, so a dark theme you chose for light mode stays in the Light Mode Theme list.

## Built-in themes

### For light mode

- Catppuccin Latte
- Eclipse
- GitHub Light
- Gruvbox Light
- IDEA
- IntelliJ Light
- Juejin
- MDN-like
- One Light
- Padish Light
- Solarized Light
- SSMS
- Tomorrow
- TTCN
- Visual Studio Light
- XQ Light

### For dark mode

- Blackboard
- Catppuccin Mocha
- Cobalt
- colorForth
- Darcula
- Dracula
- GitHub Dark
- Gruvbox Dark
- ICEcoder
- Midnight
- Monokai
- Nord
- One Dark
- Padish Dark
- Pastel on Dark
- Railscasts
- Redux
- Rubyblue
- Solarized Dark
- The Matrix
- Tokyo Night
- Tomorrow Night
- Tomorrow Night Bright
- Tomorrow Night Eighties
- Twilight
- Vibrant Ink
- Visual Studio Dark
- XQ Dark

### Padish Light and Padish Dark

Padish Light and Padish Dark style only highlighted text, so the editor keeps the system's background, text and
selection colours.

### Sources

[THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) has the credits and licences.

- padish's own: Padish Light, Padish Dark and Redux.
- Solarized by Ethan Schoonover: Solarized Light and Solarized Dark.
- Gruvbox by Pavel Pertsev: Gruvbox Light and Gruvbox Dark.
- Tomorrow Theme by Chris Kempson: Tomorrow, Tomorrow Night, Tomorrow Night Bright and Tomorrow Night Eighties.
- JetBrains' colour schemes for IntelliJ IDEA: Darcula and IntelliJ Light.
- VS Code colour themes: Catppuccin Latte, Catppuccin Mocha, Dracula, GitHub Dark, GitHub Light, Monokai (VS Code's
  built-in version), Nord, One Dark, One Light, Tokyo Night, Visual Studio Dark and Visual Studio Light.
- CodeMirror 5's themes: Blackboard, Cobalt, colorForth, Eclipse, ICEcoder, IDEA, Juejin, MDN-like, Midnight, Pastel
  on Dark, Railscasts, Rubyblue, SSMS, The Matrix, TTCN, Twilight, Vibrant Ink, XQ Dark and XQ Light.

The source files of all 44 are in the repository's [resources/themes/](../resources/themes/) folder. To start a
theme of your own from one of them, copy it into your themes folder and give it a new name.

## Adding your own themes

Your themes are `.ini` files in the themes folder: `~/Library/Application Support/padish/themes/` on macOS,
`%APPDATA%\padish\themes\` on Windows and `~/.config/padish/themes/` on Linux. The Open Themes Folder button below
the theme lists opens it, and creates it first if it doesn't exist.

- A theme's name is its file name without the extension: `Paper.ini` is listed as Paper. The extension can be in any
  case, so `Paper.INI` works too.
- A file with the same name as a built-in theme, in the same capitalisation, replaces it. `Tomorrow.ini` replaces
  Tomorrow; `tomorrow.ini` is listed as a separate theme.
- The lists are read again whenever the Settings window comes to the front, so a file you add while Settings is open
  is listed when you switch back to it.

### Seeing changes to a theme

padish reads the file of the theme in use when a tab opens, when any setting changes, and when padish switches between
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

[theme]
appearance = light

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
error = #b91c1c bold squiggle
```

It leaves out the line-number colours and the `operator` role, so those get the defaults described below.

A theme file is in INI format, with three sections, `[theme]`, `[editor]` and `[roles]`. All three are optional. Lines
that start with `;` are comments.

Colours are written `#rrggbb`: a `#` followed by six hex digits, in upper or lower case.

### The `[theme]` section

`appearance` says which list in Settings the theme is in: `light` for the Light Mode Theme list, `dark` for the Dark
Mode Theme list. Without it, or with any other value, the theme is in both lists. The value is lowercase.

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

Each key is a role, a kind of highlighted text; [Roles](#roles) lists them. A value is a colour, the words `bold`,
`italic` and `squiggle`, or a mix of them, separated by spaces. The colour comes first if there is one. The words are
lowercase and can go in any order. `squiggle` draws a wavy line under the text, in the role's colour.

```ini
keyword = #9b2393 bold
comment = italic
string = #c41a16
heading = #0b4f79 italic bold
error = #d12f1b squiggle
```

A role with no colour uses the text colour. A role the theme doesn't list is plain text: the text colour, neither bold
nor italic, and no squiggle. Every built-in theme squiggles `error`.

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
- `strong` and `emphasis`: Markdown's bold (`**bold**`, `__bold__`) and italic (`*italic*`, `_italic_`) text. `strong`
  is always bold and `emphasis` always italic, even in a theme that leaves them out; a theme can give them a colour
  and the other style.
- `link`: Markdown links.
- `inserted` and `deleted`: added (`+`) and removed (`-`) lines in a diff.
- `error`: text padish can't make sense of, such as a string with no closing quote. C-family languages, Python, JSON,
  Lua, Perl, Ruby, shell scripts, YAML, TOML and Rust have it, as does JavaScript inside HTML. In a makefile it marks
  an unclosed `$(`, in YAML a tab in the indentation, and in HTML or XML a `<!` declaration padish doesn't know.

## Converted themes

`scripts/themes/convertTheme.ts` writes 35 of the built-in themes from their originals: the JetBrains, VS Code and
CodeMirror 5 themes, plus Tomorrow Night Bright and Tomorrow Night Eighties. The others are written by hand.

A converted theme differs from its original in places, because padish has one role for each kind of text. For
example, the `operator` role also colours brackets and punctuation, so the themes that colour operators, such as
Monokai, Dracula and the GitHub themes, colour braces too. Background images aren't kept; MDN-like's original has one.
Every converted theme squiggles `error`, and gives `strong` and `emphasis` the colours its original gives bold and
italic Markdown text, where it has them: TextMate's `markup.bold` and `markup.italic` scopes, JetBrains'
`MARKDOWN_BOLD` and `MARKDOWN_ITALIC`, and CodeMirror's `cm-strong` and `cm-em` classes.

### Running the converter

The converter needs Node 24 or later, which runs TypeScript directly. From the repository's root:

```sh
node scripts/themes/convertTheme.ts [--out <folder>] [theme name...]
```

With no names it converts every theme listed in `scripts/themes/themeSources.json`; with names, only those. It writes
the files to `resources/themes`, or to the folder after `--out`. Each source is pinned to a release or a commit, and
is downloaded once into `build/themeSources` and read from there after that.

It reads four formats:

- CodeMirror 5 theme CSS
- VS Code colour themes, which are JSON with comments, from a `.vsix` package or a plain file
- JetBrains colour schemes, which are XML
- Tomorrow Theme's vim colour files

For each theme it prints one line: whether the background is dark or light, the roles the source doesn't set, the
roles it left out because they would be invisible (contrast against the background below 1.3), and the faint roles
(contrast below 1.8). A role that is left out takes the text colour.

Each file it writes starts with two comment lines that name the theme, its source and homepage, and its licence, and
point to [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md). Its `appearance` is `dark` when white text has more
contrast against the background than black text, using the contrast ratio from the Web Content Accessibility
Guidelines (WCAG), and `light` otherwise. The converter replaces the whole file, so a change made by hand to a
converted theme is lost the next time the converter writes it.

### Adding a converted theme

1. Add an entry to `scripts/themes/themeSources.json`: copy an entry of the same format and change its fields. Every
   entry has a name, format, credit, homepage, licence and sources; a CodeMirror entry also has `className`, and a
   JetBrains entry `scheme` and `fragments`. A source inside a `.vsix` package names its file in the package with
   `member`.
2. Run the converter with the theme's name, and read the line it prints.
3. Add the theme's credit and licence to [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md).
4. Add the theme to the lists and the count in this file.

CMake builds in every `.ini` file in `resources/themes`, so the build needs no other change.
