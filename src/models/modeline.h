//----------------------------------------------------------------------------------------------------------------------
// Modeline
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <optional>
#include <string>

// Models
#include "models/editorSettings.h"

//----------------------------------------------------------------------------------------------------------------------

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
