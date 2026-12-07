//----------------------------------------------------------------------------------------------------------------------
// Modeline Engine
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

// Engines
#include "engines/modeline.h"

// Utils
#include "utils/text.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// vim reads modelines from the first and the last this many lines.
constexpr std::size_t CHECKED_LINES = 5;

// What Emacs skips before the line it reads -*- from: blank lines, and the spaces that start the line.
constexpr std::string_view BLANK_CHARACTERS = " \t\r\n";

// The blank lines an excerpt reads past while it looks for the Emacs line.
constexpr std::size_t MAX_BLANK_LINES = 1000;

// Stands in an excerpt for the lines it didn't read while looking for the Emacs line, so the Emacs line isn't taken
// from the last lines. It isn't blank, and has no -*- or modeline.
constexpr std::string_view UNREAD_LINES = "...\n";
constexpr int MIN_WIDTH = 1;
constexpr int MAX_WIDTH = 32;

// Versioned modelines, such as "vim700:", are read as Vim 9.1 reads them. Vim writes its version as 100 times the
// major version plus the minor.
constexpr long VIM_VERSION = 901;

// vim_isspace() in vim: space, and tab to carriage return.
bool isVimSpace(char character)
{
    return character == ' ' || (character >= '\t' && character <= '\r');
}

bool startsWith(std::string_view text, std::string_view prefix)
{
    return text.substr(0, prefix.size()) == prefix;
}

// Emacs reads -*- from the line after a script's #! line, or after a troff file's '\" comment line, too.
bool canPrecedeEmacsLine(std::string_view line)
{
    return startsWith(line, "#!") || startsWith(line, "'\\\"");
}

std::string_view trim(std::string_view text)
{
    while(!text.empty() && (text.front() == ' ' || text.front() == '\t'))
    {
        text.remove_prefix(1);
    }
    while(!text.empty() && (text.back() == ' ' || text.back() == '\t'))
    {
        text.remove_suffix(1);
    }
    return text;
}

// Digits only, between MIN_WIDTH and MAX_WIDTH.
std::optional<int> parseWidth(std::string_view text)
{
    if(text.empty() || text.size() > 2)
    {
        return std::nullopt;
    }
    int width = 0;
    for(const char character : text)
    {
        if(character < '0' || character > '9')
        {
            return std::nullopt;
        }
        width = (width * 10) + (character - '0');
    }
    if(width < MIN_WIDTH || width > MAX_WIDTH)
    {
        return std::nullopt;
    }
    return width;
}

//----------------------------------------------------------------------------------------------------------------------
// Lines
//----------------------------------------------------------------------------------------------------------------------

// Where the line that starts at start ends: its line break, or the end of the text. memchr() takes a 50 MB line in a
// few milliseconds, where find_first_of() compares each character with each break.
std::size_t findLineEnd(std::string_view text, std::size_t start)
{
    // An empty string_view's data() can be null, which memchr() doesn't take.
    if(start >= text.size())
    {
        return text.size();
    }
    const std::size_t size = text.size() - start;
    const void* lineFeed = std::memchr(text.data() + start, '\n', size);
    const std::size_t lineFeedAt =
        lineFeed == nullptr ? text.size() : static_cast<std::size_t>(static_cast<const char*>(lineFeed) - text.data());
    const void* carriageReturn = std::memchr(text.data() + start, '\r', lineFeedAt - start);
    return carriageReturn == nullptr ? lineFeedAt
                                     : static_cast<std::size_t>(static_cast<const char*>(carriageReturn) - text.data());
}

// Past the line break at position, which is CRLF, LF or CR.
std::size_t skipLineBreak(std::string_view text, std::size_t position)
{
    if(text[position] == '\r' && position + 1 < text.size() && text[position + 1] == '\n')
    {
        return position + 2;
    }
    return position + 1;
}

// The line that starts at start, as far as an excerpt reads it.
std::string_view readCheckedLine(std::string_view text, std::size_t start)
{
    return text.substr(start, std::min(findLineEnd(text, start) - start, EXCERPT_LINE_LENGTH));
}

bool isBlank(std::string_view text)
{
    return text.find_first_not_of(BLANK_CHARACTERS) == std::string_view::npos;
}

// Takes a final line break off the text, which ends the last line rather than starting another.
std::string_view dropFinalLineBreak(std::string_view text)
{
    if(!text.empty() && text.back() == '\n')
    {
        text.remove_suffix(1);
        if(!text.empty() && text.back() == '\r')
        {
            text.remove_suffix(1);
        }
    }
    else if(!text.empty() && text.back() == '\r')
    {
        text.remove_suffix(1);
    }
    return text;
}

// The first CHECKED_LINES lines, then the last CHECKED_LINES of the ones after them, in order, without reading the
// lines between.
std::vector<std::string_view> listCheckedLines(std::string_view text)
{
    std::vector<std::string_view> lines;
    std::size_t start = 0;
    while(lines.size() < CHECKED_LINES && start < text.size())
    {
        lines.push_back(readCheckedLine(text, start));
        const std::size_t end = findLineEnd(text, start);
        start = end < text.size() ? skipLineBreak(text, end) : end;
    }
    if(start >= text.size())
    {
        return lines;
    }

    std::vector<std::string_view> lastLines;
    std::string_view rest = dropFinalLineBreak(text.substr(start));
    while(lastLines.size() < CHECKED_LINES)
    {
        const std::size_t lineBreak = rest.find_last_of("\r\n");
        if(lineBreak == std::string_view::npos)
        {
            lastLines.push_back(rest.substr(0, EXCERPT_LINE_LENGTH));
            break;
        }
        lastLines.push_back(rest.substr(lineBreak + 1, EXCERPT_LINE_LENGTH));
        const bool isCRLF = rest[lineBreak] == '\n' && lineBreak > 0 && rest[lineBreak - 1] == '\r';
        rest = rest.substr(0, isCRLF ? lineBreak - 1 : lineBreak);
    }
    lines.insert(lines.end(), lastLines.rbegin(), lastLines.rend());
    return lines;
}

//----------------------------------------------------------------------------------------------------------------------
// vim
//----------------------------------------------------------------------------------------------------------------------

// The length of a "vim" marker up to its colon. A marker can name a version, as vim700: and vim<800: do, and nothing
// comes back when Vim 9.1 would skip the modeline after it, as chk_modeline() decides, or when the text isn't one.
std::optional<std::size_t> matchVimMarker(std::string_view text)
{
    if(text.size() < 4 || (text[0] != 'v' && text[0] != 'V') || text.substr(1, 2) != "im")
    {
        return std::nullopt;
    }
    std::size_t end = 3;
    const char comparison = text[end];
    if(comparison == '<' || comparison == '=' || comparison == '>')
    {
        ++end;
    }
    long version = 0;
    while(end < text.size() && text[end] >= '0' && text[end] <= '9' && version < 100000)
    {
        version = (version * 10) + (text[end] - '0');
        ++end;
    }
    if(end >= text.size() || text[end] != ':')
    {
        return std::nullopt;
    }

    const bool applies = comparison == ':' || (comparison >= '0' && comparison <= '9' && VIM_VERSION >= version) ||
                         (comparison == '<' && VIM_VERSION < version) || (comparison == '>' && VIM_VERSION > version) ||
                         (comparison == '=' && VIM_VERSION == version);
    if(!applies)
    {
        return std::nullopt;
    }
    return end;
}

// The options after a marker that starts at index: "vi:", "vim:", "Vim:" or "ex:". Each needs a blank before it, except
// "vi:" and "vim:" at the start of the line, and "Vim:" needs "set" after it.
std::optional<std::string_view> matchMarkerAt(std::string_view line, std::size_t index)
{
    const bool atStart = index == 0;
    if(!atStart && !isVimSpace(line[index - 1]))
    {
        return std::nullopt;
    }
    const std::string_view rest = line.substr(index);
    if(startsWith(rest, "vi:") || (!atStart && startsWith(rest, "ex:")))
    {
        return rest.substr(3);
    }
    if(const std::optional<std::size_t> colon = matchVimMarker(rest))
    {
        const std::string_view options = rest.substr(*colon + 1);
        std::string_view afterBlanks = options;
        while(!afterBlanks.empty() && isVimSpace(afterBlanks.front()))
        {
            afterBlanks.remove_prefix(1);
        }
        if(rest[0] == 'v' || startsWith(afterBlanks, "set"))
        {
            return options;
        }
    }
    return std::nullopt;
}

// The options after the line's first marker, as chk_modeline() finds it. Every marker ends at a colon and has no colon
// before that, so markers are looked for only where a colon ends one, which keeps a 50 MB line to a few milliseconds.
std::optional<std::string_view> findVimOptions(std::string_view line)
{
    for(std::size_t colon = line.find(':'); colon != std::string_view::npos; colon = line.find(':', colon + 1))
    {
        // "vim", then an optional <, = or >, then a version's digits.
        std::size_t vimEnd = colon;
        while(vimEnd > 0 && line[vimEnd - 1] >= '0' && line[vimEnd - 1] <= '9')
        {
            --vimEnd;
        }
        if(vimEnd > 0 && (line[vimEnd - 1] == '<' || line[vimEnd - 1] == '=' || line[vimEnd - 1] == '>'))
        {
            --vimEnd;
        }
        if(vimEnd >= 3)
        {
            if(const std::optional<std::string_view> options = matchMarkerAt(line, vimEnd - 3))
            {
                return options;
            }
        }
        if(colon >= 2)
        {
            if(const std::optional<std::string_view> options = matchMarkerAt(line, colon - 2))
            {
                return options;
            }
        }
    }
    return std::nullopt;
}

// An option without a value, such as et or nowrap.
void applyVimFlag(std::string_view name, ModelineModel& modeline)
{
    if(name == "et" || name == "expandtab")
    {
        modeline.overrides.useSpacesForIndent = true;
    }
    else if(name == "noet" || name == "noexpandtab")
    {
        modeline.overrides.useSpacesForIndent = false;
    }
    else if(name == "wrap")
    {
        modeline.overrides.useWordWrap = true;
    }
    else if(name == "nowrap")
    {
        modeline.overrides.useWordWrap = false;
    }
}

// An option with a value, such as ts=4.
void applyVimValue(std::string_view name, std::string_view value, ModelineModel& modeline)
{
    if(name == "ts" || name == "tabstop")
    {
        if(const std::optional<int> width = parseWidth(value))
        {
            modeline.overrides.tabWidth = width;
        }
    }
    else if(name == "sw" || name == "shiftwidth")
    {
        if(value == "0")
        {
            modeline.indentWidth.reset();
        }
        else if(const std::optional<int> width = parseWidth(value))
        {
            modeline.indentWidth = width;
        }
    }
    else if((name == "ft" || name == "filetype" || name == "syn" || name == "syntax") && !value.empty())
    {
        modeline.languageName = std::string(value);
    }
}

// One ":set" command's arguments, separated by blanks. Options padish doesn't use are skipped; vim would stop at one it
// doesn't know, but vim knows far more of them.
void applyVimSetArguments(std::string_view arguments, ModelineModel& modeline)
{
    while(!arguments.empty())
    {
        while(!arguments.empty() && isVimSpace(arguments.front()))
        {
            arguments.remove_prefix(1);
        }
        std::size_t end = 0;
        while(end < arguments.size() && !isVimSpace(arguments[end]))
        {
            ++end;
        }
        const std::string_view argument = arguments.substr(0, end);
        arguments.remove_prefix(end);

        const std::size_t equals = argument.find('=');
        if(equals == std::string_view::npos)
        {
            applyVimFlag(argument, modeline);
        }
        else
        {
            applyVimValue(argument.substr(0, equals), argument.substr(equals + 1), modeline);
        }
    }
}

// The options after a marker: parts separated by colons, each the arguments of a ":set" command. A part that starts
// with "set " or "se " is the last, and counts only when a colon ends it.
void applyVimOptions(std::string_view options, ModelineModel& modeline)
{
    while(true)
    {
        while(!options.empty() && isVimSpace(options.front()))
        {
            options.remove_prefix(1);
        }
        if(options.empty())
        {
            return;
        }

        // "\:" is a colon inside a value.
        std::string part;
        std::size_t end = 0;
        for(; end < options.size() && options[end] != ':'; ++end)
        {
            if(options[end] == '\\' && end + 1 < options.size() && options[end + 1] == ':')
            {
                ++end;
            }
            part += options[end];
        }
        const bool hasColon = end < options.size();

        if(startsWith(part, "set ") || startsWith(part, "se "))
        {
            if(hasColon)
            {
                applyVimSetArguments(std::string_view(part).substr(part.find(' ') + 1), modeline);
            }
            return;
        }
        applyVimSetArguments(part, modeline);
        if(!hasColon)
        {
            return;
        }
        options.remove_prefix(end + 1);
    }
}

//----------------------------------------------------------------------------------------------------------------------
// Emacs
//----------------------------------------------------------------------------------------------------------------------

// The text between the -*- markers, trimmed, as set-auto-mode-1 finds it. Lines are read as an excerpt reads them, and
// one after more than MAX_BLANK_LINES blank lines isn't read at all.
std::optional<std::string_view> findEmacsVariables(std::string_view text)
{
    std::size_t start = 0;
    for(std::size_t line = 0; isBlank(readCheckedLine(text, start)); ++line)
    {
        const std::size_t end = findLineEnd(text, start);
        if(line == MAX_BLANK_LINES || end >= text.size())
        {
            return std::nullopt;
        }
        start = skipLineBreak(text, end);
    }

    // Emacs skips the spaces that start the line.
    const std::string_view checkedLine = readCheckedLine(text, start);
    const std::string_view firstLine =
        checkedLine.substr(std::min(checkedLine.find_first_not_of(BLANK_CHARACTERS), checkedLine.size()));
    std::vector<std::string_view> lines = { firstLine };
    const std::size_t end = findLineEnd(text, start);
    if(canPrecedeEmacsLine(firstLine) && end < text.size())
    {
        lines.push_back(readCheckedLine(text, skipLineBreak(text, end)));
    }

    for(const std::string_view line : lines)
    {
        const std::size_t open = line.find("-*-");
        if(open == std::string_view::npos)
        {
            continue;
        }
        const std::size_t close = line.find("-*-", open + 3);
        if(close == std::string_view::npos)
        {
            return std::nullopt;
        }
        return trim(line.substr(open + 3, close - open - 3));
    }
    return std::nullopt;
}

// "name: value" pairs separated by semicolons, or only a mode's name. Variable names other than mode are
// case-sensitive, as in Emacs.
void applyEmacsVariables(std::string_view variables, ModelineModel& modeline)
{
    if(variables.find(':') == std::string_view::npos)
    {
        if(!variables.empty())
        {
            modeline.languageName = TextUtil::toLowerASCII(variables);
        }
        return;
    }

    while(!variables.empty())
    {
        const std::size_t semicolon = variables.find(';');
        const std::string_view pair = variables.substr(0, semicolon);
        variables.remove_prefix(semicolon == std::string_view::npos ? variables.size() : semicolon + 1);

        const std::size_t colon = pair.find(':');
        if(colon == std::string_view::npos)
        {
            continue;
        }
        const std::string_view name = trim(pair.substr(0, colon));
        const std::string_view value = trim(pair.substr(colon + 1));
        if(TextUtil::toLowerASCII(name) == "mode" && !value.empty())
        {
            modeline.languageName = TextUtil::toLowerASCII(value);
        }
        else if(name == "tab-width")
        {
            if(const std::optional<int> width = parseWidth(value))
            {
                modeline.overrides.tabWidth = width;
            }
        }
        else if(name == "indent-tabs-mode" && !value.empty())
        {
            modeline.overrides.useSpacesForIndent = value == "nil";
        }
    }
}
}

//----------------------------------------------------------------------------------------------------------------------

ModelineModel ModelineEngine::parse(std::string_view text)
{
    ModelineModel modeline;
    if(const std::optional<std::string_view> variables = findEmacsVariables(text))
    {
        applyEmacsVariables(*variables, modeline);
    }
    for(const std::string_view line : listCheckedLines(text))
    {
        if(const std::optional<std::string_view> options = findVimOptions(line))
        {
            applyVimOptions(*options, modeline);
        }
    }
    return modeline;
}

std::string ModelineEngine::buildExcerpt(std::size_t lineCount, const LineReader& readLine)
{
    std::map<std::size_t, std::string> readLines;
    const auto read = [&readLines, &readLine](std::size_t line) -> const std::string&
    {
        auto found = readLines.find(line);
        if(found == readLines.end())
        {
            found = readLines.emplace(line, readLine(line, EXCERPT_LINE_LENGTH)).first;
        }
        return found->second;
    };
    std::set<std::size_t> lines;
    for(std::size_t line = 0; line < std::min(lineCount, CHECKED_LINES); ++line)
    {
        lines.insert(line);
    }

    // Blank lines between the first five and the Emacs line are left out, since parse() skips them anyway.
    std::size_t emacsLine = 0;
    bool isEmacsLineUnread = false;
    while(emacsLine < lineCount && isBlank(read(emacsLine)))
    {
        if(emacsLine == MAX_BLANK_LINES)
        {
            isEmacsLineUnread = true;
            break;
        }
        ++emacsLine;
    }
    if(emacsLine < lineCount && !isEmacsLineUnread)
    {
        lines.insert(emacsLine);
        const std::string_view text = read(emacsLine);
        const std::string_view start = text.substr(std::min(text.find_first_not_of(BLANK_CHARACTERS), text.size()));
        if(canPrecedeEmacsLine(start) && emacsLine + 1 < lineCount)
        {
            lines.insert(emacsLine + 1);
        }
    }

    // One more than the last five, since a final line break leaves an empty last line, which parse() doesn't count.
    for(std::size_t line = lineCount > CHECKED_LINES + 1 ? lineCount - CHECKED_LINES - 1 : 0; line < lineCount; ++line)
    {
        lines.insert(line);
    }

    std::string excerpt;
    for(const std::size_t line : lines)
    {
        excerpt += read(line);
        if(isEmacsLineUnread && line == CHECKED_LINES - 1)
        {
            excerpt += UNREAD_LINES;
        }
    }
    return excerpt;
}

//----------------------------------------------------------------------------------------------------------------------
