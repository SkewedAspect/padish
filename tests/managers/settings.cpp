//----------------------------------------------------------------------------------------------------------------------
// Settings Manager Tests
//
// Each config reads and writes a string or a file in a temporary folder, so the tests can't touch the user's settings.
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>
#include <sys/stat.h>
#include <wx/fileconf.h>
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
    CHECK(actual.zoom == expected.zoom);
    CHECK(actual.useWordWrap == expected.useWordWrap);
    CHECK(actual.showLineNumbers == expected.showLineNumbers);
    CHECK(actual.showStatusBar == expected.showStatusBar);
    CHECK(actual.showTabBarWithOneTab == expected.showTabBarWithOneTab);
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
    settings.zoom = -2;
    settings.useWordWrap = true;
    settings.showLineNumbers = true;
    settings.showStatusBar = false;
    settings.showTabBarWithOneTab = false;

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

TEST_CASE("load uses the default for a value outside the range padish accepts")
{
    wxStringInputStream stream("fontSize=0\nzoom=99\nuseWordWrap=1\n");
    const wxFileConfig config(stream);

    const SettingsModel loaded = SettingsManager::load(config);
    const SettingsModel defaults;
    CHECK(loaded.fontSize == defaults.fontSize);
    CHECK(loaded.zoom == defaults.zoom);
    CHECK(loaded.useWordWrap);
}

//----------------------------------------------------------------------------------------------------------------------
