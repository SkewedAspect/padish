//----------------------------------------------------------------------------------------------------------------------
// Editor Settings
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <optional>

//----------------------------------------------------------------------------------------------------------------------

// What one level sets over the defaults: a tab's choices from the menus. Empty means this level doesn't set it.
struct EditorOverridesModel
{
    std::optional<bool> useWordWrap;
    std::optional<bool> showLineNumbers;
};

// What a tab uses, once every level has been applied over the defaults.
struct EditorSettingsModel
{
    bool useWordWrap = false;
    bool showLineNumbers = false;
};

//----------------------------------------------------------------------------------------------------------------------
