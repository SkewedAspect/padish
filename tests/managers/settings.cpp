//----------------------------------------------------------------------------------------------------------------------
// Settings Manager Tests
//
// Each config reads and writes a string or a file in a temporary folder, so the tests can't touch the user's settings.
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <cstddef>
#include <doctest/doctest.h>
#include <initializer_list>
#include <string_view>
#include <sys/stat.h>
#include <utility>
#include <vector>
#include <wx/fileconf.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/sstream.h>

// Managers
#include "managers/document.h"
#include "managers/settings.h"

// Resource Access
#include "resource-access/settings.h"

// Test Support
#include "support/temporaryFolder.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
void checkSame(const EditorOverridesModel& actual, const EditorOverridesModel& expected)
{
    CHECK(actual.useWordWrap == expected.useWordWrap);
    CHECK(actual.showLineNumbers == expected.showLineNumbers);
    CHECK(actual.tabWidth == expected.tabWidth);
    CHECK(actual.useSpacesForIndent == expected.useSpacesForIndent);
    CHECK(actual.font == expected.font);
}

void checkSame(const SettingsModel& actual, const SettingsModel& expected)
{
    CHECK(actual.fontFace == expected.fontFace);
    CHECK(actual.fontSize == expected.fontSize);
    CHECK(actual.useWordWrap == expected.useWordWrap);
    CHECK(actual.showLineNumbers == expected.showLineNumbers);
    CHECK(actual.tabWidth == expected.tabWidth);
    CHECK(actual.useSpacesForIndent == expected.useSpacesForIndent);
    CHECK(actual.showStatusBar == expected.showStatusBar);
    CHECK(actual.showTabBarWithOneTab == expected.showTabBarWithOneTab);
    CHECK(actual.restoreSession == expected.restoreSession);
    CHECK(actual.appearance == expected.appearance);
    CHECK(actual.lightTheme == expected.lightTheme);
    CHECK(actual.darkTheme == expected.darkTheme);
    CHECK(actual.useAutomaticUpdates == expected.useAutomaticUpdates);

    REQUIRE(actual.languageOverrides.size() == expected.languageOverrides.size());
    for(const auto& [language, overrides] : expected.languageOverrides)
    {
        REQUIRE(actual.languageOverrides.count(language) == 1);
        checkSame(actual.languageOverrides.at(language), overrides);
    }
}

// The settings saved over a new settings file, as the file's text.
wxString saveToText(const SettingsModel& settings)
{
    const TemporaryFolder folder;
    SettingsResourceAccess config(folder.getPath("settings.ini"));
    CHECK(SettingsManager::change(config, [&settings](SettingsModel& saved) { saved = settings; }));
    wxStringOutputStream output;
    config.Save(output);
    return output.GetString();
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
    settings.tabWidth = 8;
    settings.useSpacesForIndent = true;
    settings.showStatusBar = false;
    settings.showTabBarWithOneTab = false;
    settings.restoreSession = RestoreSession::ALL_DOCUMENTS;
    settings.appearance = AppAppearance::DARK;
    settings.lightTheme = "Solarized Light";
    settings.darkTheme = wxString::FromUTF8("Th\xC3\xA8me sombre");
    settings.useAutomaticUpdates = false;
    settings.languageOverrides[Language::PYTHON].tabWidth = 4;
    settings.languageOverrides[Language::PYTHON].useSpacesForIndent = true;
    settings.languageOverrides[Language::MARKDOWN].useWordWrap = true;
    settings.languageOverrides[Language::MARKDOWN].font = FontModel{ "Georgia", 14 };
    settings.languageOverrides[Language::PLAIN_TEXT].showLineNumbers = false;
    settings.languageOverrides[Language::JSON].font = FontModel{ wxString::FromUTF8("\xC3\x89toile Mono"), 9 };

    wxStringInputStream input(saveToText(settings));
    const wxFileConfig reread(input);
    checkSame(SettingsManager::load(reread), settings);
}

TEST_CASE("a language set back to the defaults loads with no overrides")
{
    const TemporaryFolder folder;
    SettingsResourceAccess config(folder.getPath("settings.ini"));
    CHECK(SettingsManager::change(config,
                                  [](SettingsModel& settings)
                                  {
                                      settings.languageOverrides[Language::CPP].tabWidth = 2;
                                      settings.languageOverrides[Language::RUBY].tabWidth = 2;
                                  }));
    CHECK(SettingsManager::change(config, [](SettingsModel& settings)
                                  { settings.languageOverrides[Language::CPP] = EditorOverridesModel{}; }));

    const SettingsModel loaded = SettingsManager::load(config);
    CHECK(loaded.languageOverrides.count(Language::CPP) == 0);
    CHECK(loaded.languageOverrides.count(Language::RUBY) == 1);
}

TEST_CASE("change writes the settings to the config's file")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("settings.ini");

    SettingsModel settings;
    settings.fontSize = 16;
    settings.useWordWrap = true;

    SettingsResourceAccess written(path);
    CHECK(SettingsManager::change(written, [&settings](SettingsModel& saved) { saved = settings; }));

    const SettingsResourceAccess reread(path);
    checkSame(SettingsManager::load(reread), settings);
}

TEST_CASE("change keeps what another running copy saved since this one read the file")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("settings.ini");
    SettingsResourceAccess first(path);
    SettingsResourceAccess second(path);

    CHECK(SettingsManager::change(first, [](SettingsModel& settings) { settings.fontSize = 16; }));
    CHECK(SettingsManager::change(second, [](SettingsModel& settings) { settings.useWordWrap = true; }));
    CHECK(SettingsManager::change(first, [](SettingsModel& settings) { settings.tabWidth = 8; }));

    const SettingsResourceAccess reread(path);
    const SettingsModel loaded = SettingsManager::load(reread);
    CHECK(loaded.fontSize == 16);
    CHECK(loaded.useWordWrap);
    CHECK(loaded.tabWidth == 8);
}

TEST_CASE("change reports a settings file it can't write")
{
    // The config flushes again when it's destroyed, and would log the same failure.
    const wxLogNull noLog;

    const TemporaryFolder folder;
    chmod(folder.getRootPath().fn_str(), 0555);

    SettingsResourceAccess config(folder.getPath("settings.ini"));
    CHECK_FALSE(SettingsManager::change(config, [](SettingsModel&) { }));
}

TEST_CASE("load uses the default for a value padish doesn't accept")
{
    wxStringInputStream stream(R"(fontSize=0
restoreSession=sometimes
appearance=sepia
useWordWrap=1
lightTheme=
tabWidth=5
[languages/python]
tabWidth=16
useSpacesForIndent=1
fontFace=Menlo
fontSize=1000
[languages/ruby]
fontFace=Menlo
[languages/lua]
fontSize=12
[languages/cobol]
tabWidth=8
)");
    const wxFileConfig config(stream);

    const SettingsModel loaded = SettingsManager::load(config);
    const SettingsModel defaults;
    CHECK(loaded.fontSize == defaults.fontSize);
    CHECK(loaded.restoreSession == defaults.restoreSession);
    CHECK(loaded.appearance == defaults.appearance);
    CHECK(loaded.lightTheme == defaults.lightTheme);
    CHECK(loaded.tabWidth == defaults.tabWidth);
    CHECK(loaded.useWordWrap);

    // A font needs both its face and a size the font dialog would accept.
    EditorOverridesModel python;
    python.useSpacesForIndent = true;
    REQUIRE(loaded.languageOverrides.count(Language::PYTHON) == 1);
    checkSame(loaded.languageOverrides.at(Language::PYTHON), python);
    for(const Language language : { Language::RUBY, Language::LUA })
    {
        REQUIRE(loaded.languageOverrides.count(language) == 1);
        checkSame(loaded.languageOverrides.at(language), EditorOverridesModel{});
    }
    CHECK(loaded.languageOverrides.size() == 3);
}

TEST_CASE("each Restore Session choice loads back the same")
{
    for(const RestoreSession choice :
        { RestoreSession::ALL_DOCUMENTS, RestoreSession::UNSAVED_DOCUMENTS, RestoreSession::NO_DOCUMENTS })
    {
        SettingsModel settings;
        settings.restoreSession = choice;

        wxStringInputStream input(saveToText(settings));
        const wxFileConfig reread(input);
        CHECK(SettingsManager::load(reread).restoreSession == choice);
    }
}

TEST_CASE("each Appearance choice loads back the same, stored by name")
{
    for(const auto& [choice, line] : {
            std::pair{ AppAppearance::SYSTEM, "appearance=system" },
            std::pair{ AppAppearance::LIGHT, "appearance=light" },
            std::pair{ AppAppearance::DARK, "appearance=dark" },
        })
    {
        SettingsModel settings;
        settings.appearance = choice;

        const wxString text = saveToText(settings);
        CHECK(text.Contains(line));

        wxStringInputStream input(text);
        const wxFileConfig reread(input);
        CHECK(SettingsManager::load(reread).appearance == choice);
    }
}

TEST_CASE("Appearance matches the system until the user chooses")
{
    CHECK(SettingsModel{}.appearance == AppAppearance::SYSTEM);
}

TEST_CASE("automatic updates are on until the user turns them off")
{
    CHECK(SettingsModel{}.useAutomaticUpdates);
}

TEST_CASE("resolveEditorSettings uses the overrides of the tab's language and no other")
{
    SettingsModel settings;
    settings.tabWidth = 4;
    settings.languageOverrides[Language::PYTHON].tabWidth = 2;

    EditorOverridesModel tab;
    CHECK(SettingsManager::resolveEditorSettings(settings, Language::PYTHON, {}, tab).tabWidth == 2);
    CHECK(SettingsManager::resolveEditorSettings(settings, Language::RUBY, {}, tab).tabWidth == 4);

    tab.tabWidth = 8;
    CHECK(SettingsManager::resolveEditorSettings(settings, Language::PYTHON, {}, tab).tabWidth == 8);
}

TEST_CASE("resolveDefaultEditorSettings leaves out every language's overrides")
{
    SettingsModel settings;
    settings.useWordWrap = true;
    settings.tabWidth = 4;
    settings.languageOverrides[Language::PLAIN_TEXT].useWordWrap = false;
    settings.languageOverrides[Language::PYTHON].tabWidth = 2;

    const EditorSettingsModel resolved = SettingsManager::resolveDefaultEditorSettings(settings);
    CHECK(resolved.useWordWrap);
    CHECK(resolved.tabWidth == 4);
    CHECK(resolved.indentWidth == 4);
}

TEST_CASE("getPreviewSample gives every language a sample with a tab and a line too long for the preview")
{
    for(const Language language : DocumentManager::listLanguages())
    {
        INFO(static_cast<int>(language));
        const std::string_view sample = SettingsManager::getPreviewSample(language);
        REQUIRE_FALSE(sample.empty());

        // A tab shows the tab width, and a long line shows word wrap.
        CHECK(sample.find('\t') != std::string_view::npos);
        std::size_t longest = 0;
        for(std::size_t start = 0; start < sample.size();)
        {
            const std::size_t end = std::min(sample.find('\n', start), sample.size());
            longest = std::max(longest, end - start);
            start = end + 1;
        }
        CHECK(longest >= 90);
    }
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
    const TemporaryFolder folder;
    SettingsResourceAccess config(folder.getPath("settings.ini"));
    SettingsManager::addRecentFile(config, "/a.txt");
    SettingsManager::addRecentFile(config, "/b.txt");
    SettingsManager::addRecentFile(config, "/c.txt");
    SettingsManager::addRecentFile(config, "/b.txt");
    CHECK(SettingsManager::loadRecentFiles(config) == std::vector<wxString>{ "/b.txt", "/c.txt", "/a.txt" });
}

TEST_CASE("addRecentFile drops the oldest file past the limit")
{
    const TemporaryFolder folder;
    SettingsResourceAccess config(folder.getPath("settings.ini"));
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
    const TemporaryFolder folder;
    SettingsResourceAccess config(folder.getPath("settings.ini"));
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

    SettingsResourceAccess written(settingsPath);
    SettingsManager::addRecentFile(written, "/tmp/removed.txt");
    for(auto path = paths.rbegin(); path != paths.rend(); ++path)
    {
        SettingsManager::addRecentFile(written, *path);
    }
    SettingsManager::removeRecentFile(written, "/tmp/removed.txt");

    const SettingsResourceAccess reread(settingsPath);
    CHECK(SettingsManager::loadRecentFiles(reread) == paths);
}

TEST_CASE("a recent file joins the list another running copy saved since this one read the file")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("settings.ini");
    SettingsResourceAccess first(path);
    SettingsResourceAccess second(path);

    SettingsManager::addRecentFile(first, "/a.txt");
    SettingsManager::addRecentFile(second, "/b.txt");
    SettingsManager::addRecentFile(first, "/c.txt");

    const SettingsResourceAccess reread(path);
    CHECK(SettingsManager::loadRecentFiles(reread) == std::vector<wxString>{ "/c.txt", "/b.txt", "/a.txt" });
}

TEST_CASE("the config holds the recent files when its file can't be written")
{
    // The config flushes again when it's destroyed, and would log the same failure.
    const wxLogNull noLog;

    const TemporaryFolder folder;
    chmod(folder.getRootPath().fn_str(), 0555);

    SettingsResourceAccess config(folder.getPath("settings.ini"));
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
