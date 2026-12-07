//----------------------------------------------------------------------------------------------------------------------
// Language Engine
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <optional>
#include <string_view>

// Models
#include "models/language.h"

//----------------------------------------------------------------------------------------------------------------------

namespace LanguageEngine
{
// Tries the whole file name, then its extension, then the interpreter a shebang in the first EXCERPT_LINE_LENGTH bytes
// of the text's first line names. fileName is UTF-8, without the folder.
Language detect(std::string_view fileName, std::string_view text);

// The name the session and settings files store a language by.
std::string_view toKey(Language language);
std::optional<Language> fromKey(std::string_view key);

// A vim filetype or an Emacs mode name, in any case. Empty for a language padish doesn't highlight.
std::optional<Language> fromModelineName(std::string_view name);
}

//----------------------------------------------------------------------------------------------------------------------
