//----------------------------------------------------------------------------------------------------------------------
// Theme Manager Tests
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <doctest/doctest.h>
#include <vector>

// Managers
#include "managers/theme.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("each built-in theme styles every role but operator, which keeps the text colour")
{
    const std::vector<ThemeModel> themes = ThemeManager::listBuiltInThemes();
    REQUIRE(themes.size() == 2);
    CHECK(themes[0].name == "Padish Dark");
    CHECK(themes[1].name == "Padish Light");

    for(const ThemeModel& theme : themes)
    {
        INFO(theme.name);
        CHECK(theme.roles.size() == static_cast<std::size_t>(Role::INVALID));
        CHECK(theme.roles.count(Role::OPERATOR) == 0);
        for(const auto& [role, style] : theme.roles)
        {
            CHECK(style.colour.has_value());
        }

        // The editor colours come from the system.
        CHECK_FALSE(theme.background.has_value());
        CHECK_FALSE(theme.text.has_value());
        CHECK_FALSE(theme.selection.has_value());
    }
}

TEST_CASE("loadDefaultTheme picks Padish Dark for a dark background")
{
    CHECK(ThemeManager::loadDefaultTheme(true).name == "Padish Dark");
    CHECK(ThemeManager::loadDefaultTheme(false).name == "Padish Light");
    CHECK_FALSE(ThemeManager::loadDefaultTheme(false).roles.empty());
}

//----------------------------------------------------------------------------------------------------------------------
