//----------------------------------------------------------------------------------------------------------------------
// Modeline Engine
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <string>
#include <string_view>

// Models
#include "models/modeline.h"

//----------------------------------------------------------------------------------------------------------------------

namespace ModelineEngine
{
// Reads an Emacs -*- line from the first line that isn't blank, or the one after it when that starts with #!, then
// vim modelines from the first and last five lines, as vim does by default. Each later setting wins over an earlier
// one, so vim's win over Emacs's. Only the first EXCERPT_LINE_LENGTH bytes of a line count, and an Emacs line after
// more than 1,000 blank lines isn't read, as an excerpt leaves both out.
ModelineModel parse(std::string_view text);

// The lines parse() and LanguageEngine::detect() read, each to EXCERPT_LINE_LENGTH bytes, with their line breaks,
// without reading the rest of the text: the first five, the Emacs line and the one after it, and the last ones. Both
// find in the excerpt what they find in the whole text.
std::string buildExcerpt(std::size_t lineCount, const LineReader& readLine);
}

//----------------------------------------------------------------------------------------------------------------------
