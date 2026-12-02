//----------------------------------------------------------------------------------------------------------------------
// Editor Settings Engine
//----------------------------------------------------------------------------------------------------------------------

#pragma once

// Models
#include "models/editorSettings.h"
#include "models/modeline.h"
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

namespace EditorSettingsEngine
{
// Each level wins over the ones before it: the defaults, the language's overrides, the file's modeline, then the tab's
// overrides.
EditorSettingsModel resolve(const SettingsModel& defaults, const EditorOverridesModel& languageOverrides,
                            const ModelineModel& modeline, const EditorOverridesModel& tabOverrides);
}

//----------------------------------------------------------------------------------------------------------------------
