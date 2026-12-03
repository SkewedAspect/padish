# Samples

Files to open in padish when testing it by hand; the automated tests don't use them. `.gitattributes` marks them
`-text`, so git keeps their line endings, BOMs and encodings byte for byte.

Larger files aren't committed. `scripts/makeLargeSamples.py` writes them to `build/samples/`, the same bytes on every
machine:

| File | Contents |
|------|----------|
| `text10MB.txt`, `text100MB.txt` | Numbered lines of random words, LF endings |
| `longLine50MB.txt` | The same words on one line with no newline |

## Find

### `find.txt`

UTF-8 with LF endings. The first four lines have `the` on its own and inside longer words, the next three are names
with dates, and the last is `café Café CAFÉ cafe`.

- Find `the` with Whole Words on and Match Case off: 4 matches. `theme`, `then`, `there` and `three` are skipped.
  Turn Match Case on and `The` is skipped as well, leaving 3.
- Find `(\w+) (\w+), (\d{4})` with Regular Expression on and replace with `\2, \1 (\3)`: `Ada Lovelace, 1815-12-10`
  becomes `Lovelace, Ada (1815)-12-10`.
- Find `café` with Match Case off: matches `café`, `Café` and `CAFÉ`, not `cafe`.
- Find `^` with Regular Expression on and Replace All with `> ` (a greater-than sign and a space): every line starts
  with `> `, including the empty last line after the final newline.

### `emptyMatch.txt`

The 4 bytes `xx a`, with no newline.

- Find `x*` with Regular Expression on and Replace All with `-`: the text becomes `-- -a-`, the same result as Perl
  and JavaScript.

### `longLine.txt`

One 64 KB line of random words, ending with `the end`.

- With the cursor at the start, find `.*padish` with Regular Expression on: the selection runs to the last `padish`
  on the line.

A regex engine that recurses once per character crashes on a line this long, as libstdc++'s `std::regex` does past
about 25 KB. Try it on Linux in particular.

## Line endings

| File | Lines | Status bar |
|------|-------|------------|
| `crlf.txt` | `first line`, `second line`, `third line` | CRLF |
| `cr.txt` | The same three lines | CR |
| `mixedLineEndings.txt` | `lf`, `crlf`, `cr`, `lf again`, ending in LF, CRLF, CR and LF | Mixed |

In `crlf.txt`, with Regular Expression on:

- `$` matches at the end of each line, before the CR.
- `\R` selects the whole CRLF.
- No match starts or ends between the CR and the LF.
- Find `^` and Replace All with `> `: every line starts with `> `, including the empty last line, and the line endings
  stay CRLF.

## Encodings

`utf8.txt`, `utf8BOM.txt`, `utf16LE.txt` and `utf16BE.txt` hold the same two lines, `Hello, wörld 👋` and
`second line`, with LF endings. The UTF-16 files start with a BOM and store the 👋 as a surrogate pair.

| File | Status bar |
|------|------------|
| `utf8.txt` | UTF-8 |
| `utf8BOM.txt` | UTF-8 with BOM |
| `utf16LE.txt` | UTF-16 LE |
| `utf16BE.txt` | UTF-16 BE |
| `windows1252.txt` | Windows-1252 |

`windows1252.txt` holds `café — €5` and `naïve “quotes”`. The €, em dash and curly quotes are bytes in the range
0x80 to 0x9F, where Windows-1252 differs from ISO-8859-1, so they show correctly only if padish decodes the file as
Windows-1252.

`strayByte.txt` is UTF-8 with one Windows-1252 byte, the é in its first line, so padish reads it as Windows-1252:
the status bar says so, the first line's `café` is right, and the second line's `naïve` and `€5` show as `naÃ¯ve`
and `â‚¬5`.

- File > Reopen with Encoding > UTF-8: padish says some of the file isn't UTF-8, in 1 place, and the caret is on the
  first line where `café` is now `caf�`. The second line is right and the status bar says UTF-8.
- Undo: the Windows-1252 reading comes back, with Windows-1252 in the status bar.

Format > Encoding changes what a save writes, not the text. On `utf8.txt`:

- Choose UTF-16 LE: the tab and title show it unsaved and the status bar says UTF-16 LE. Undo goes back to UTF-8 and
  saved; Redo forward again. Saving writes the file in UTF-16 LE, starting `FF FE`.
- Choose Windows-1252: padish says Windows-1252 has no character for “👋” and moves the caret to it. The encoding
  stays as it was.
