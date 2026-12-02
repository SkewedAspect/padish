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
    settings.indentUsingSpaces = overrides.indentUsingSpaces.value_or(settings.indentUsingSpaces);
    settings.font = overrides.font.value_or(settings.font);
}
}

//----------------------------------------------------------------------------------------------------------------------

EditorSettingsModel EditorSettingsEngine::resolve(const SettingsModel& defaults,
                                                  const EditorOverridesModel& languageOverrides,
                                                  const ModelineModel& modeline,
                                                  const EditorOverridesModel& tabOverrides)
{
    EditorSettingsModel resolved;
    resolved.useWordWrap = defaults.useWordWrap;
    resolved.showLineNumbers = defaults.showLineNumbers;
    resolved.tabWidth = defaults.tabWidth;
    resolved.indentUsingSpaces = defaults.indentUsingSpaces;
    resolved.font = FontModel{ defaults.fontFace, defaults.fontSize };
    applyOverrides(resolved, languageOverrides);
    applyOverrides(resolved, modeline.overrides);
    applyOverrides(resolved, tabOverrides);
    resolved.indentWidth = modeline.indentWidth.value_or(resolved.tabWidth);
    return resolved;
}

//----------------------------------------------------------------------------------------------------------------------
