//----------------------------------------------------------------------------------------------------------------------
// Editor Settings Engine
//----------------------------------------------------------------------------------------------------------------------

// Engines
#include "engines/editorSettings.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
void applyOverrides(EditorSettingsModel& settings, const EditorOverridesModel& overrides)
{
    settings.useWordWrap = overrides.useWordWrap.value_or(settings.useWordWrap);
    settings.showLineNumbers = overrides.showLineNumbers.value_or(settings.showLineNumbers);
    settings.tabWidth = overrides.tabWidth.value_or(settings.tabWidth);
    settings.useSpacesForIndent = overrides.useSpacesForIndent.value_or(settings.useSpacesForIndent);
    settings.font = overrides.font.value_or(settings.font);
}
}

//----------------------------------------------------------------------------------------------------------------------

EditorSettingsModel EditorSettingsEngine::resolve(const EditorSettingsModel& defaults,
                                                  const EditorOverridesModel& languageOverrides,
                                                  const ModelineModel& modeline,
                                                  const EditorOverridesModel& tabOverrides)
{
    EditorSettingsModel resolved = defaults;
    applyOverrides(resolved, languageOverrides);
    applyOverrides(resolved, modeline.overrides);
    applyOverrides(resolved, tabOverrides);
    resolved.indentWidth = modeline.indentWidth;
    return resolved;
}

//----------------------------------------------------------------------------------------------------------------------
