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
