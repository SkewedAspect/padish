//----------------------------------------------------------------------------------------------------------------------
// Config Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <optional>
#include <wx/confbase.h>
#include <wx/string.h>

// Models
#include "models/editorSettings.h"

//----------------------------------------------------------------------------------------------------------------------

// Shared by the settings file and the session file, which both keep editor overrides.
namespace ConfigUtil
{
// Empty when the key is missing.
std::optional<bool> readOptionalBool(const wxConfigBase& config, const wxString& key);

// Writes nothing for an empty value.
void writeOptionalBool(wxConfigBase& config, const wxString& key, const std::optional<bool>& value);

// Empty when the key is missing or holds a width that isn't one of TAB_WIDTHS.
std::optional<int> readTabWidth(const wxConfigBase& config, const wxString& key);

// Only what the overrides set is written, as keys in the group.
EditorOverridesModel readEditorOverrides(const wxConfigBase& config, const wxString& group);
void writeEditorOverrides(wxConfigBase& config, const wxString& group, const EditorOverridesModel& overrides);
}

//----------------------------------------------------------------------------------------------------------------------
