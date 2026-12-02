//----------------------------------------------------------------------------------------------------------------------
// Settings
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <map>
#include <wx/string.h>

// Models
#include "models/editorSettings.h"
#include "models/language.h"

//----------------------------------------------------------------------------------------------------------------------

// Which documents come back when padish starts. After a crash, unsaved documents come back with any choice.
enum class RestoreSession
{
    ALL_DOCUMENTS,
    UNSAVED_DOCUMENTS,
    NO_DOCUMENTS,
};

// The member initializers are padish's defaults, used until the user changes something. Tabs and windows start from
// these and follow changes to them, except for what a tab or window sets for itself from the menus.
struct SettingsModel
{
    // Empty means the system's fixed-pitch font.
    wxString fontFace;

    int fontSize = 12;

    bool useWordWrap = false;
    bool showLineNumbers = false;
    int tabWidth = 4;
    bool indentUsingSpaces = false;
    bool showStatusBar = true;
    bool showTabBarWithOneTab = true;
    RestoreSession restoreSession = RestoreSession::UNSAVED_DOCUMENTS;

    // Theme names, one for each of the system's light and dark modes.
    wxString lightTheme = "Padish Light";
    wxString darkTheme = "Padish Dark";

    // What a language sets over the defaults above, from the Settings window.
    std::map<Language, EditorOverridesModel> languageOverrides;
};

//----------------------------------------------------------------------------------------------------------------------
