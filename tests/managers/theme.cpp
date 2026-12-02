//----------------------------------------------------------------------------------------------------------------------
// Theme Manager Tests
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <cstddef>
#include <doctest/doctest.h>
#include <optional>
#include <string>
#include <vector>
#include <wx/filefn.h>

// Managers
#include "managers/theme.h"

// Test Support
#include "support/temporaryFolder.h"

//----------------------------------------------------------------------------------------------------------------------

using namespace std::string_literals;

namespace
{
std::vector<wxString> listNames(const std::vector<ThemeModel>& themes)
{
    std::vector<wxString> names;
    names.reserve(themes.size());
    for(const ThemeModel& theme : themes)
    {
        names.push_back(theme.name);
    }
    return names;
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

TEST_CASE("loadAll gives the built-in themes by name when the folder doesn't exist")
{
    const TemporaryFolder folder;
    const std::vector<ThemeModel> themes = ThemeManager::loadAll(folder.getPath("themes"));
    CHECK(listNames(themes) == std::vector<wxString>{ "Gruvbox Dark", "Gruvbox Light", "Padish Dark", "Padish Light",
                                                      "Solarized Dark", "Solarized Light", "Tomorrow",
                                                      "Tomorrow Night" });
}

// Counted from each file, so a misspelt key in a built-in theme, which the parser leaves out, fails here.
TEST_CASE("each built-in theme has the roles and editor colours its file sets")
{
    struct Expected
    {
        const char* name;
        std::size_t roleCount;
        std::size_t editorColourCount;
    };

    const TemporaryFolder folder;
    const std::vector<ThemeModel> themes = ThemeManager::loadAll(folder.getPath("themes"));
    for(const Expected& expected : {
            Expected{ "Padish Light", 13, 0 },
            Expected{ "Padish Dark", 13, 0 },
            Expected{ "Solarized Light", 14, 6 },
            Expected{ "Solarized Dark", 14, 6 },
            Expected{ "Gruvbox Light", 13, 6 },
            Expected{ "Gruvbox Dark", 13, 6 },
            Expected{ "Tomorrow", 13, 4 },
            Expected{ "Tomorrow Night", 13, 5 },
        })
    {
        INFO(expected.name);
        const ThemeModel* theme = findTheme(themes, expected.name);
        REQUIRE(theme != nullptr);
        CHECK(theme->roles.size() == expected.roleCount);
        CHECK(countEditorColours(*theme) == expected.editorColourCount);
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
    CHECK(listNames(themes) == std::vector<wxString>{ "Gruvbox Dark", "Gruvbox Light", "Mine", "Padish Dark",
                                                      "Padish Light", "Shouty", "Solarized Dark", "Solarized Light",
                                                      "Tomorrow", "Tomorrow Night", "Wide" });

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
