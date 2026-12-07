//----------------------------------------------------------------------------------------------------------------------
// Settings Manager
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <builtInPreviews.h>
#include <functional>
#include <initializer_list>
#include <string_view>
#include <wx/log.h>

// Managers
#include "managers/settings.h"

// Engines
#include "engines/editorSettings.h"
#include "engines/language.h"

// Utils
#include "utils/config.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
constexpr const char* FONT_FACE_KEY = "fontFace";
constexpr const char* FONT_SIZE_KEY = "fontSize";
constexpr const char* USE_WORD_WRAP_KEY = "useWordWrap";
constexpr const char* SHOW_LINE_NUMBERS_KEY = "showLineNumbers";
constexpr const char* TAB_WIDTH_KEY = "tabWidth";
constexpr const char* USE_SPACES_FOR_INDENT_KEY = "useSpacesForIndent";
constexpr const char* SHOW_STATUS_BAR_KEY = "showStatusBar";
constexpr const char* SHOW_TAB_BAR_WITH_ONE_TAB_KEY = "showTabBarWithOneTab";
constexpr const char* RESTORE_SESSION_KEY = "restoreSession";
constexpr const char* APPEARANCE_KEY = "appearance";
constexpr const char* LIGHT_THEME_KEY = "lightTheme";
constexpr const char* DARK_THEME_KEY = "darkTheme";
constexpr const char* USE_AUTOMATIC_UPDATES_KEY = "useAutomaticUpdates";
constexpr const char* RECENT_FILES_GROUP = "recentFiles";

// One group per language that overrides a default, named by the language's key: languages/python.
constexpr const char* LANGUAGES_GROUP = "languages";

int readInt(const wxConfigBase& config, const char* key, int defaultValue, int min, int max)
{
    const long value = config.ReadLong(key, defaultValue);
    if(value < min || value > max)
    {
        return defaultValue;
    }
    return static_cast<int>(value);
}

// An empty name can't be a theme's, so it reads as the default.
wxString readThemeName(const wxConfigBase& config, const char* key, const wxString& defaultValue)
{
    const wxString name = config.Read(key, defaultValue);
    return name.empty() ? defaultValue : name;
}

// Stored by name, so reordering the enum can't change a saved choice.
const char* formatRestoreSession(RestoreSession choice)
{
    switch(choice)
    {
        case RestoreSession::ALL_DOCUMENTS:
            return "allDocuments";
        case RestoreSession::UNSAVED_DOCUMENTS:
            return "unsavedDocuments";
        case RestoreSession::NO_DOCUMENTS:
            return "noDocuments";
    }
    return "unsavedDocuments";
}

RestoreSession readRestoreSession(const wxConfigBase& config, RestoreSession defaultValue)
{
    const wxString value = config.Read(RESTORE_SESSION_KEY, wxEmptyString);
    for(const RestoreSession choice :
        { RestoreSession::ALL_DOCUMENTS, RestoreSession::UNSAVED_DOCUMENTS, RestoreSession::NO_DOCUMENTS })
    {
        if(value == formatRestoreSession(choice))
        {
            return choice;
        }
    }
    return defaultValue;
}

const char* formatAppearance(AppAppearance choice)
{
    switch(choice)
    {
        case AppAppearance::SYSTEM:
            return "system";
        case AppAppearance::LIGHT:
            return "light";
        case AppAppearance::DARK:
            return "dark";
    }
    return "system";
}

AppAppearance readAppearance(const wxConfigBase& config, AppAppearance defaultValue)
{
    const wxString value = config.Read(APPEARANCE_KEY, wxEmptyString);
    for(const AppAppearance choice : { AppAppearance::SYSTEM, AppAppearance::LIGHT, AppAppearance::DARK })
    {
        if(value == formatAppearance(choice))
        {
            return choice;
        }
    }
    return defaultValue;
}

wxString getLanguageGroup(Language language)
{
    const std::string_view key = LanguageEngine::toKey(language);
    return wxString(LANGUAGES_GROUP) + "/" + wxString::FromUTF8(key.data(), key.size());
}

wxString getRecentFileKey(std::size_t index)
{
    return wxString::Format("%s/file%zu", RECENT_FILES_GROUP, index + 1);
}

void saveRecentFiles(wxConfigBase& config, const std::vector<wxString>& paths)
{
    // wxFileConfig reports write errors to its log, which a GUI app shows in a dialog of its own.
    const wxLogNull noLog;

    // A shorter list would otherwise leave the old list's last entries behind.
    config.DeleteGroup(RECENT_FILES_GROUP);
    for(std::size_t index = 0; index < paths.size(); ++index)
    {
        config.Write(getRecentFileKey(index), paths[index]);
    }
    config.Flush();
}
}

//----------------------------------------------------------------------------------------------------------------------

SettingsModel SettingsManager::load(const wxConfigBase& config)
{
    const SettingsModel defaults;

    SettingsModel settings;
    settings.fontFace = config.Read(FONT_FACE_KEY, defaults.fontFace);
    settings.fontSize = readInt(config, FONT_SIZE_KEY, defaults.fontSize, MIN_FONT_SIZE, MAX_FONT_SIZE);
    settings.useWordWrap = config.ReadBool(USE_WORD_WRAP_KEY, defaults.useWordWrap);
    settings.showLineNumbers = config.ReadBool(SHOW_LINE_NUMBERS_KEY, defaults.showLineNumbers);
    settings.tabWidth = ConfigUtil::readTabWidth(config, TAB_WIDTH_KEY).value_or(defaults.tabWidth);
    settings.useSpacesForIndent = config.ReadBool(USE_SPACES_FOR_INDENT_KEY, defaults.useSpacesForIndent);
    settings.showStatusBar = config.ReadBool(SHOW_STATUS_BAR_KEY, defaults.showStatusBar);
    settings.showTabBarWithOneTab = config.ReadBool(SHOW_TAB_BAR_WITH_ONE_TAB_KEY, defaults.showTabBarWithOneTab);
    settings.restoreSession = readRestoreSession(config, defaults.restoreSession);
    settings.appearance = readAppearance(config, defaults.appearance);
    settings.lightTheme = readThemeName(config, LIGHT_THEME_KEY, defaults.lightTheme);
    settings.darkTheme = readThemeName(config, DARK_THEME_KEY, defaults.darkTheme);
    settings.useAutomaticUpdates = config.ReadBool(USE_AUTOMATIC_UPDATES_KEY, defaults.useAutomaticUpdates);
    for(const Language language : LanguageEngine::listLanguages())
    {
        const wxString group = getLanguageGroup(language);
        if(config.HasGroup(group))
        {
            settings.languageOverrides[language] = ConfigUtil::readEditorOverrides(config, group);
        }
    }
    return settings;
}

bool SettingsManager::change(SettingsResourceAccess& config, const std::function<void(SettingsModel&)>& applyChange)
{
    config.refresh();
    SettingsModel settings = load(config);
    applyChange(settings);

    // wxFileConfig reports write errors to its log, which a GUI app shows in a dialog of its own.
    const wxLogNull noLog;

    config.Write(FONT_FACE_KEY, settings.fontFace);
    config.Write(FONT_SIZE_KEY, settings.fontSize);
    config.Write(USE_WORD_WRAP_KEY, settings.useWordWrap);
    config.Write(SHOW_LINE_NUMBERS_KEY, settings.showLineNumbers);
    config.Write(TAB_WIDTH_KEY, settings.tabWidth);
    config.Write(USE_SPACES_FOR_INDENT_KEY, settings.useSpacesForIndent);
    config.Write(SHOW_STATUS_BAR_KEY, settings.showStatusBar);
    config.Write(SHOW_TAB_BAR_WITH_ONE_TAB_KEY, settings.showTabBarWithOneTab);
    config.Write(RESTORE_SESSION_KEY, formatRestoreSession(settings.restoreSession));
    config.Write(APPEARANCE_KEY, formatAppearance(settings.appearance));
    config.Write(LIGHT_THEME_KEY, settings.lightTheme);
    config.Write(DARK_THEME_KEY, settings.darkTheme);
    config.Write(USE_AUTOMATIC_UPDATES_KEY, settings.useAutomaticUpdates);

    // A language set back to the defaults would otherwise keep its old group.
    config.DeleteGroup(LANGUAGES_GROUP);
    for(const auto& [language, overrides] : settings.languageOverrides)
    {
        ConfigUtil::writeEditorOverrides(config, getLanguageGroup(language), overrides);
    }
    return config.Flush();
}

EditorSettingsModel SettingsManager::resolveEditorSettings(const SettingsModel& settings, Language language,
                                                           const ModelineModel& modeline,
                                                           const EditorOverridesModel& overrides)
{
    const auto found = settings.languageOverrides.find(language);
    const EditorOverridesModel languageOverrides =
        found != settings.languageOverrides.end() ? found->second : EditorOverridesModel{};
    return EditorSettingsEngine::resolve(settings, languageOverrides, modeline, overrides);
}

EditorSettingsModel SettingsManager::resolveDefaultEditorSettings(const SettingsModel& settings)
{
    return EditorSettingsEngine::resolve(settings, {}, {}, {});
}

std::string_view SettingsManager::getPreviewSample(Language language)
{
    const std::string_view key = LanguageEngine::toKey(language);
    for(const BuiltInPreview& preview : BUILT_IN_PREVIEWS)
    {
        if(std::string_view(preview.key) == key)
        {
            return preview.text;
        }
    }
    return {};
}

//----------------------------------------------------------------------------------------------------------------------
// Recent files
//----------------------------------------------------------------------------------------------------------------------

std::vector<wxString> SettingsManager::loadRecentFiles(const wxConfigBase& config)
{
    std::vector<wxString> paths;
    for(std::size_t index = 0; index < MAX_RECENT_FILES; ++index)
    {
        const wxString path = config.Read(getRecentFileKey(index), wxEmptyString);
        if(!path.empty() && std::find(paths.begin(), paths.end(), path) == paths.end())
        {
            paths.push_back(path);
        }
    }
    return paths;
}

void SettingsManager::addRecentFile(SettingsResourceAccess& config, const wxString& path)
{
    config.refresh();
    std::vector<wxString> paths = loadRecentFiles(config);
    paths.erase(std::remove(paths.begin(), paths.end(), path), paths.end());
    paths.insert(paths.begin(), path);
    if(paths.size() > MAX_RECENT_FILES)
    {
        paths.resize(MAX_RECENT_FILES);
    }
    saveRecentFiles(config, paths);
}

void SettingsManager::removeRecentFile(SettingsResourceAccess& config, const wxString& path)
{
    config.refresh();
    std::vector<wxString> paths = loadRecentFiles(config);
    paths.erase(std::remove(paths.begin(), paths.end(), path), paths.end());
    saveRecentFiles(config, paths);
}

void SettingsManager::clearRecentFiles(SettingsResourceAccess& config)
{
    config.refresh();
    saveRecentFiles(config, {});
}

//----------------------------------------------------------------------------------------------------------------------
