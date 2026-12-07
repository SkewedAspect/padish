//----------------------------------------------------------------------------------------------------------------------
// Find
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <string>
#include <vector>
#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

struct FindOptions
{
    wxString text;

    // With a regular expression, \0 to \9 insert the match and its groups, and \n, \r, \t and \\ insert those
    // characters.
    wxString replacement;

    bool useMatchCase = false;
    bool useWholeWords = false;
    bool useRegularExpression = false;
};

enum class FindDirection
{
    NEXT,
    PREVIOUS,
};

enum class SearchStatus
{
    FOUND,
    NOT_FOUND,
    INVALID_PATTERN,

    // PCRE2 stopped because the search needed more backtracking or memory than its limits allow.
    TOO_COMPLEX,
};

// Byte offsets into UTF-8 text, which are also the editor's positions.
struct SearchMatch
{
    std::size_t start = 0;
    std::size_t end = 0;
};

struct Replacement
{
    std::size_t start = 0;
    std::size_t end = 0;

    // UTF-8.
    std::string text;
};

struct SearchResult
{
    SearchStatus status = SearchStatus::NOT_FOUND;

    // Set when the status is FOUND. Replace All finds every match and replaces them, so it leaves this empty.
    SearchMatch match;

    // Set when the status is INVALID_PATTERN: PCRE2's description of the problem.
    std::string patternError;
};

struct ReplacementResult
{
    SearchStatus status = SearchStatus::NOT_FOUND;

    // Set when the status is FOUND.
    Replacement replacement;

    // Set when the status is INVALID_PATTERN: PCRE2's description of the problem.
    std::string patternError;
};

struct ReplaceResult
{
    SearchStatus status = SearchStatus::NOT_FOUND;

    // Set when the status is FOUND, in the order they appear in the text.
    std::vector<Replacement> replacements;

    // Set when the status is INVALID_PATTERN: PCRE2's description of the problem.
    std::string patternError;
};

//----------------------------------------------------------------------------------------------------------------------
