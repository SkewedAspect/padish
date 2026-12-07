//----------------------------------------------------------------------------------------------------------------------
// Font Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <initializer_list>
#include <wx/font.h>
#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

namespace FontUtil
{
// A fixed-width font in the first of the faces that's installed, skipping empty ones, or else in the system's own
// fixed-width face. The font returned names the face it got.
wxFont buildFixedWidthFont(std::initializer_list<wxString> faces, int size);

// Loads the fonts an app ships with, from the fonts folder beside the executable. macOS loads them from the app bundle
// itself. Called before any window, since Windows needs them before the first wxGraphicsContext.
void addBundledFonts();
}

//----------------------------------------------------------------------------------------------------------------------
