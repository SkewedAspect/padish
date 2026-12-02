//----------------------------------------------------------------------------------------------------------------------
// Settings Manager
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <string_view>
#include <vector>
#include <wx/confbase.h>
#include <wx/string.h>

// Models
#include "models/editorSettings.h"
#include "models/language.h"
#include "models/modeline.h"
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

namespace SettingsManager
{
// Font sizes padish accepts, in points.
inline constexpr int MIN_FONT_SIZE = 4;
inline constexpr int MAX_FONT_SIZE = 288;

// macOS's default number of recent documents.
inline constexpr std::size_t MAX_RECENT_FILES = 10;

// A value that's missing, or outside the range padish accepts, comes back as SettingsModel's default.
SettingsModel load(const wxConfigBase& config);

// Returns false when the settings couldn't be written.
bool save(wxConfigBase& config, const SettingsModel& settings);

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

// These don't report a failed write. The config still holds the list in memory, so the menu shows it until padish
// quits.
void addRecentFile(wxConfigBase& config, const wxString& path);
void removeRecentFile(wxConfigBase& config, const wxString& path);
void clearRecentFiles(wxConfigBase& config);
}

//----------------------------------------------------------------------------------------------------------------------
