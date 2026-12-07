//----------------------------------------------------------------------------------------------------------------------
// Search Engine
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <string_view>

// Models
#include "models/find.h"

//----------------------------------------------------------------------------------------------------------------------

// Searches UTF-8 text with PCRE2, in Perl's syntax. A match can span lines. Plain text is searched the same way, with
// every character taken literally.
namespace SearchEngine
{
// The first match that starts at or after from, wrapping around to the start of the text. An empty match at from
// doesn't count, so searching again from the end of a match moves on.
SearchResult findNext(std::string_view text, std::size_t from, const FindOptions& options);

// The last match that ends at or before from, wrapping around to the end of the text. An empty match at from doesn't
// count.
SearchResult findPrevious(std::string_view text, std::size_t from, const FindOptions& options);

// The replacement for the text from start to end, when that text is the match found at start. An empty match at start
// doesn't count unless start and end are the same, as findNext() passes over it.
ReplacementResult findReplacement(std::string_view text, std::size_t start, std::size_t end,
                                  const FindOptions& options);

// A replacement for every match, found the way Perl and JavaScript find them for a global replace: after an empty
// match, a longer match at the same place is tried before moving on one character.
ReplaceResult listReplacements(std::string_view text, const FindOptions& options);
}

//----------------------------------------------------------------------------------------------------------------------
