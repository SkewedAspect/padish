//----------------------------------------------------------------------------------------------------------------------
// Search Engine
//----------------------------------------------------------------------------------------------------------------------

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <pcre2.h>
#include <utility>

// Engines
#include "engines/search.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// Searching backwards first looks at the line up to the search's start. While that finds nothing, it widens to whole
// lines reaching back this many bytes, then twice as many, and so on.
constexpr std::size_t FIRST_WINDOW_SIZE = 4096;

// PCRE2's JIT keeps its backtracking on this stack. A search that needs more counts as too complex.
constexpr std::size_t JIT_STACK_START_SIZE = 32UL * 1024;
constexpr std::size_t JIT_STACK_MAX_SIZE = 32UL * 1024 * 1024;

bool isASCIIAlphanumeric(char character)
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
           (character >= '0' && character <= '9');
}

// PCRE2_LITERAL can't be combined with PCRE2_UCP, which Whole Words needs to count letters outside ASCII as parts of
// words. A backslash before an ASCII character other than a letter or digit makes it literal, and every other
// character is literal already.
std::string buildLiteralPattern(const std::string& text)
{
    std::string pattern;
    pattern.reserve(text.size() * 2);
    for(const char character : text)
    {
        const bool isASCII = static_cast<unsigned char>(character) < 0x80;
        if(isASCII && !isASCIIAlphanumeric(character))
        {
            pattern += '\\';
        }
        pattern += character;
    }
    return pattern;
}

// The offset just past the character at offset. A CRLF is one character, as it is to PCRE2's newline setting.
std::size_t findNextCharacter(std::string_view text, std::size_t offset)
{
    if(text[offset] == '\r' && offset + 1 < text.size() && text[offset + 1] == '\n')
    {
        return offset + 2;
    }
    offset += 1;

    // A match must start on a whole character. UTF-8 continuation bytes look like 10xxxxxx.
    while(offset < text.size() && (static_cast<unsigned char>(text[offset]) & 0xC0U) == 0x80U)
    {
        offset += 1;
    }
    return offset;
}

// PCRE2 matches ^ and $ between the CR and LF of a CRLF when a search starts there, and \n matches the LF on its own.
// The editor can't put a position inside a CRLF.
bool isInsideCRLF(std::string_view text, std::size_t offset)
{
    return offset > 0 && offset < text.size() && text[offset - 1] == '\r' && text[offset] == '\n';
}

std::size_t findLineStart(std::string_view text, std::size_t offset)
{
    if(offset == 0)
    {
        return 0;
    }
    const std::size_t lineBreak = text.find_last_of("\r\n", offset - 1);
    return lineBreak == std::string_view::npos ? 0 : lineBreak + 1;
}

// \n, \r, \t and \\ in a replacement stand for those characters. Any other escape is kept as it is.
void appendEscape(std::string& text, char escaped)
{
    switch(escaped)
    {
        case 'n':
            text += '\n';
            return;
        case 'r':
            text += '\r';
            return;
        case 't':
            text += '\t';
            return;
        case '\\':
            text += '\\';
            return;
        default:
            text += '\\';
            text += escaped;
            return;
    }
}

//----------------------------------------------------------------------------------------------------------------------
// Pattern
//----------------------------------------------------------------------------------------------------------------------

// A compiled pattern, with the memory PCRE2 needs to match it. PCRE2 takes its options as bit flags and its text as
// unsigned bytes, hence the bit operations and casts.
class Pattern
{
public:
    explicit Pattern(const FindOptions& options);

    bool isValid() const;
    std::string getError() const;

    // PCRE2's result: one more than the highest group set, PCRE2_ERROR_NOMATCH, or another error. The match starts no
    // later than offsetLimit, and neither starts nor ends inside a CRLF.
    int match(std::string_view text, std::size_t offset, std::uint32_t matchOptions, std::size_t offsetLimit);

    // Both of these describe the last successful match.
    SearchMatch getMatch() const;
    std::string buildReplacement(std::string_view text) const;

    // Calls onMatch with each match from offset on, as listReplacements() describes, until onMatch returns false.
    // Returns false when PCRE2 stopped with an error.
    bool forEachMatch(std::string_view text, std::size_t offset, std::size_t offsetLimit,
                      const std::function<bool(const SearchMatch&)>& onMatch);

private:
    std::unique_ptr<pcre2_code, decltype(&pcre2_code_free)> _code{ nullptr, &pcre2_code_free };
    std::unique_ptr<pcre2_jit_stack, decltype(&pcre2_jit_stack_free)> _jitStack{ nullptr, &pcre2_jit_stack_free };
    std::unique_ptr<pcre2_match_context, decltype(&pcre2_match_context_free)> _matchContext{
        nullptr, &pcre2_match_context_free
    };
    std::unique_ptr<pcre2_match_data, decltype(&pcre2_match_data_free)> _matchData{ nullptr, &pcre2_match_data_free };

    std::string _replacement;
    bool _useRegularExpression = false;
    int _errorCode = 0;
    int _lastResult = 0;
};

Pattern::Pattern(const FindOptions& options)
    : _replacement(options.replacement.utf8_string()),
      _useRegularExpression(options.useRegularExpression)
{
    const std::string text = options.text.utf8_string();
    const std::string pattern = options.useRegularExpression ? text : buildLiteralPattern(text);

    // ^ and $ match at the start and end of each line. PCRE2_ALT_CIRCUMFLEX lets ^ match on the empty line after a
    // final line break too, which the editor shows as a line.
    std::uint32_t compileOptions = PCRE2_UTF | PCRE2_MATCH_INVALID_UTF | PCRE2_UCP | PCRE2_MULTILINE |
                                   PCRE2_ALT_CIRCUMFLEX | PCRE2_USE_OFFSET_LIMIT;
    if(!options.useMatchCase)
    {
        compileOptions |= PCRE2_CASELESS;
    }

    const std::unique_ptr<pcre2_compile_context, decltype(&pcre2_compile_context_free)> context(
        pcre2_compile_context_create(nullptr), &pcre2_compile_context_free);

    // The editor keeps a file's line endings, which can be LF, CRLF or CR.
    pcre2_set_newline(context.get(), PCRE2_NEWLINE_ANYCRLF);
    if(options.useWholeWords)
    {
        pcre2_set_compile_extra_options(context.get(), PCRE2_EXTRA_MATCH_WORD);
    }

    PCRE2_SIZE errorOffset = 0;
    _code.reset(pcre2_compile(reinterpret_cast<PCRE2_SPTR>(pattern.data()), pattern.size(), compileOptions, &_errorCode,
                              &errorOffset, context.get()));
    if(_code == nullptr)
    {
        return;
    }

    // When JIT compiling fails, PCRE2 matches with its interpreter instead.
    pcre2_jit_compile(_code.get(), PCRE2_JIT_COMPLETE);
    _jitStack.reset(pcre2_jit_stack_create(JIT_STACK_START_SIZE, JIT_STACK_MAX_SIZE, nullptr));
    _matchContext.reset(pcre2_match_context_create(nullptr));
    pcre2_jit_stack_assign(_matchContext.get(), nullptr, _jitStack.get());
    _matchData.reset(pcre2_match_data_create_from_pattern(_code.get(), nullptr));
}

bool Pattern::isValid() const
{
    return _code != nullptr;
}

std::string Pattern::getError() const
{
    std::array<PCRE2_UCHAR, 256> message{};
    const int length = pcre2_get_error_message(_errorCode, message.data(), message.size());
    if(length < 0)
    {
        return {};
    }
    return { reinterpret_cast<const char*>(message.data()), static_cast<std::size_t>(length) };
}

int Pattern::match(std::string_view text, std::size_t offset, std::uint32_t matchOptions, std::size_t offsetLimit)
{
    pcre2_set_offset_limit(_matchContext.get(), offsetLimit);
    while(true)
    {
        _lastResult = pcre2_match(_code.get(), reinterpret_cast<PCRE2_SPTR>(text.data()), text.size(), offset,
                                  matchOptions, _matchData.get(), _matchContext.get());
        if(_lastResult < 0)
        {
            return _lastResult;
        }

        const SearchMatch found = getMatch();
        if(!isInsideCRLF(text, found.start) && !isInsideCRLF(text, found.end))
        {
            return _lastResult;
        }
        offset = findNextCharacter(text, found.start);
        matchOptions = 0;
    }
}

// PCRE2 gives each group's start and end as a pair in a C array, the whole match first.
SearchMatch Pattern::getMatch() const
{
    const PCRE2_SIZE* offsets = pcre2_get_ovector_pointer(_matchData.get());
    return { offsets[0], offsets[1] };
}

std::string Pattern::buildReplacement(std::string_view text) const
{
    if(!_useRegularExpression)
    {
        return _replacement;
    }

    const PCRE2_SIZE* offsets = pcre2_get_ovector_pointer(_matchData.get());
    std::string replacement;
    std::size_t index = 0;
    while(index < _replacement.size())
    {
        const bool isEscape = _replacement[index] == '\\' && index + 1 < _replacement.size();
        if(!isEscape)
        {
            replacement += _replacement[index];
            index += 1;
            continue;
        }

        const char escaped = _replacement[index + 1];
        index += 2;
        if(escaped < '0' || escaped > '9')
        {
            appendEscape(replacement, escaped);
            continue;
        }

        // A group the pattern doesn't have, or one that took no part in the match, inserts nothing.
        const auto group = static_cast<std::size_t>(escaped - '0');
        if(group < static_cast<std::size_t>(_lastResult) && offsets[group * 2] != PCRE2_UNSET)
        {
            replacement += text.substr(offsets[group * 2], offsets[(group * 2) + 1] - offsets[group * 2]);
        }
    }
    return replacement;
}

bool Pattern::forEachMatch(std::string_view text, std::size_t offset, std::size_t offsetLimit,
                           const std::function<bool(const SearchMatch&)>& onMatch)
{
    std::uint32_t matchOptions = 0;
    while(true)
    {
        const int result = match(text, offset, matchOptions, offsetLimit);
        if(result == PCRE2_ERROR_NOMATCH)
        {
            return true;
        }
        if(result < 0)
        {
            return false;
        }

        const SearchMatch found = getMatch();
        if(!onMatch(found))
        {
            return true;
        }
        offset = found.end;

        // After an empty match, the next one can only start in the same place if it's longer. This finds the same
        // matches as Perl's anchored retry followed by a step of one character.
        matchOptions = found.start == found.end ? PCRE2_NOTEMPTY_ATSTART : 0;
    }
}

//----------------------------------------------------------------------------------------------------------------------
// Searching backwards
//----------------------------------------------------------------------------------------------------------------------

// The last match that ends at or before limit. PCRE2 only searches forwards, so this searches windows of whole lines
// that grow backwards from limit until one holds a match.
SearchResult findLastMatch(Pattern& pattern, std::string_view text, std::size_t limit, bool includeEmptyAtLimit)
{
    std::size_t windowSize = FIRST_WINDOW_SIZE;
    std::size_t windowStart = findLineStart(text, limit);
    while(true)
    {
        std::optional<SearchMatch> last;
        const auto keepLast = [&last, limit, includeEmptyAtLimit](const SearchMatch& match)
        {
            const bool isBeforeLimit = match.end <= limit && (match.start < limit || includeEmptyAtLimit);
            if(isBeforeLimit)
            {
                last = match;
            }
            return isBeforeLimit;
        };
        if(!pattern.forEachMatch(text, windowStart, limit, keepLast))
        {
            return { SearchStatus::TOO_COMPLEX, {}, {} };
        }

        // A match at the start of the window can be the end of a longer one that starts before it.
        if(last.has_value() && (last->start > windowStart || windowStart == 0))
        {
            return { SearchStatus::FOUND, *last, {} };
        }
        if(windowStart == 0)
        {
            return {};
        }

        const std::size_t previousStart = windowStart;
        while(windowStart == previousStart)
        {
            windowStart = findLineStart(text, limit > windowSize ? limit - windowSize : 0);
            windowSize *= 2;
        }
    }
}
}

//----------------------------------------------------------------------------------------------------------------------
// Searching
//----------------------------------------------------------------------------------------------------------------------

SearchResult SearchEngine::findNext(std::string_view text, std::size_t from, const FindOptions& options)
{
    Pattern pattern(options);
    if(!pattern.isValid())
    {
        return { SearchStatus::INVALID_PATTERN, {}, pattern.getError() };
    }

    int result = pattern.match(text, from, PCRE2_NOTEMPTY_ATSTART, PCRE2_UNSET);
    if(result == PCRE2_ERROR_NOMATCH)
    {
        result = pattern.match(text, 0, 0, from);
    }

    if(result == PCRE2_ERROR_NOMATCH)
    {
        return {};
    }
    if(result < 0)
    {
        return { SearchStatus::TOO_COMPLEX, {}, {} };
    }
    return { SearchStatus::FOUND, pattern.getMatch(), {} };
}

SearchResult SearchEngine::findPrevious(std::string_view text, std::size_t from, const FindOptions& options)
{
    Pattern pattern(options);
    if(!pattern.isValid())
    {
        return { SearchStatus::INVALID_PATTERN, {}, pattern.getError() };
    }

    SearchResult result = findLastMatch(pattern, text, from, false);
    if(result.status != SearchStatus::NOT_FOUND)
    {
        return result;
    }

    // An empty match at the very end, such as ^ on an empty last line, comes last when wrapping around.
    return findLastMatch(pattern, text, text.size(), true);
}

//----------------------------------------------------------------------------------------------------------------------
// Replacing
//----------------------------------------------------------------------------------------------------------------------

ReplaceResult SearchEngine::findReplacement(std::string_view text, std::size_t start, std::size_t end,
                                            const FindOptions& options)
{
    Pattern pattern(options);
    if(!pattern.isValid())
    {
        return { SearchStatus::INVALID_PATTERN, {}, pattern.getError() };
    }

    // An offset limit of start keeps the match at start, as PCRE2_ANCHORED would. PCRE2's JIT doesn't take
    // PCRE2_ANCHORED when matching, and its interpreter checks the UTF-8 of the whole text from start on every call.
    const std::uint32_t matchOptions = start == end ? 0 : PCRE2_NOTEMPTY_ATSTART;
    const int result = pattern.match(text, start, matchOptions, start);
    if(result == PCRE2_ERROR_NOMATCH || (result >= 0 && pattern.getMatch().end != end))
    {
        return {};
    }
    if(result < 0)
    {
        return { SearchStatus::TOO_COMPLEX, {}, {} };
    }
    return { SearchStatus::FOUND, { { start, end, pattern.buildReplacement(text) } }, {} };
}

ReplaceResult SearchEngine::listReplacements(std::string_view text, const FindOptions& options)
{
    Pattern pattern(options);
    if(!pattern.isValid())
    {
        return { SearchStatus::INVALID_PATTERN, {}, pattern.getError() };
    }

    std::vector<Replacement> replacements;
    const auto addReplacement = [&replacements, &pattern, text](const SearchMatch& match)
    {
        replacements.push_back({ match.start, match.end, pattern.buildReplacement(text) });
        return true;
    };
    if(!pattern.forEachMatch(text, 0, PCRE2_UNSET, addReplacement))
    {
        return { SearchStatus::TOO_COMPLEX, {}, {} };
    }
    if(replacements.empty())
    {
        return {};
    }
    return { SearchStatus::FOUND, std::move(replacements), {} };
}

//----------------------------------------------------------------------------------------------------------------------
