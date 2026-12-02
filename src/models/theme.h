//----------------------------------------------------------------------------------------------------------------------
// Theme
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <wx/string.h>

// Models
#include "models/language.h"

//----------------------------------------------------------------------------------------------------------------------

// An sRGB colour. Not wxColour, because padishCore doesn't link wxWidgets' GUI library, and not RGB, which Windows'
// headers define as a macro.
struct RGBColour
{
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
};

struct RoleStyle
{
    // Empty for the theme's text colour.
    std::optional<RGBColour> colour;

    bool bold = false;
    bool italic = false;
};

// Every colour is optional. SyntaxStyler fills in what a theme leaves out from the system's colours.
struct ThemeModel
{
    wxString name;

    std::optional<RGBColour> background;
    std::optional<RGBColour> text;
    std::optional<RGBColour> caret;
    std::optional<RGBColour> selection;
    std::optional<RGBColour> lineNumberBackground;
    std::optional<RGBColour> lineNumberText;

    // A role the theme doesn't style is plain text.
    std::map<Role, RoleStyle> roles;
};

inline bool operator==(const RGBColour& first, const RGBColour& second)
{
    return std::tie(first.red, first.green, first.blue) == std::tie(second.red, second.green, second.blue);
}

inline bool operator==(const RoleStyle& first, const RoleStyle& second)
{
    return std::tie(first.colour, first.bold, first.italic) == std::tie(second.colour, second.bold, second.italic);
}

inline bool operator==(const ThemeModel& first, const ThemeModel& second)
{
    return std::tie(first.name, first.background, first.text, first.caret, first.selection, first.lineNumberBackground,
                    first.lineNumberText, first.roles) ==
           std::tie(second.name, second.background, second.text, second.caret, second.selection,
                    second.lineNumberBackground, second.lineNumberText, second.roles);
}

inline bool operator!=(const ThemeModel& first, const ThemeModel& second)
{
    return !(first == second);
}

//----------------------------------------------------------------------------------------------------------------------
