//----------------------------------------------------------------------------------------------------------------------
// App Settings
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <functional>
#include <vector>
#include <wx/event.h>
#include <wx/string.h>
#include <wx/window.h>

// Models
#include "models/settings.h"
#include "models/theme.h"

//----------------------------------------------------------------------------------------------------------------------

// Sent to every top-level window after the settings change.
wxDECLARE_EVENT(EVT_SETTINGS_CHANGED, wxCommandEvent);

// Sent to every top-level window after the recent files list changes.
wxDECLARE_EVENT(EVT_RECENT_FILES_CHANGED, wxCommandEvent);

// The settings every window shares, kept in the config PadishApp::OnInit() makes before any window opens.
namespace AppSettings
{
SettingsModel load();

// Loads the saved settings, changes them and saves them, then sends EVT_SETTINGS_CHANGED. Loading first means a change
// made in one place never writes back an older copy of a setting changed in another.
void change(wxWindow* parent, const std::function<void(SettingsModel&)>& applyChange);

// The theme the settings choose for the mode padish is in now.
ThemeModel loadTheme(const SettingsModel& settings);

// Paper is white, so a printout takes the light mode theme whatever mode the window is in.
ThemeModel loadPaperTheme();

wxString getThemesFolder();

// The most recently opened or saved file first.
std::vector<wxString> loadRecentFiles();

// Each sends EVT_RECENT_FILES_CHANGED.
void addRecentFile(const wxString& path);
void removeRecentFile(const wxString& path);
void clearRecentFiles();
}

//----------------------------------------------------------------------------------------------------------------------
