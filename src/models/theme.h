//----------------------------------------------------------------------------------------------------------------------
// Theme
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstdint>
#include <map>
#include <optional>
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

//----------------------------------------------------------------------------------------------------------------------
