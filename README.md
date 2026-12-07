# padish

A plain-text editor in the spirit of classic Notepad. It starts fast and doesn't try to be an IDE. There are tabs and
syntax highlighting, though. We're not animals.

padish is C++17 on wxWidgets, with Scintilla doing the actual editing.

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

## What it does

- Quit, or close the last window, with unsaved changes and they're still there next time. Set Restore Session to All
  Documents and every tab comes back.
- Highlighting for 29 languages, with 44 themes: one for light mode, one for dark, your pick of each.
- Find and replace, with PCRE2 regular expressions when you want them.
- Vim and Emacs modelines, read as you type.
- UTF-8, UTF-16 and Windows-1252, detected when a file opens, and Reopen with Encoding for when detection guesses
  wrong.
- Printing, with a preview.
- Files up to 2 GB.

## Status

Version 0.0.1. It runs on macOS, on Apple Silicon and Intel Macs. It also builds on Linux and Windows, but neither is
supported yet.
Expect rough edges, and [report them](#bugs).

## Documentation

- [Using padish](docs/guide.md): settings, modelines, languages, encodings, printing and the macOS keys
- [Themes](docs/themes.md): the built-in themes, and how to write your own
- [Building padish](docs/building.md): building, testing, formatting and linting
- [Conventions](docs/conventions.md): the style and architecture rules the code follows

## Bugs

Help > Report a Bug opens a GitHub issue with your version of padish and your system already filled in.

## License

MIT; see [LICENSE](LICENSE). Third-party licences are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), and About
Padish shows both.
