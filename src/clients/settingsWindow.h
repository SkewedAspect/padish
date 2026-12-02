//----------------------------------------------------------------------------------------------------------------------
// Settings Window
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <memory>
#include <wx/preferences.h>
#include <wx/window.h>

//----------------------------------------------------------------------------------------------------------------------

// The defaults that tabs and windows follow, on three pages: General, Editor and Languages. On macOS and Linux the
// window applies each change as it's made, with no OK button.
class SettingsWindow
{
public:
    // Shows the window, or brings it to the front. The opener is the editor window the command came from.
    void open(wxWindow& opener);

private:
    std::unique_ptr<wxPreferencesEditor> _editor;
    wxWindow* _opener = nullptr;
};

//----------------------------------------------------------------------------------------------------------------------
