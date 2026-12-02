//----------------------------------------------------------------------------------------------------------------------
// Settings Manager Tests
//
// Each config reads and writes a string or a file in a temporary folder, so the tests can't touch the user's settings.
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <doctest/doctest.h>
#include <initializer_list>
#include <sys/stat.h>
#include <vector>
#include <wx/fileconf.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/sstream.h>

// Managers
#include "managers/settings.h"

// Test Support
#include "support/temporaryFolder.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
void checkSame(const SettingsModel& actual, const SettingsModel& expected)
{
    CHECK(actual.fontFace == expected.fontFace);
    CHECK(actual.fontSize == expected.fontSize);
    CHECK(actual.useWordWrap == expected.useWordWrap);
    CHECK(actual.showLineNumbers == expected.showLineNumbers);
    CHECK(actual.showStatusBar == expected.showStatusBar);
    CHECK(actual.showTabBarWithOneTab == expected.showTabBarWithOneTab);
    CHECK(actual.restoreSession == expected.restoreSession);
    CHECK(actual.lightTheme == expected.lightTheme);
    CHECK(actual.darkTheme == expected.darkTheme);
}
}

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("load returns the defaults when nothing is saved")
{
    wxStringInputStream stream("");
    const wxFileConfig config(stream);
    checkSame(SettingsManager::load(config), SettingsModel{});
}

TEST_CASE("saved settings load back the same")
{
    SettingsModel settings;
    settings.fontFace = wxString::FromUTF8("\xC3\x89toile Mono");
    settings.fontSize = 16;
    settings.useWordWrap = true;
    settings.showLineNumbers = true;
    settings.showStatusBar = false;
    settings.showTabBarWithOneTab = false;
    settings.restoreSession = RestoreSession::ALL_DOCUMENTS;
    settings.lightTheme = "Solarized Light";
    settings.darkTheme = wxString::FromUTF8("Th\xC3\xA8me sombre");

    wxStringInputStream emptyStream("");
    wxFileConfig written(emptyStream);
    CHECK(SettingsManager::save(written, settings));

    wxStringOutputStream output;
    written.Save(output);
    wxStringInputStream input(output.GetString());
    const wxFileConfig reread(input);
    checkSame(SettingsManager::load(reread), settings);
}

TEST_CASE("save writes the settings to the config's file")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("settings.ini");

    SettingsModel settings;
    settings.fontSize = 16;
    settings.useWordWrap = true;

    wxFileConfig written(wxEmptyString, wxEmptyString, path, wxEmptyString, wxCONFIG_USE_LOCAL_FILE);
    CHECK(SettingsManager::save(written, settings));

    const wxFileConfig reread(wxEmptyString, wxEmptyString, path, wxEmptyString, wxCONFIG_USE_LOCAL_FILE);
    checkSame(SettingsManager::load(reread), settings);
}

TEST_CASE("save reports a settings file it can't write")
{
    // The config flushes again when it's destroyed, and would log the same failure.
    const wxLogNull noLog;

    const TemporaryFolder folder;
    chmod(folder.getRootPath().fn_str(), 0555);

    wxFileConfig config(wxEmptyString, wxEmptyString, folder.getPath("settings.ini"), wxEmptyString,
                        wxCONFIG_USE_LOCAL_FILE);
    CHECK_FALSE(SettingsManager::save(config, SettingsModel{}));
}

TEST_CASE("load uses the default for a value padish doesn't accept")
{
    wxStringInputStream stream("fontSize=0\nrestoreSession=sometimes\nuseWordWrap=1\nlightTheme=\n");
    const wxFileConfig config(stream);

    const SettingsModel loaded = SettingsManager::load(config);
    const SettingsModel defaults;
    CHECK(loaded.fontSize == defaults.fontSize);
    CHECK(loaded.restoreSession == defaults.restoreSession);
    CHECK(loaded.lightTheme == defaults.lightTheme);
    CHECK(loaded.useWordWrap);
}

TEST_CASE("each Restore Session choice loads back the same")
{
    for(const RestoreSession choice :
        { RestoreSession::ALL_DOCUMENTS, RestoreSession::UNSAVED_DOCUMENTS, RestoreSession::NO_DOCUMENTS })
    {
        SettingsModel settings;
        settings.restoreSession = choice;

        wxStringInputStream emptyStream("");
        wxFileConfig config(emptyStream);
        CHECK(SettingsManager::save(config, settings));
        CHECK(SettingsManager::load(config).restoreSession == choice);
    }
}

TEST_CASE("resolveEditorSettings uses the defaults where a tab has no override")
{
    SettingsModel settings;
    settings.useWordWrap = true;
    settings.showLineNumbers = false;

    const EditorSettingsModel resolved = SettingsManager::resolveEditorSettings(settings, EditorOverridesModel{});
    CHECK(resolved.useWordWrap);
    CHECK_FALSE(resolved.showLineNumbers);
}

TEST_CASE("resolveEditorSettings uses a tab's overrides over the defaults")
{
    SettingsModel settings;
    settings.useWordWrap = true;
    settings.showLineNumbers = false;

    EditorOverridesModel overrides;
    overrides.useWordWrap = false;
    overrides.showLineNumbers = true;

    const EditorSettingsModel resolved = SettingsManager::resolveEditorSettings(settings, overrides);
    CHECK_FALSE(resolved.useWordWrap);
    CHECK(resolved.showLineNumbers);
}

//----------------------------------------------------------------------------------------------------------------------
// Recent files
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("loadRecentFiles returns nothing when nothing is saved")
{
    wxStringInputStream stream("");
    const wxFileConfig config(stream);
    CHECK(SettingsManager::loadRecentFiles(config).empty());
}

TEST_CASE("addRecentFile puts the file first, moving it up when it's already there")
{
    wxStringInputStream stream("");
    wxFileConfig config(stream);
    SettingsManager::addRecentFile(config, "/a.txt");
    SettingsManager::addRecentFile(config, "/b.txt");
    SettingsManager::addRecentFile(config, "/c.txt");
    SettingsManager::addRecentFile(config, "/b.txt");
    CHECK(SettingsManager::loadRecentFiles(config) == std::vector<wxString>{ "/b.txt", "/c.txt", "/a.txt" });
}

TEST_CASE("addRecentFile drops the oldest file past the limit")
{
    wxStringInputStream stream("");
    wxFileConfig config(stream);
    for(std::size_t index = 0; index <= SettingsManager::MAX_RECENT_FILES; ++index)
    {
        SettingsManager::addRecentFile(config, wxString::Format("/%zu.txt", index));
    }

    const std::vector<wxString> paths = SettingsManager::loadRecentFiles(config);
    REQUIRE(paths.size() == SettingsManager::MAX_RECENT_FILES);
    CHECK(paths.front() == wxString::Format("/%zu.txt", SettingsManager::MAX_RECENT_FILES));
    CHECK(paths.back() == "/1.txt");
}

TEST_CASE("removeRecentFile and clearRecentFiles leave the others")
{
    wxStringInputStream stream("");
    wxFileConfig config(stream);
    SettingsManager::addRecentFile(config, "/a.txt");
    SettingsManager::addRecentFile(config, "/b.txt");
    SettingsManager::addRecentFile(config, "/c.txt");

    SettingsManager::removeRecentFile(config, "/b.txt");
    CHECK(SettingsManager::loadRecentFiles(config) == std::vector<wxString>{ "/c.txt", "/a.txt" });

    SettingsManager::clearRecentFiles(config);
    CHECK(SettingsManager::loadRecentFiles(config).empty());
}

TEST_CASE("recent files load back from the config's file exactly as they were added")
{
    const TemporaryFolder folder;
    const wxString settingsPath = folder.getPath("settings.ini");
    const std::vector<wxString> paths = {
        wxString::FromUTF8("/tmp/\xC3\xA9t\xC3\xA9 \xF0\x9F\x91\x8B.txt"),
        R"(/tmp/back\slash "quoted" trailing )",
        " /tmp/leading space.txt",
        "/tmp/semi;colon=equals#hash[x].txt",
        "/tmp/$HOME notes.txt",
    };

    // As in PadishApp, so a $ in a path isn't read as an environment variable.
    wxFileConfig written(wxEmptyString, wxEmptyString, settingsPath, wxEmptyString, wxCONFIG_USE_LOCAL_FILE);
    written.SetExpandEnvVars(false);
    SettingsManager::addRecentFile(written, "/tmp/removed.txt");
    for(auto path = paths.rbegin(); path != paths.rend(); ++path)
    {
        SettingsManager::addRecentFile(written, *path);
    }
    SettingsManager::removeRecentFile(written, "/tmp/removed.txt");

    wxFileConfig reread(wxEmptyString, wxEmptyString, settingsPath, wxEmptyString, wxCONFIG_USE_LOCAL_FILE);
    reread.SetExpandEnvVars(false);
    CHECK(SettingsManager::loadRecentFiles(reread) == paths);
}

TEST_CASE("the config holds the recent files when its file can't be written")
{
    // The config flushes again when it's destroyed, and would log the same failure.
    const wxLogNull noLog;

    const TemporaryFolder folder;
    chmod(folder.getRootPath().fn_str(), 0555);

    wxFileConfig config(wxEmptyString, wxEmptyString, folder.getPath("settings.ini"), wxEmptyString,
                        wxCONFIG_USE_LOCAL_FILE);
    SettingsManager::addRecentFile(config, "/a.txt");
    CHECK(SettingsManager::loadRecentFiles(config) == std::vector<wxString>{ "/a.txt" });
    CHECK_FALSE(wxFileName::FileExists(folder.getPath("settings.ini")));
}

TEST_CASE("loadRecentFiles skips empty entries and repeats")
{
    wxStringInputStream stream("[recentFiles]\nfile1=/a.txt\nfile2=\nfile3=/a.txt\nfile4=/b.txt\n");
    const wxFileConfig config(stream);
    CHECK(SettingsManager::loadRecentFiles(config) == std::vector<wxString>{ "/a.txt", "/b.txt" });
}

//----------------------------------------------------------------------------------------------------------------------
