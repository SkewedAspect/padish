//----------------------------------------------------------------------------------------------------------------------
// Modeline
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>

// Models
#include "models/editorSettings.h"

//----------------------------------------------------------------------------------------------------------------------

// How much of a line modeline and language detection read. An excerpt of the text holds no more of any line, so they
// find in it what they find in the whole text.
inline constexpr std::size_t EXCERPT_LINE_LENGTH = 4096;

// One line of a text as an editor holds it, counted from 0: at most maxLength bytes of its text, then its line break,
// which the last line doesn't have.
using LineReader = std::function<std::string(std::size_t line, std::size_t maxLength)>;

// What a file's vim modelines and Emacs -*- line set. Empty values are ones they don't set.
struct ModelineModel
{
    // Tab width, Indent Using Spaces and word wrap.
    EditorOverridesModel overrides;

    // vim's shiftwidth. Empty follows the tab width.
    std::optional<int> indentWidth;

    // vim's filetype or syntax as written, or Emacs's mode in lowercase.
    std::optional<std::string> languageName;
};

//----------------------------------------------------------------------------------------------------------------------
