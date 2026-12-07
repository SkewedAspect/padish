//----------------------------------------------------------------------------------------------------------------------
// App Settings
//----------------------------------------------------------------------------------------------------------------------

#include <wx/app.h>
#include <wx/config.h>
#include <wx/settings.h>
#include <wx/toplevel.h>

// Clients
#include "clients/appInfo.h"
#include "clients/appSettings.h"

// Managers
#include "managers/settings.h"
#include "managers/theme.h"

// Resource Access
#include "resource-access/settings.h"

// Utils
#include "utils/app.h"
#include "utils/dialog.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// PadishApp::OnInit() makes the config a SettingsResourceAccess, before any window opens.
SettingsResourceAccess& getConfig()
{
    return static_cast<SettingsResourceAccess&>(*wxConfig::Get());
}

void sendToEveryWindow(wxEventType type)
{
    for(wxWindow* window : wxTopLevelWindows)
    {
        wxCommandEvent event(type);
        event.SetEventObject(window);
        window->ProcessWindowEventLocally(event);
    }
}
}

// The event type's initializer, wxNewEventType(), only increments a counter.
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_SETTINGS_CHANGED, wxCommandEvent);
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_RECENT_FILES_CHANGED, wxCommandEvent);

//----------------------------------------------------------------------------------------------------------------------

SettingsModel AppSettings::load()
{
    return SettingsManager::load(getConfig());
}

void AppSettings::change(wxWindow* parent, const std::function<void(SettingsModel&)>& applyChange)
{
    const AppAppearance appearance = load().appearance;

    // The config keeps the change even when its file can't be written, so the windows still take it.
    if(!SettingsManager::change(getConfig(), applyChange))
    {
        DialogUtil::showError(parent, L"Couldn’t save your settings.",
                              "Padish will start with its earlier settings next time.");
    }
    sendToEveryWindow(EVT_SETTINGS_CHANGED);

    // The windows take their new colours from the system's colour change event, once the settings are saved.
    const AppAppearance changed = load().appearance;
    if(changed != appearance)
    {
        AppUtil::applyAppearance(*wxTheApp, changed);
    }
}

// Picked by how dark the window background is rather than by the system's setting: on Windows, an app stays light until
// it asks for dark mode.
ThemeModel AppSettings::loadTheme(const SettingsModel& settings)
{
    const bool hasDarkBackground = wxSystemSettings::GetAppearance().IsUsingDarkBackground();
    return ThemeManager::loadTheme(getThemesFolder(), hasDarkBackground ? settings.darkTheme : settings.lightTheme,
                                   hasDarkBackground);
}

ThemeModel AppSettings::loadPaperTheme()
{
    return ThemeManager::loadTheme(getThemesFolder(), load().lightTheme, false);
}

wxString AppSettings::getThemesFolder()
{
    return ThemeManager::getThemesFolder(AppInfo::getDataFolder());
}

std::vector<wxString> AppSettings::loadRecentFiles()
{
    return SettingsManager::loadRecentFiles(getConfig());
}

void AppSettings::addRecentFile(const wxString& path)
{
    SettingsManager::addRecentFile(getConfig(), path);
    sendToEveryWindow(EVT_RECENT_FILES_CHANGED);
}

void AppSettings::removeRecentFile(const wxString& path)
{
    SettingsManager::removeRecentFile(getConfig(), path);
    sendToEveryWindow(EVT_RECENT_FILES_CHANGED);
}

void AppSettings::clearRecentFiles()
{
    SettingsManager::clearRecentFiles(getConfig());
    sendToEveryWindow(EVT_RECENT_FILES_CHANGED);
}

//----------------------------------------------------------------------------------------------------------------------
