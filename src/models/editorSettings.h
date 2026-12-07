//----------------------------------------------------------------------------------------------------------------------
// Editor Settings
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <array>
#include <optional>
#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

// The tab widths the menus and the Settings window offer, and the only ones the settings and session files keep.
inline constexpr std::array<int, 4> TAB_WIDTHS = { 2, 3, 4, 8 };

// The font sizes in points the font dialog takes, and the only ones the settings and session files keep.
inline constexpr int MIN_FONT_SIZE = 4;
inline constexpr int MAX_FONT_SIZE = 288;

// An empty face is padish's default face.
struct FontModel
{
    wxString face;

    // In points.
    int size = 12;
};

// EditorOverridesModel's comparison below needs ==. Comparing two optional fonts with != needs FontModel's own !=.
inline bool operator==(const FontModel& first, const FontModel& second)
{
    return first.face == second.face && first.size == second.size;
}

inline bool operator!=(const FontModel& first, const FontModel& second)
{
    return !(first == second);
}

// What one level sets over the defaults: a language's settings from the Settings window, or a tab's choices from the
// menus. Empty means this level doesn't set it.
struct EditorOverridesModel
{
    std::optional<bool> useWordWrap;
    std::optional<bool> showLineNumbers;
    std::optional<int> tabWidth;
    std::optional<bool> useSpacesForIndent;

    // A modeline never sets it.
    std::optional<FontModel> font;
};

// Compared with empty overrides to tell whether a tab sets anything of its own, which Use Default Settings undoes.
inline bool operator==(const EditorOverridesModel& first, const EditorOverridesModel& second)
{
    return first.useWordWrap == second.useWordWrap && first.showLineNumbers == second.showLineNumbers &&
           first.tabWidth == second.tabWidth && first.useSpacesForIndent == second.useSpacesForIndent &&
           first.font == second.font;
}

inline bool operator!=(const EditorOverridesModel& first, const EditorOverridesModel& second)
{
    return !(first == second);
}

// The defaults every tab starts from, and what a tab uses once every level has been applied over them. The member
// initializers are padish's defaults, used until the user changes them.
struct EditorSettingsModel
{
    bool useWordWrap = false;
    bool showLineNumbers = false;
    int tabWidth = 4;
    bool useSpacesForIndent = false;
    FontModel font;

    // Columns an indent takes, which only a modeline sets apart from the tab width. Empty means the tab width.
    std::optional<int> indentWidth;
};

inline int getIndentWidth(const EditorSettingsModel& settings)
{
    return settings.indentWidth.value_or(settings.tabWidth);
}

//----------------------------------------------------------------------------------------------------------------------
