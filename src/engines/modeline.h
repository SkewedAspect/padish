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
// How much of each line buildExcerpt() reads.
inline constexpr std::size_t EXCERPT_LINE_LENGTH = 4096;

// Reads an Emacs -*- line from the first line that isn't blank, or the one after it when that starts with #!, then
// vim modelines from the first and last five lines, as vim does by default. Each later setting wins over an earlier
// one, so vim's win over Emacs's.
ModelineModel parse(std::string_view text);

// The lines parse() and LanguageEngine::detect() read, with their line breaks, without reading the rest of the text:
// the first five, the Emacs line and the one after it, and the last ones. Both read the excerpt as they read the whole
// text, except for anything more than EXCERPT_LINE_LENGTH bytes into a line, and an Emacs line after more than 1,000
// blank lines, which isn't read at all.
std::string buildExcerpt(std::size_t lineCount, const LineReader& readLine);
}

//----------------------------------------------------------------------------------------------------------------------
