//----------------------------------------------------------------------------------------------------------------------
// Settings Manager
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/confbase.h>

// Models
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

namespace SettingsManager
{
// A value that's missing, or outside the range padish accepts, comes back as SettingsModel's default.
SettingsModel load(const wxConfigBase& config);

// Returns false when the settings couldn't be written.
bool save(wxConfigBase& config, const SettingsModel& settings);
}

//----------------------------------------------------------------------------------------------------------------------
