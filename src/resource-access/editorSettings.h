//----------------------------------------------------------------------------------------------------------------------
// Editor Settings Resource Access
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/confbase.h>
#include <wx/string.h>

// Models
#include "models/editorSettings.h"

//----------------------------------------------------------------------------------------------------------------------

// Editor settings under the same keys at every level: the defaults at the top of settings.ini, a language's overrides
// in its group there, and a tab's overrides in its group of session.ini.
namespace EditorSettingsResourceAccess
{
// A value that's missing, or one padish doesn't accept, comes back as EditorSettingsModel's default.
EditorSettingsModel readDefaults(const wxConfigBase& config);
void writeDefaults(wxConfigBase& config, const EditorSettingsModel& settings);

// Only what the overrides set is written, as keys in the group. A value padish doesn't accept reads as unset, and so
// does a font without both its face and its size.
EditorOverridesModel readOverrides(const wxConfigBase& config, const wxString& group);
void writeOverrides(wxConfigBase& config, const wxString& group, const EditorOverridesModel& overrides);
}

//----------------------------------------------------------------------------------------------------------------------
