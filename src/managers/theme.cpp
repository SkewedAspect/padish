//----------------------------------------------------------------------------------------------------------------------
// Theme Manager
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <builtInThemes.h>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <wx/filename.h>

// Managers
#include "managers/theme.h"

// Engines
#include "engines/encoding.h"
#include "engines/theme.h"

// Resource Access
#include "resource-access/file.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
constexpr const char* THEME_EXTENSION = "ini";

// Far beyond any real theme, which is a few kilobytes, so a wrong file in the folder isn't read whole.
constexpr std::uint64_t MAX_THEME_FILE_SIZE = 1024UL * 1024;

std::optional<ThemeModel> findBuiltInTheme(const wxString& name)
{
    for(const BuiltInTheme& theme : BUILT_IN_THEMES)
    {
        if(name == wxString::FromUTF8(theme.name))
        {
            return ThemeEngine::parse(name, wxString::FromUTF8(theme.text));
        }
    }
    return std::nullopt;
}

// A theme file saved by any text editor: UTF-8 or UTF-16 with a byte order mark, UTF-8 without one, or Windows-1252.
std::optional<ThemeModel> loadThemeFile(const wxString& path)
{
    FileLoadResult file = FileResourceAccess::load(path, MAX_THEME_FILE_SIZE);
    auto* loaded = std::get_if<FileLoad::Loaded>(&file);
    if(loaded == nullptr)
    {
        return std::nullopt;
    }
    const std::optional<DecodeResult> decoded = EncodingEngine::toUTF8(std::move(loaded->bytes));
    if(!decoded)
    {
        return std::nullopt;
    }
    return ThemeEngine::parse(wxFileName(path).GetName(), wxString::FromUTF8(decoded->text));
}

bool isThemeFile(const wxString& fileName)
{
    return wxFileName(fileName).GetExt().IsSameAs(THEME_EXTENSION, false);
}

// The user's file, else the built-in theme. The folder is listed rather than name.ini opened, which on a
// case-insensitive file system would open padish dark.ini for Padish Dark, where loadAll() lists two themes.
std::optional<ThemeModel> findTheme(const wxString& themesFolder, const wxString& name)
{
    for(const wxString& fileName : FileResourceAccess::listFiles(themesFolder))
    {
        if(isThemeFile(fileName) && wxFileName(fileName).GetName() == name)
        {
            if(std::optional<ThemeModel> theme = loadThemeFile(wxFileName(themesFolder, fileName).GetFullPath()))
            {
                return theme;
            }
        }
    }
    return findBuiltInTheme(name);
}
}

//----------------------------------------------------------------------------------------------------------------------

wxString ThemeManager::getThemesFolder(const wxString& dataFolder)
{
    return wxFileName(dataFolder, "themes").GetFullPath();
}

bool ThemeManager::createThemesFolder(const wxString& themesFolder)
{
    return FileResourceAccess::createFolder(themesFolder);
}

std::vector<ThemeModel> ThemeManager::loadAll(const wxString& themesFolder)
{
    std::vector<ThemeModel> themes;
    for(const wxString& fileName : FileResourceAccess::listFiles(themesFolder))
    {
        if(!isThemeFile(fileName))
        {
            continue;
        }
        if(std::optional<ThemeModel> theme = loadThemeFile(wxFileName(themesFolder, fileName).GetFullPath()))
        {
            themes.push_back(std::move(*theme));
        }
    }

    for(const BuiltInTheme& builtIn : BUILT_IN_THEMES)
    {
        const wxString name = wxString::FromUTF8(builtIn.name);
        const auto isReplaced = [&name](const ThemeModel& theme)
        {
            return theme.name == name;
        };
        if(std::none_of(themes.begin(), themes.end(), isReplaced))
        {
            themes.push_back(ThemeEngine::parse(name, wxString::FromUTF8(builtIn.text)));
        }
    }

    std::sort(themes.begin(), themes.end(),
              [](const ThemeModel& first, const ThemeModel& second) { return first.name.CmpNoCase(second.name) < 0; });
    return themes;
}

std::vector<ThemeModel> ThemeManager::filterForAppearance(std::vector<ThemeModel> themes, Appearance appearance,
                                                          const wxString& keepName)
{
    return ThemeEngine::filterForAppearance(std::move(themes), appearance, keepName);
}

ThemeModel ThemeManager::loadTheme(const wxString& themesFolder, const wxString& name, bool hasDarkBackground)
{
    if(std::optional<ThemeModel> theme = findTheme(themesFolder, name))
    {
        return std::move(*theme);
    }

    const wxString defaultName = hasDarkBackground ? "Padish Dark" : "Padish Light";
    if(std::optional<ThemeModel> theme = findTheme(themesFolder, defaultName))
    {
        return std::move(*theme);
    }

    // Only if a build left out the built-in themes: plain text in the system's colours.
    ThemeModel fallback;
    fallback.name = defaultName;
    return fallback;
}

//----------------------------------------------------------------------------------------------------------------------
