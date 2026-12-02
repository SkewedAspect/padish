//----------------------------------------------------------------------------------------------------------------------
// Editor Settings
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <array>
#include <optional>

//----------------------------------------------------------------------------------------------------------------------

// The tab widths the menus and the Settings window offer, and the only ones the settings and session files keep.
inline constexpr std::array<int, 4> TAB_WIDTHS = { 2, 3, 4, 8 };

// What one level sets over the defaults: a language's settings from the Settings window, or a tab's choices from the
// menus. Empty means this level doesn't set it.
struct EditorOverridesModel
{
    std::optional<bool> useWordWrap;
    std::optional<bool> showLineNumbers;
    std::optional<int> tabWidth;
    std::optional<bool> indentUsingSpaces;
};

// What a tab uses, once every level has been applied over the defaults.
struct EditorSettingsModel
{
    bool useWordWrap = false;
    bool showLineNumbers = false;
    int tabWidth = 4;
    bool indentUsingSpaces = false;

    // Columns an indent takes: the tab width, unless a modeline sets it.
    int indentWidth = 4;
};

//----------------------------------------------------------------------------------------------------------------------
