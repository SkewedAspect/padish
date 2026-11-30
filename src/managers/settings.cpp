//----------------------------------------------------------------------------------------------------------------------
// Settings Manager
//----------------------------------------------------------------------------------------------------------------------

#include <wx/log.h>

// Managers
#include "managers/settings.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
constexpr const char* FONT_FACE_KEY = "fontFace";
constexpr const char* FONT_SIZE_KEY = "fontSize";
constexpr const char* ZOOM_KEY = "zoom";
constexpr const char* USE_WORD_WRAP_KEY = "useWordWrap";
constexpr const char* SHOW_LINE_NUMBERS_KEY = "showLineNumbers";
constexpr const char* SHOW_STATUS_BAR_KEY = "showStatusBar";
constexpr const char* SHOW_TAB_BAR_WITH_ONE_TAB_KEY = "showTabBarWithOneTab";

// The range Scintilla's zoom in and zoom out commands stay within, in points.
constexpr int MIN_ZOOM = -10;
constexpr int MAX_ZOOM = 20;

int readInt(const wxConfigBase& config, const char* key, int defaultValue, int min, int max)
{
    const long value = config.ReadLong(key, defaultValue);
    if(value < min || value > max)
    {
        return defaultValue;
    }
    return static_cast<int>(value);
}
}

//----------------------------------------------------------------------------------------------------------------------

SettingsModel SettingsManager::load(const wxConfigBase& config)
{
    const SettingsModel defaults;

    SettingsModel settings;
    settings.fontFace = config.Read(FONT_FACE_KEY, defaults.fontFace);
    settings.fontSize = readInt(config, FONT_SIZE_KEY, defaults.fontSize, SettingsManager::MIN_FONT_SIZE,
                                SettingsManager::MAX_FONT_SIZE);
    settings.zoom = readInt(config, ZOOM_KEY, defaults.zoom, MIN_ZOOM, MAX_ZOOM);
    settings.useWordWrap = config.ReadBool(USE_WORD_WRAP_KEY, defaults.useWordWrap);
    settings.showLineNumbers = config.ReadBool(SHOW_LINE_NUMBERS_KEY, defaults.showLineNumbers);
    settings.showStatusBar = config.ReadBool(SHOW_STATUS_BAR_KEY, defaults.showStatusBar);
    settings.showTabBarWithOneTab = config.ReadBool(SHOW_TAB_BAR_WITH_ONE_TAB_KEY, defaults.showTabBarWithOneTab);
    return settings;
}

bool SettingsManager::save(wxConfigBase& config, const SettingsModel& settings)
{
    // wxFileConfig reports write errors to its log, which a GUI app shows in a dialog of its own.
    const wxLogNull noLog;

    config.Write(FONT_FACE_KEY, settings.fontFace);
    config.Write(FONT_SIZE_KEY, settings.fontSize);
    config.Write(ZOOM_KEY, settings.zoom);
    config.Write(USE_WORD_WRAP_KEY, settings.useWordWrap);
    config.Write(SHOW_LINE_NUMBERS_KEY, settings.showLineNumbers);
    config.Write(SHOW_STATUS_BAR_KEY, settings.showStatusBar);
    config.Write(SHOW_TAB_BAR_WITH_ONE_TAB_KEY, settings.showTabBarWithOneTab);
    return config.Flush();
}

//----------------------------------------------------------------------------------------------------------------------
