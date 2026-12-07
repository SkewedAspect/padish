//----------------------------------------------------------------------------------------------------------------------
// Settings Manager
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <functional>
#include <string_view>
#include <vector>
#include <wx/confbase.h>
#include <wx/string.h>

// Models
#include "models/editorSettings.h"
#include "models/language.h"
#include "models/modeline.h"
#include "models/settings.h"

// Resource Access
#include "resource-access/settings.h"

//----------------------------------------------------------------------------------------------------------------------

namespace SettingsManager
{
// macOS's default number of recent documents.
inline constexpr std::size_t MAX_RECENT_FILES = 10;

// A value that's missing, or outside the range padish accepts, comes back as SettingsModel's default.
SettingsModel load(const wxConfigBase& config);

// Applies the change to the settings as they are saved now, including what another running copy of padish saved, and
// saves them. Returns false when the settings couldn't be written; the config holds them anyway.
bool change(SettingsResourceAccess& config, const std::function<void(SettingsModel&)>& applyChange);

// The values a tab uses: its own overrides where it has them, then its file's modeline, then its language's overrides,
// then the defaults.
EditorSettingsModel resolveEditorSettings(const SettingsModel& settings, Language language,
                                          const ModelineModel& modeline, const EditorOverridesModel& overrides);

// The values the defaults alone give, without any language's overrides.
EditorSettingsModel resolveDefaultEditorSettings(const SettingsModel& settings);

// A short sample in the language, which the Settings window shows the language's settings on. UTF-8, ending in a line
// break.
std::string_view getPreviewSample(Language language);

// The most recently opened or saved file first.
std::vector<wxString> loadRecentFiles(const wxConfigBase& config);

// Each changes the list as it is saved now, including what another running copy saved. They don't report a failed
// write. The config still holds the list, so the menu shows it until padish quits or another copy saves.
void addRecentFile(SettingsResourceAccess& config, const wxString& path);
void removeRecentFile(SettingsResourceAccess& config, const wxString& path);
void clearRecentFiles(SettingsResourceAccess& config);
}

//----------------------------------------------------------------------------------------------------------------------
