# Using padish

Most of padish works the way you'd guess. This page explains where a tab's settings come from, how padish picks a
file's language and encoding, how printing works, and which keys the editor takes on macOS.

- [Settings](#settings)
- [Editor settings](#editor-settings)
- [Languages](#languages)
- [Encodings](#encodings)
- [Printing](#printing)
- [Keys on macOS](#keys-on-macos)

## Settings

Settings has three pages. General has Appearance (Match System, Light or Dark), what Restore Session brings back
when padish starts, and whether windows show a status bar and a tab bar for a single tab. Closing the last window
quits padish, and keeps the session as quitting does. Editor has the font, the
themes and the editing defaults. Languages has each language's own settings. Changes take effect as you make them;
there's no OK button to forget. On Windows the window has OK and Cancel too, and Cancel puts back what it changed.

Themes have [a page of their own](themes.md).

### Font

The editor's font is Hack 12 pt until you choose another on the Editor page of Settings. Hack ships with padish
(`resources/fonts/`), so it needn't be installed. If it can't be loaded, padish uses the system's fixed-width font:
Menlo on macOS, Consolas or else Courier New on Windows, and fontconfig's Monospace on Linux.

A language can have a font of its own, chosen on the Languages page of Settings, and Format > Font… gives the current
tab a font of its own, which the session keeps. A tab's font wins over its language's, and a language's over the
Editor page's. Zoom In, Zoom Out and Actual Size in the View menu work on top of whichever font the tab shows.

## Editor settings

Word wrap, line numbers, tab width and Indent Using Spaces can be set at four levels, each overriding the ones before
it:

1. All languages: the Editing group on the Editor page of Settings. Tab width there is 2, 3, 4 or 8.
2. One language: the Languages page of Settings, with the language chosen in its list. Each of its values starts at
   "Same as Editor".
3. The file's modeline. padish reads vim modelines (`vim:`, `vi:` or `ex:`) in the first and last five lines, taking
   `ts`/`tabstop`, `sw`/`shiftwidth`, `et`/`noet` (`expandtab`), `wrap`/`nowrap`, and `ft`/`filetype` or
   `syn`/`syntax`. It reads an Emacs `-*-` line on the first line that isn't blank, or on the one after it when that
   starts with `#!`, taking `mode`, `tab-width` and `indent-tabs-mode`.
4. The tab. Word Wrap, Tab Width, Indent Using Spaces and Font in the Format menu, and Line Numbers in the View menu,
   change only the current tab. Format > Use Default Settings clears them all, so the tab follows the levels before
   it again. Zoom, line endings and the tab's language stay.

The status bar shows what the current tab ends up with: `Tabs: 4` when Tab inserts tab characters four columns wide,
`Spaces: 4` when it inserts four spaces. When a modeline gives the indent and the tab width different values, the
other one follows, as in `Tabs: 8, Indent: 4`.

padish reads a modeline as you type or undo it, and when it opens or reloads a file or saves it under a new name. It
never saves a modeline in your settings. A modeline more than 4 KB into its line is read when the file opens, but not
as you type.

## Languages

A tab's language decides its highlighting and which language's settings it takes. It's the one chosen from View >
Language, if any; else the one a modeline names; else the one the file's name gives (`CMakeLists.txt`, `.py`); else
the one a shebang on the first line names (`#!/usr/bin/env python3`). A shebang typed into a tab counts as soon as
it's typed, so an Untitled tab becomes a script without being saved first.

View > Language > Automatic, the first item, clears the tab's choice and names the language padish finds without one.
Choosing a language by name keeps it for the tab, through Save As and the next session, even when it's the language
padish found.

The Editor and Languages pages of Settings each end in a preview: a short sample shown the way a tab would show it,
with the page's settings and the theme for the mode padish is in.

## Encodings

padish reads and writes UTF-8, UTF-8 with a BOM, UTF-16 LE and UTF-16 BE with a BOM, and Windows-1252. It detects a
file's encoding as it opens it: a BOM decides it, and a file without one is UTF-8 when it can be, else Windows-1252.
The status bar shows the encoding, and saving keeps it.

- Format > Encoding chooses the encoding the next save writes. The text doesn't change, but the tab shows as unsaved,
  and Undo goes back to the encoding before. When the new encoding has no character for some of the text, padish
  says where and keeps the encoding it had.
- File > Reopen with Encoding reads the file again in the encoding chosen, for a file detection got wrong, such as a
  UTF-8 file with one stray byte, which reads as Windows-1252. Bytes the encoding can't read show as �, which saving
  writes back; padish says how many there are and moves the caret to the first. Undo brings back the text and the
  encoding from before. UTF-8 is listed once, since a BOM doesn't change how it reads: a file with one keeps it.

The session keeps the encoding each file was read in, so a reopened file opens the same way next time unless it has
changed since.

## Printing

File > Print prints the current tab, and File > Page Setup chooses the paper and orientation, which padish keeps
until it quits, with 15 mm margins. A printout is in the Light Mode Theme's colours on white, whichever mode padish is
in, with the tab's font at its size and its tab width, and its line numbers when the tab shows them. Long lines wrap
at a word. Each page has the tab's name above the text and "Page 1 of 3" below it.

File > Print Preview shows the pages in a window of their own, and the other windows can't be used until it's closed
with its Close button, Escape, or Control+W (Command+W on macOS). It always shows the whole tab, and its Print button
prints the whole tab.

When the tab has a selection, the print dialog on Windows offers to print only that.

## Keys on macOS

On macOS the editor takes the keys macOS's own text fields do:

- Option with Left or Right moves by word, Option+Delete deletes the word before the caret, and Option+Forward Delete
  (Fn+Option+Delete on a laptop) deletes to the end of the word.
- Command with Left or Right moves to the start or end of the line as it's wrapped on screen, Command with Up or Down
  to the start or end of the file, Command+Delete deletes to the line's start, and Command+Forward Delete to its end.
- Option with Up or Down moves by paragraph, a paragraph being lines between blank lines.
- Control+A and E go to the line's start and end, B and F move a character, P and N a line, V a page down; D and H
  delete forward and back, K deletes to the line's end, and L scrolls the caret's line to the middle.

Shift with any of the moves selects as it goes. Control+K doesn't keep what it deletes for Control+Y. Home and End go
to the line's start and end.
