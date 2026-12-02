//----------------------------------------------------------------------------------------------------------------------
// App Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/app.h>
#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

namespace AppUtil
{
// Turns off macOS's own window tabs, and with them Show Tab Bar and Show All Tabs in the View menu. Called before the
// first window is made.
void disableWindowTabbing(wxApp& app);

// Where padish keeps its settings, session and themes: ~/Library/Application Support/padish on macOS.
wxString getDataFolder();

// The project's version, such as 0.0.0.
wxString getVersion();

// LICENSE's copyright line.
wxString getCopyright();

// LICENSE followed by THIRD_PARTY_NOTICES.md: the licences a copy of padish carries.
wxString getLicences();
}

//----------------------------------------------------------------------------------------------------------------------
