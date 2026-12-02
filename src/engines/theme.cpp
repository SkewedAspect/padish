//----------------------------------------------------------------------------------------------------------------------
// Theme Engine
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include <wx/fileconf.h>
#include <wx/log.h>
#include <wx/sstream.h>
#include <wx/tokenzr.h>

// Engines
#include "engines/theme.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
struct RoleKey
{
    Role role;
    const char* key;
};

constexpr std::array ROLE_KEYS = {
    RoleKey{ Role::COMMENT, "comment" },     RoleKey{ Role::STRING, "string" },
    RoleKey{ Role::NUMBER, "number" },       RoleKey{ Role::KEYWORD, "keyword" },
    RoleKey{ Role::TYPE, "type" },           RoleKey{ Role::PREPROCESSOR, "preprocessor" },
    RoleKey{ Role::OPERATOR, "operator" },   RoleKey{ Role::TAG, "tag" },
    RoleKey{ Role::ATTRIBUTE, "attribute" }, RoleKey{ Role::HEADING, "heading" },
    RoleKey{ Role::STRONG, "strong" },       RoleKey{ Role::EMPHASIS, "emphasis" },
    RoleKey{ Role::LINK, "link" },           RoleKey{ Role::INSERTED, "inserted" },
    RoleKey{ Role::DELETED, "deleted" },     RoleKey{ Role::INVALID, "error" },
};

std::optional<std::uint8_t> parseHexByte(const wxString& digits)
{
    unsigned long value = 0;
    if(!digits.ToULong(&value, 16))
    {
        return std::nullopt;
    }
    return static_cast<std::uint8_t>(value);
}

// #rrggbb, in either case.
std::optional<RGBColour> parseColour(const wxString& word)
{
    if(word.length() != 7 || word[0] != '#')
    {
        return std::nullopt;
    }
    for(std::size_t index = 1; index < word.length(); ++index)
    {
        if(!wxIsxdigit(word[index]))
        {
            return std::nullopt;
        }
    }

    const std::optional<std::uint8_t> red = parseHexByte(word.Mid(1, 2));
    const std::optional<std::uint8_t> green = parseHexByte(word.Mid(3, 2));
    const std::optional<std::uint8_t> blue = parseHexByte(word.Mid(5, 2));
    if(!red || !green || !blue)
    {
        return std::nullopt;
    }
    return RGBColour{ *red, *green, *blue };
}

std::vector<wxString> splitWords(const wxString& value)
{
    std::vector<wxString> words;
    wxStringTokenizer tokenizer(value, " \t", wxTOKEN_STRTOK);
    while(tokenizer.HasMoreTokens())
    {
        words.push_back(tokenizer.GetNextToken());
    }
    return words;
}

std::optional<RGBColour> readColour(const wxConfigBase& config, const wxString& key)
{
    const std::vector<wxString> words = splitWords(config.Read(key, wxEmptyString));
    if(words.size() != 1)
    {
        return std::nullopt;
    }
    return parseColour(words[0]);
}

// An optional colour first, then bold, italic and squiggle in any order.
std::optional<RoleStyle> readRoleStyle(const wxConfigBase& config, const wxString& key)
{
    const std::vector<wxString> words = splitWords(config.Read(key, wxEmptyString));
    if(words.empty())
    {
        return std::nullopt;
    }

    RoleStyle style;
    std::size_t index = 0;
    if(words[0].StartsWith("#"))
    {
        style.colour = parseColour(words[0]);
        if(!style.colour)
        {
            return std::nullopt;
        }
        index = 1;
    }

    for(; index < words.size(); ++index)
    {
        if(words[index] == "bold")
        {
            style.bold = true;
        }
        else if(words[index] == "italic")
        {
            style.italic = true;
        }
        else if(words[index] == "squiggle")
        {
            style.squiggle = true;
        }
        else
        {
            return std::nullopt;
        }
    }
    return style;
}

std::optional<Appearance> readAppearance(const wxConfigBase& config)
{
    const std::vector<wxString> words = splitWords(config.Read("theme/appearance", wxEmptyString));
    if(words.size() != 1)
    {
        return std::nullopt;
    }
    if(words[0] == "light")
    {
        return Appearance::LIGHT;
    }
    if(words[0] == "dark")
    {
        return Appearance::DARK;
    }
    return std::nullopt;
}
}

//----------------------------------------------------------------------------------------------------------------------

ThemeModel ThemeEngine::parse(const wxString& name, const wxString& text)
{
    // wxFileConfig reports lines it can't read to its log, which a GUI app shows in a dialog of its own.
    const wxLogNull noLog;
    wxStringInputStream stream(text);
    const wxFileConfig config(stream);

    ThemeModel theme;
    theme.name = name;
    theme.appearance = readAppearance(config);
    theme.background = readColour(config, "editor/background");
    theme.text = readColour(config, "editor/text");
    theme.caret = readColour(config, "editor/caret");
    theme.selection = readColour(config, "editor/selection");
    theme.lineNumberBackground = readColour(config, "editor/lineNumberBackground");
    theme.lineNumberText = readColour(config, "editor/lineNumberText");

    for(const RoleKey& roleKey : ROLE_KEYS)
    {
        if(const std::optional<RoleStyle> style = readRoleStyle(config, wxString("roles/") + roleKey.key))
        {
            theme.roles[roleKey.role] = *style;
        }
    }
    return theme;
}

std::vector<ThemeModel> ThemeEngine::filterForAppearance(std::vector<ThemeModel> themes, Appearance appearance,
                                                         const wxString& keepName)
{
    const auto isLeftOut = [appearance, &keepName](const ThemeModel& theme)
    {
        return theme.appearance && *theme.appearance != appearance && theme.name != keepName;
    };
    themes.erase(std::remove_if(themes.begin(), themes.end(), isLeftOut), themes.end());
    return themes;
}

//----------------------------------------------------------------------------------------------------------------------
