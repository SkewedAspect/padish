//----------------------------------------------------------------------------------------------------------------------
// App Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/app.h>
#include <wx/string.h>

// Models
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

namespace AppUtil
{
// Turns off macOS's own window tabs, and with them Show Tab Bar and Show All Tabs in the View menu. Called before the
// first window is made.
void disableWindowTabbing(wxApp& app);

// Makes padish's windows light or dark, or follow the system, and tells every window its colours changed. False when
// the system won't let padish choose: GTK with GTK_THEME set or no settings portal, Windows before 10 1809, or any
// build on wxWidgets 3.2.
bool applyAppearance(wxApp& app, AppAppearance appearance);

// What the key being pressed types, for a key event that wxWidgets gave no character. It does that for all of
// Unicode's private use area, where AppKit puts the arrow and function keys, so the Apple logo that Option+Shift+K
// types arrives as nothing. Empty for a function key, outside a key press, and off macOS.
wxString readPrivateUseKeyText();

// Closes the window in front when it isn't one of wxWidgets', such as macOS's About panel, which takes no Close
// command of padish's. Does nothing off macOS.
void closeKeyWindow();

// Where padish keeps its settings, session and themes: ~/Library/Application Support/padish on macOS.
wxString getDataFolder();

// The project's version, such as 0.0.0.
wxString getVersion();

// LICENSE's copyright line.
wxString getCopyright();

// The project's page on GitHub.
wxString getHomepage();

// A new bug report on GitHub with padish's version and the system it runs on filled in. GitHub fills them in only
// once .github/ISSUE_TEMPLATE/bug.yml is on the repository's default branch.
wxString getBugReportUrl();

// LICENSE followed by THIRD_PARTY_NOTICES.md: the licences a copy of padish carries.
wxString getLicences();
}

//----------------------------------------------------------------------------------------------------------------------
