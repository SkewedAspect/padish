//----------------------------------------------------------------------------------------------------------------------
// Font Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/font.h>
#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

namespace FontUtil
{
// The editor's font. An empty face name means the system's fixed-width font, and the font returned names the face
// that stands for.
wxFont buildEditorFont(const wxString& faceName, int size);
}

//----------------------------------------------------------------------------------------------------------------------
