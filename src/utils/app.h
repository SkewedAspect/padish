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
// Stops Windows from loading a DLL by name from the current folder, which is a document's folder when the document was
// opened from Explorer. Called first, before anything can load one. Does nothing off Windows.
void limitLibrarySearch();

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
}

//----------------------------------------------------------------------------------------------------------------------
