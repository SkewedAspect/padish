//----------------------------------------------------------------------------------------------------------------------
// Config Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <optional>
#include <wx/confbase.h>
#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

namespace ConfigUtil
{
// Empty when the key is missing.
std::optional<bool> readOptionalBool(const wxConfigBase& config, const wxString& key);

// Writes nothing for an empty value.
void writeOptionalBool(wxConfigBase& config, const wxString& key, const std::optional<bool>& value);
}

//----------------------------------------------------------------------------------------------------------------------
