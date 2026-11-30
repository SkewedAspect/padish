//----------------------------------------------------------------------------------------------------------------------
// Settings
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

// The member initializers are padish's defaults, used until the user changes something.
struct SettingsModel
{
    // Empty means the system's fixed-pitch font.
    wxString fontFace;

    int fontSize = 12;

    // Points added to the font size by zooming in and out.
    int zoom = 0;

    bool useWordWrap = false;
    bool showLineNumbers = false;
    bool showStatusBar = true;
    bool showTabBarWithOneTab = true;
};

//----------------------------------------------------------------------------------------------------------------------
