//----------------------------------------------------------------------------------------------------------------------
// Editor Settings Engine
//----------------------------------------------------------------------------------------------------------------------

#pragma once

// Models
#include "models/editorSettings.h"
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

namespace EditorSettingsEngine
{
// Each level wins over the ones before it: the defaults, then the language's overrides, then the tab's.
EditorSettingsModel resolve(const SettingsModel& defaults, const EditorOverridesModel& languageOverrides,
                            const EditorOverridesModel& tabOverrides);
}

//----------------------------------------------------------------------------------------------------------------------
