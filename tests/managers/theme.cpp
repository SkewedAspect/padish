//----------------------------------------------------------------------------------------------------------------------
// Theme Manager Tests
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <builtInThemes.h>
#include <cstddef>
#include <doctest/doctest.h>
#include <optional>
#include <string>
#include <vector>
#include <wx/filefn.h>
#include <wx/tokenzr.h>

// Managers
#include "managers/theme.h"

// Test Support
#include "support/temporaryFolder.h"

//----------------------------------------------------------------------------------------------------------------------

using namespace std::string_literals;

namespace
{
bool isSortedByName(const std::vector<ThemeModel>& themes)
{
    return std::is_sorted(themes.begin(), themes.end(), [](const ThemeModel& first, const ThemeModel& second)
                          { return first.name.CmpNoCase(second.name) < 0; });
}

// Lines inside a section that set a key, leaving out blank lines and comments.
std::size_t countKeyLines(const char* text)
{
    std::size_t count = 0;
    wxStringTokenizer lines(wxString::FromUTF8(text), "\r\n", wxTOKEN_STRTOK);
    while(lines.HasMoreTokens())
    {
        const wxString line = lines.GetNextToken().Trim(false);
        count += line.Contains("=") && !line.StartsWith(";") && !line.StartsWith("#") ? 1 : 0;
    }
    return count;
}

const ThemeModel* findTheme(const std::vector<ThemeModel>& themes, const wxString& name)
{
    const auto found =
        std::find_if(themes.begin(), themes.end(), [&name](const ThemeModel& theme) { return theme.name == name; });
    return found != themes.end() ? &*found : nullptr;
}

std::size_t countEditorColours(const ThemeModel& theme)
{
    std::size_t count = 0;
    for(const std::optional<RGBColour>& colour : {
            theme.background,
            theme.text,
            theme.caret,
            theme.selection,
            theme.lineNumberBackground,
            theme.lineNumberText,
        })
    {
        count += colour.has_value() ? 1 : 0;
    }
    return count;
}
}

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("loadAll gives the built-in themes sorted by name when the folder doesn't exist")
{
    const TemporaryFolder folder;
    const std::vector<ThemeModel> themes = ThemeManager::loadAll(folder.getPath("themes"));
    CHECK(themes.size() == BUILT_IN_THEMES.size());
    CHECK(isSortedByName(themes));
    for(const BuiltInTheme& builtIn : BUILT_IN_THEMES)
    {
        INFO(builtIn.name);
        CHECK(findTheme(themes, wxString::FromUTF8(builtIn.name)) != nullptr);
    }
}

// A misspelt key or a value the parser can't read in a built-in theme is left out, so it fails here.
TEST_CASE("each built-in theme says whether it's light or dark, squiggles errors, and has a value for every line")
{
    const TemporaryFolder folder;
    const std::vector<ThemeModel> themes = ThemeManager::loadAll(folder.getPath("themes"));
    for(const BuiltInTheme& builtIn : BUILT_IN_THEMES)
    {
        INFO(builtIn.name);
        const ThemeModel* theme = findTheme(themes, wxString::FromUTF8(builtIn.name));
        REQUIRE(theme != nullptr);
        REQUIRE(theme->appearance.has_value());
        REQUIRE(theme->roles.count(Role::INVALID) == 1);
        CHECK(theme->roles.at(Role::INVALID).squiggle);
        CHECK(1 + theme->roles.size() + countEditorColours(*theme) == countKeyLines(builtIn.text));
    }
}

TEST_CASE("loadAll adds the user's themes, and one with a built-in theme's name replaces it")
{
    const TemporaryFolder folder;
    const wxString themesFolder = folder.getPath("themes");
    REQUIRE(ThemeManager::createThemesFolder(themesFolder));
    createFile(themesFolder + "/Mine.ini", "[roles]\ncomment = #010203\n");
    createFile(themesFolder + "/Padish Dark.ini", "[roles]\nkeyword = #040506\n");
    createFile(themesFolder + "/Shouty.INI", "[editor]\nbackground = #070809\n");
    createFile(themesFolder + "/notes.txt", "[roles]\ncomment = #ffffff\n");

    // Saved by Windows Notepad as UTF-16 with a byte order mark.
    createFile(themesFolder + "/Wide.ini",
               "\xFF\xFE[\0r\0o\0l\0e\0s\0]\0\n\0t\0a\0g\0=\0#\0001\0002\0003\0004\0005\0006\0"s);

    const std::vector<ThemeModel> themes = ThemeManager::loadAll(themesFolder);
    CHECK(themes.size() == BUILT_IN_THEMES.size() + 3);
    CHECK(isSortedByName(themes));
    CHECK(findTheme(themes, "Mine") != nullptr);
    CHECK(findTheme(themes, "notes") == nullptr);

    const ThemeModel* replaced = findTheme(themes, "Padish Dark");
    REQUIRE(replaced != nullptr);
    CHECK(replaced->roles.size() == 1);
    CHECK(replaced->roles.count(Role::KEYWORD) == 1);

    const ThemeModel* shouty = findTheme(themes, "Shouty");
    REQUIRE(shouty != nullptr);
    CHECK(shouty->background.has_value());

    const ThemeModel* wide = findTheme(themes, "Wide");
    REQUIRE(wide != nullptr);
    REQUIRE(wide->roles.count(Role::TAG) == 1);
    CHECK(wide->roles.at(Role::TAG).colour.has_value());
}

TEST_CASE("filterForAppearance splits the built-in themes between light mode and dark mode, each sorted by name")
{
    const TemporaryFolder folder;
    const std::vector<ThemeModel> themes = ThemeManager::loadAll(folder.getPath("themes"));
    const std::vector<ThemeModel> forLight = ThemeManager::filterForAppearance(themes, Appearance::LIGHT, "");
    const std::vector<ThemeModel> forDark = ThemeManager::filterForAppearance(themes, Appearance::DARK, "");

    CHECK(forLight.size() + forDark.size() == themes.size());
    CHECK(isSortedByName(forLight));
    CHECK(isSortedByName(forDark));
    CHECK(findTheme(forLight, "Padish Light") != nullptr);
    CHECK(findTheme(forLight, "Padish Dark") == nullptr);
    CHECK(findTheme(forDark, "Padish Dark") != nullptr);
    CHECK(findTheme(forDark, "Padish Light") == nullptr);
}

TEST_CASE("loadTheme finds a theme by name, and falls back to Padish Light or Dark when it's gone")
{
    const TemporaryFolder folder;
    const wxString themesFolder = folder.getPath("themes");
    REQUIRE(ThemeManager::createThemesFolder(themesFolder));
    createFile(themesFolder + "/Mine.ini", "[roles]\ncomment = #010203\n");

    CHECK(ThemeManager::loadTheme(themesFolder, "Mine", false).roles.size() == 1);
    CHECK(ThemeManager::loadTheme(themesFolder, "Solarized Dark", false).name == "Solarized Dark");
    CHECK(ThemeManager::loadTheme(themesFolder, "Deleted", false).name == "Padish Light");
    CHECK(ThemeManager::loadTheme(themesFolder, "Deleted", true).name == "Padish Dark");
    CHECK(ThemeManager::loadTheme(folder.getPath("missing"), "Mine", true).name == "Padish Dark");
}

TEST_CASE("loadTheme falls back to the user's Padish Dark when it replaces the built-in one")
{
    const TemporaryFolder folder;
    const wxString themesFolder = folder.getPath("themes");
    REQUIRE(ThemeManager::createThemesFolder(themesFolder));
    createFile(themesFolder + "/Padish Dark.ini", "[roles]\nkeyword = #040506\n");

    const ThemeModel theme = ThemeManager::loadTheme(themesFolder, "Deleted", true);
    CHECK(theme.name == "Padish Dark");
    CHECK(theme.roles.size() == 1);
}

TEST_CASE("createThemesFolder creates the folder and the ones above it")
{
    const TemporaryFolder folder;
    const wxString themesFolder = folder.getPath("data/themes");
    CHECK(ThemeManager::createThemesFolder(themesFolder));
    CHECK(wxDirExists(themesFolder));
    CHECK(ThemeManager::createThemesFolder(themesFolder));
}

//----------------------------------------------------------------------------------------------------------------------
