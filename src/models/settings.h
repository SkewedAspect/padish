//----------------------------------------------------------------------------------------------------------------------
// Settings
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <array>
#include <map>
#include <wx/string.h>

// Models
#include "models/editorSettings.h"
#include "models/language.h"

// Utils
#include "utils/enum.h"

//----------------------------------------------------------------------------------------------------------------------

// Which documents come back when padish starts. After a crash, unsaved documents come back with any choice. A new
// choice goes in RESTORE_SESSION_CHOICES too.
enum class RestoreSession
{
    ALL_DOCUMENTS,
    UNSAVED_DOCUMENTS,
    NO_DOCUMENTS,
};

inline constexpr std::array RESTORE_SESSION_CHOICES = {
    RestoreSession::ALL_DOCUMENTS,
    RestoreSession::UNSAVED_DOCUMENTS,
    RestoreSession::NO_DOCUMENTS,
};
static_assert(EnumUtil::isInEnumOrder(RESTORE_SESSION_CHOICES),
              "RESTORE_SESSION_CHOICES lists every choice in the enum's order.");

// Whether padish's windows are light or dark. SYSTEM follows the system as it changes. A new choice goes in
// APP_APPEARANCES too.
enum class AppAppearance
{
    SYSTEM,
    LIGHT,
    DARK,
};

inline constexpr std::array APP_APPEARANCES = {
    AppAppearance::SYSTEM,
    AppAppearance::LIGHT,
    AppAppearance::DARK,
};
static_assert(EnumUtil::isInEnumOrder(APP_APPEARANCES), "APP_APPEARANCES lists every choice in the enum's order.");

// The member initializers are padish's defaults, used until the user changes something. Tabs and windows start from
// these and follow changes to them, except for what a tab or window sets for itself from the menus.
struct SettingsModel
{
    EditorSettingsModel editor;

    bool showStatusBar = true;
    bool showTabBarWithOneTab = true;
    RestoreSession restoreSession = RestoreSession::UNSAVED_DOCUMENTS;
    AppAppearance appearance = AppAppearance::SYSTEM;

    // Whether padish checks for updates by itself. Only copies Velopack installed can update.
    bool useAutomaticUpdates = true;

    // Theme names, one for each of padish's light and dark modes.
    wxString lightTheme = "Padish Light";
    wxString darkTheme = "Padish Dark";

    // What a language sets over the defaults above, from the Settings window.
    std::map<Language, EditorOverridesModel> languageOverrides;
};

//----------------------------------------------------------------------------------------------------------------------
