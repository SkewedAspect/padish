//----------------------------------------------------------------------------------------------------------------------
// Icon Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/bmpbndl.h>
#include <wx/colour.h>

//----------------------------------------------------------------------------------------------------------------------

namespace IconUtil
{
// Draws an SVG whose shapes fill in currentColor, as Font Awesome's do, in the given colour, see-through if the colour
// is. The image is square, the given side in DIPs, and the SVG's viewBox takes the given share of it, centred.
wxBitmapBundle fromSVG(const char* iconSVG, const wxColour& colour, int side, double share);
}

//----------------------------------------------------------------------------------------------------------------------
