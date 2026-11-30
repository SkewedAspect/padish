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
// Font sizes padish accepts, in points.
inline constexpr int MIN_FONT_SIZE = 4;
inline constexpr int MAX_FONT_SIZE = 288;

// A value that's missing, or outside the range padish accepts, comes back as SettingsModel's default.
SettingsModel load(const wxConfigBase& config);

// Returns false when the settings couldn't be written.
bool save(wxConfigBase& config, const SettingsModel& settings);
}

//----------------------------------------------------------------------------------------------------------------------
