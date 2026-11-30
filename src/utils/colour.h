//----------------------------------------------------------------------------------------------------------------------
// Colour Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/colour.h>

//----------------------------------------------------------------------------------------------------------------------

namespace ColourUtil
{
// The plain red, green and blue values that draw the same as the given colour, which may be a system colour. Scintilla
// takes plain values and draws every colour opaque, so a see-through colour comes back mixed over the background.
wxColour toOpaqueRGB(const wxColour& colour, const wxColour& background = *wxBLACK);
}

//----------------------------------------------------------------------------------------------------------------------
