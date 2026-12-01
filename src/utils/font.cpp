//----------------------------------------------------------------------------------------------------------------------
// Font Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <wx/settings.h>

// Utils
#include "utils/font.h"

//----------------------------------------------------------------------------------------------------------------------

wxFont FontUtil::buildEditorFont(const wxString& faceName, int size)
{
    wxFont font = wxSystemSettings::GetFont(wxSYS_ANSI_FIXED_FONT);
    if(!faceName.empty())
    {
        font.SetFaceName(faceName);
    }
    font.SetPointSize(size);
    return font;
}

//----------------------------------------------------------------------------------------------------------------------
