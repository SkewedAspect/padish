//----------------------------------------------------------------------------------------------------------------------
// Font Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/font.h>
#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

namespace FontUtil
{
// The editor's font. An empty face name means the default: Hack, which ships with padish, or the system's fixed-width
// font when Hack can't be loaded. The font returned names the face that stands for.
wxFont buildEditorFont(const wxString& faceName, int size);

// Loads the fonts padish ships with, from the fonts folder beside the executable. macOS loads them from the app bundle
// itself. Called before any window, since Windows needs them before the first wxGraphicsContext.
void addBundledFonts();
}

//----------------------------------------------------------------------------------------------------------------------
