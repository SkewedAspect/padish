//----------------------------------------------------------------------------------------------------------------------
// Session Manager Tests
//
// Permissions are set up with POSIX calls, so these tests run on macOS and Linux only.
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <doctest/doctest.h>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <variant>
#include <vector>
#include <wx/fileconf.h>
#include <wx/filename.h>

// Managers
#include "managers/document.h"
#include "managers/session.h"

// Resource Access
#include "resource-access/file.h"

// Test Support
#include "support/temporaryFolder.h"
#include "support/variant.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// A config that reads and writes session.ini in the given folder.
class SessionConfig
{
public:
    explicit SessionConfig(const wxString& folder)
        : config(wxEmptyString, wxEmptyString, folder + "/session.ini", wxEmptyString, wxCONFIG_USE_LOCAL_FILE)
    {
        config.SetExpandEnvVars(false);
    }

    wxFileConfig config;
};

// Back to front: the first window has a saved tab and an untitled one with unsaved changes, which is active. The
// second has one saved file with unsaved changes.
SessionModel buildSession()
{
    SessionTabModel saved;
    saved.tabID = 3;
    saved.path = "/folder/saved.txt";
    saved.anchor = 1;
    saved.caret = 4;
    saved.firstVisibleLine = 2;
    saved.zoom = -1;
    saved.overrides.useWordWrap = true;
    saved.overrides.tabWidth = 2;
    saved.overrides.font = FontModel{ wxString::FromUTF8("\xC3\x89toile Mono"), 15 };
    saved.language = Language::PYTHON;
    saved.stamp = FileStamp{ 1764547200123456789, 12, 987654 };
    saved.fileEncoding = Encoding::UTF16BE_BOM;

    SessionTabModel untitled;
    untitled.tabID = 5;
    untitled.overrides.showLineNumbers = false;
    untitled.overrides.useSpacesForIndent = true;
    untitled.unsaved = UnsavedDocumentModel{ Encoding::UTF16LE_BOM, LineEnding::CRLF };

    SessionWindowModel first;
    first.geometry = { { "x", 10 }, { "y", 20 }, { "w", 800 }, { "h", 600 } };
    first.showStatusBar = false;
    first.tabs = { saved, untitled };
    first.activeTabID = 5;

    SessionTabModel edited;
    edited.tabID = 8;
    edited.path = wxString::FromUTF8("/folder/\xC3\xA9" "dited.txt");
    edited.caret = 7;
    edited.unsaved = UnsavedDocumentModel{ Encoding::WINDOWS_1252, LineEnding::LF };

    // Read as UTF-8, and changed to Windows-1252 since.
    edited.fileEncoding = Encoding::UTF8;

    // A file modified before 1970, and the largest numbers a size and index can hold.
    edited.stamp = FileStamp{ -1, UINT64_MAX, UINT64_MAX };

    SessionWindowModel second;
    second.tabs = { edited };
    second.activeTabID = 8;

    return { { first, second } };
}

std::map<int, std::string_view> buildTexts()
{
    return { { 5, "untitled text" }, { 8, "edited text" } };
}

void checkSame(const SessionTabModel& actual, const SessionTabModel& expected)
{
    CHECK(actual.tabID == expected.tabID);
    CHECK(actual.path == expected.path);
    CHECK(actual.anchor == expected.anchor);
    CHECK(actual.caret == expected.caret);
    CHECK(actual.firstVisibleLine == expected.firstVisibleLine);
    CHECK(actual.zoom == expected.zoom);
    CHECK(actual.overrides.useWordWrap == expected.overrides.useWordWrap);
    CHECK(actual.overrides.showLineNumbers == expected.overrides.showLineNumbers);
    CHECK(actual.overrides.tabWidth == expected.overrides.tabWidth);
    CHECK(actual.overrides.useSpacesForIndent == expected.overrides.useSpacesForIndent);
    CHECK(actual.overrides.font == expected.overrides.font);
    CHECK(actual.language == expected.language);
    REQUIRE(actual.stamp.has_value() == expected.stamp.has_value());
    if(actual.stamp)
    {
        CHECK(actual.stamp->modified == expected.stamp->modified);
        CHECK(actual.stamp->size == expected.stamp->size);
        CHECK(actual.stamp->index == expected.stamp->index);
    }
    CHECK(actual.fileEncoding == expected.fileEncoding);
    REQUIRE(actual.unsaved.has_value() == expected.unsaved.has_value());
    if(actual.unsaved)
    {
        CHECK(actual.unsaved->encoding == expected.unsaved->encoding);
        CHECK(actual.unsaved->lineEnding == expected.unsaved->lineEnding);
    }
}

void checkSame(const SessionWindowModel& actual, const SessionWindowModel& expected)
{
    CHECK(actual.geometry == expected.geometry);
    CHECK(actual.showStatusBar == expected.showStatusBar);
    CHECK(actual.activeTabID == expected.activeTabID);
    REQUIRE(actual.tabs.size() == expected.tabs.size());
    for(std::size_t index = 0; index < actual.tabs.size(); ++index)
    {
        checkSame(actual.tabs[index], expected.tabs[index]);
    }
}

std::string readText(const wxString& textFolder, int tabID)
{
    return requireAlternative<SessionTextLoad::Loaded>(SessionManager::loadText(textFolder, tabID)).text;
}
}

//----------------------------------------------------------------------------------------------------------------------
// Loading
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("load returns no windows when nothing is saved")
{
    const TemporaryFolder folder;
    const SessionConfig session(folder.getRootPath());
    CHECK(SessionManager::load(session.config, RestoreSession::ALL_DOCUMENTS).windows.empty());
}

TEST_CASE("a saved session loads back the same with All Documents, with the unsaved texts in their files")
{
    const TemporaryFolder folder;
    const wxString textFolder = folder.getPath("session");
    const SessionModel saved = buildSession();
    {
        SessionConfig session(folder.getRootPath());
        CHECK(SessionManager::save(session.config, textFolder, saved, buildTexts(), {}));
    }

    const SessionConfig reread(folder.getRootPath());
    const SessionModel loaded = SessionManager::load(reread.config, RestoreSession::ALL_DOCUMENTS);
    REQUIRE(loaded.windows.size() == 2);
    checkSame(loaded.windows[0], saved.windows[0]);
    checkSame(loaded.windows[1], saved.windows[1]);

    CHECK(readText(textFolder, 5) == "untitled text");
    CHECK(readText(textFolder, 8) == "edited text");
    CHECK_FALSE(wxFileName::FileExists(textFolder + "/3.txt"));
}

TEST_CASE("a tab whose language padish doesn't know loads without one")
{
    const TemporaryFolder folder;
    SessionConfig session(folder.getRootPath());
    CHECK(SessionManager::save(session.config, folder.getPath("session"), buildSession(), buildTexts(), {}));
    session.config.Write("/windows/1/tabs/1/language", "cobol");

    const SessionModel loaded = SessionManager::load(session.config, RestoreSession::ALL_DOCUMENTS);
    REQUIRE_FALSE(loaded.windows.empty());
    REQUIRE_FALSE(loaded.windows[0].tabs.empty());
    CHECK(loaded.windows[0].tabs[0].path == "/folder/saved.txt");
    CHECK_FALSE(loaded.windows[0].tabs[0].language.has_value());
}

TEST_CASE("a tab whose file's encoding padish doesn't know loads without one, and an Untitled tab has none")
{
    const TemporaryFolder folder;
    SessionConfig session(folder.getRootPath());
    CHECK(SessionManager::save(session.config, folder.getPath("session"), buildSession(), buildTexts(), {}));
    session.config.Write("/windows/1/tabs/1/encoding", "ebcdic");

    const SessionModel loaded = SessionManager::load(session.config, RestoreSession::ALL_DOCUMENTS);
    REQUIRE_FALSE(loaded.windows.empty());
    REQUIRE(loaded.windows[0].tabs.size() == 2);
    CHECK(loaded.windows[0].tabs[0].path == "/folder/saved.txt");
    CHECK_FALSE(loaded.windows[0].tabs[0].fileEncoding.has_value());
    CHECK_FALSE(loaded.windows[0].tabs[1].fileEncoding.has_value());
}

TEST_CASE("the other choices bring back only the tabs with unsaved changes")
{
    const TemporaryFolder folder;
    SessionModel saved = buildSession();
    saved.windows[0].activeTabID = 3;

    SessionTabModel savedOnly;
    savedOnly.tabID = 9;
    savedOnly.path = "/folder/other.txt";
    SessionWindowModel third;
    third.tabs = { savedOnly };
    third.activeTabID = 9;
    saved.windows.push_back(third);

    SessionConfig session(folder.getRootPath());
    CHECK(SessionManager::save(session.config, folder.getPath("session"), saved, buildTexts(), {}));

    for(const RestoreSession choice : { RestoreSession::UNSAVED_DOCUMENTS, RestoreSession::NO_DOCUMENTS })
    {
        const SessionModel loaded = SessionManager::load(session.config, choice);

        // The third window had no unsaved changes, and the first window's active tab is gone, so its first tab shows.
        REQUIRE(loaded.windows.size() == 2);
        REQUIRE(loaded.windows[0].tabs.size() == 1);
        CHECK(loaded.windows[0].tabs[0].tabID == 5);
        CHECK(loaded.windows[0].activeTabID == 5);
        REQUIRE(loaded.windows[1].tabs.size() == 1);
        CHECK(loaded.windows[1].tabs[0].tabID == 8);
    }
}

TEST_CASE("loadText reports a tab without a text file as missing")
{
    const TemporaryFolder folder;
    CHECK(std::holds_alternative<SessionTextLoad::Missing>(SessionManager::loadText(folder.getRootPath(), 42)));
}

TEST_CASE("loadTabDocuments reads an unchanged file in the tab's encoding, and detects a changed one again")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("menu.txt");
    createFile(path, "caf\xC3\xA9");

    SessionTabModel tab;
    tab.tabID = 1;
    tab.path = path;
    tab.stamp = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path, std::nullopt)).document.stamp;
    tab.fileEncoding = Encoding::WINDOWS_1252;

    SessionTabDocuments documents = SessionManager::loadTabDocuments(folder.getRootPath(), tab);
    REQUIRE(documents.file);
    auto file = requireAlternative<DocumentLoad::Loaded>(*documents.file);
    CHECK(file.document.encoding == Encoding::WINDOWS_1252);
    CHECK(file.text == "caf\xC3\x83\xC2\xA9");
    CHECK_FALSE(documents.unsavedText);

    REQUIRE(tab.stamp);
    tab.stamp->size += 1;
    documents = SessionManager::loadTabDocuments(folder.getRootPath(), tab);
    REQUIRE(documents.file);
    file = requireAlternative<DocumentLoad::Loaded>(*documents.file);
    CHECK(file.document.encoding == Encoding::UTF8);
    CHECK(file.text == "caf\xC3\xA9");
}

TEST_CASE("hasDocument is false for a tab with nothing left to show")
{
    const TemporaryFolder folder;
    const wxString& textFolder = folder.getRootPath();
    const auto hasDocument = [&textFolder](const SessionTabModel& tab)
    {
        return SessionManager::hasDocument(SessionManager::loadTabDocuments(textFolder, tab));
    };

    SessionTabModel untitled;
    untitled.tabID = 1;
    CHECK(hasDocument(untitled));
    untitled.unsaved = UnsavedDocumentModel{};
    CHECK_FALSE(hasDocument(untitled));
    createFile(folder.getPath("1.txt"), "draft");
    CHECK(hasDocument(untitled));

    SessionTabModel moved;
    moved.tabID = 2;
    moved.path = folder.getPath("moved.txt");
    CHECK_FALSE(hasDocument(moved));
    moved.unsaved = UnsavedDocumentModel{};
    CHECK_FALSE(hasDocument(moved));
    createFile(folder.getPath("2.txt"), "draft");
    CHECK(hasDocument(moved));
    moved.unsaved.reset();
    createFile(moved.path, "saved");
    CHECK(hasDocument(moved));
}

TEST_CASE("findTextDue gives a changed text the time of its last write, unless it's large")
{
    const WrittenSessionText written{ 3, std::chrono::steady_clock::time_point(std::chrono::seconds(100)) };
    CHECK_FALSE(SessionManager::findTextDue(written, 3, 10));
    CHECK(SessionManager::findTextDue(written, 4, 10) == written.time);
    CHECK(SessionManager::findTextDue(written, 4, 32UL * 1024 * 1024) == written.time);
}

TEST_CASE("findTextDue holds a large text back about a second per megabyte, and at most five minutes")
{
    const WrittenSessionText written{ 3, std::chrono::steady_clock::time_point(std::chrono::seconds(100)) };
    CHECK_FALSE(SessionManager::findTextDue(written, 3, 50'000'000));
    CHECK(SessionManager::findTextDue(written, 4, 50'000'000) == written.time + std::chrono::seconds(50));
    CHECK(SessionManager::findTextDue(written, 4, 2'000'000'000) == written.time + std::chrono::minutes(5));
}

TEST_CASE("lock creates the session's folder and gives the session to one holder at a time")
{
    const TemporaryFolder folder;
    const wxString sessionFolder = folder.getPath("one/two");

    const std::unique_ptr<wxFile> first = SessionManager::lock(sessionFolder);
    CHECK(first != nullptr);
    CHECK(SessionManager::lock(sessionFolder) == nullptr);
}

TEST_CASE("findHighestTabID takes the highest ID among the session's tabs and the text files")
{
    const TemporaryFolder folder;
    const wxString textFolder = folder.getPath("session");
    SessionConfig session(folder.getRootPath());
    CHECK(SessionManager::findHighestTabID(session.config, textFolder) == 0);

    CHECK(SessionManager::save(session.config, textFolder, buildSession(), buildTexts(), {}));
    CHECK(SessionManager::findHighestTabID(session.config, textFolder) == 8);

    // Written after the save, which would delete them.
    createFile(textFolder + "/12.txt", "left behind");
    createFile(textFolder + "/notes.txt", "not a tab");
    CHECK(SessionManager::findHighestTabID(session.config, textFolder) == 12);
}

//----------------------------------------------------------------------------------------------------------------------
// Saving
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("save writes a text only when it differs from its file's, or the file is gone")
{
    const TemporaryFolder folder;
    const wxString textFolder = folder.getPath("session");
    SessionConfig session(folder.getRootPath());
    CHECK(SessionManager::save(session.config, textFolder, buildSession(), buildTexts(), {}));

    // A file that the next save would replace if it wrote the text again.
    createFile(textFolder + "/5.txt", "not rewritten");
    CHECK(SessionManager::save(session.config, textFolder, buildSession(), buildTexts(), {}));
    CHECK(readText(textFolder, 5) == "not rewritten");

    const std::map<int, std::string_view> changed = { { 5, "untitled text, changed" }, { 8, "edited text" } };
    CHECK(SessionManager::save(session.config, textFolder, buildSession(), changed, {}));
    CHECK(readText(textFolder, 5) == "untitled text, changed");

    FileResourceAccess::deleteFile(textFolder + "/8.txt");
    CHECK(SessionManager::save(session.config, textFolder, buildSession(), changed, {}));
    CHECK(readText(textFolder, 8) == "edited text");
}

TEST_CASE("save keeps the file of a text it's told hasn't changed, without needing the text")
{
    const TemporaryFolder folder;
    const wxString textFolder = folder.getPath("session");
    SessionConfig session(folder.getRootPath());
    CHECK(SessionManager::save(session.config, textFolder, buildSession(), buildTexts(), {}));

    const std::map<int, std::string_view> onlyEdited = { { 8, "edited text, changed" } };
    CHECK(SessionManager::save(session.config, textFolder, buildSession(), onlyEdited, { 5 }));
    CHECK(readText(textFolder, 5) == "untitled text");
    CHECK(readText(textFolder, 8) == "edited text, changed");
}

TEST_CASE("a text said to be unchanged whose file is gone needs its text")
{
    const TemporaryFolder folder;
    const wxString textFolder = folder.getPath("session");
    SessionConfig session(folder.getRootPath());
    CHECK(SessionManager::save(session.config, textFolder, buildSession(), buildTexts(), {}));

    FileResourceAccess::deleteFile(textFolder + "/5.txt");
    const std::map<int, std::string_view> onlyEdited = { { 8, "edited text" } };
    CHECK_FALSE(SessionManager::save(session.config, textFolder, buildSession(), onlyEdited, { 5 }));
    CHECK(SessionManager::save(session.config, textFolder, buildSession(), buildTexts(), { 5 }));
    CHECK(readText(textFolder, 5) == "untitled text");
}

TEST_CASE("save deletes the files in the text folder that the session doesn't name")
{
    const TemporaryFolder folder;
    const wxString textFolder = folder.getPath("session");
    FileResourceAccess::createFolder(textFolder);
    createFile(textFolder + "/3.txt", "a saved tab's old text");
    createFile(textFolder + "/99.txt", "a closed tab's text");
    createFile(textFolder + "/5.txt.tmp", "left by a crash");

    SessionConfig session(folder.getRootPath());
    CHECK(SessionManager::save(session.config, textFolder, buildSession(), buildTexts(), {}));

    std::vector<wxString> names = FileResourceAccess::listFiles(textFolder);
    std::sort(names.begin(), names.end());
    CHECK(names == std::vector<wxString>{ "5.txt", "8.txt" });
}

TEST_CASE("save keeps the unsaved texts and their folder to this user alone")
{
    const TemporaryFolder folder;
    const wxString textFolder = folder.getPath("session");
    const mode_t mask = umask(022);
    bool isSaved = false;
    {
        SessionConfig session(folder.getRootPath());
        isSaved = SessionManager::save(session.config, textFolder, buildSession(), buildTexts(), {});
    }
    umask(mask);
    CHECK(isSaved);

    // The low nine bits of the mode are the permission bits. `struct` is needed because stat is also a function.
    struct stat info{};
    REQUIRE(stat(textFolder.fn_str(), &info) == 0);
    CHECK((static_cast<unsigned int>(info.st_mode) & 0777U) == 0700U);
    REQUIRE(stat((textFolder + "/5.txt").fn_str(), &info) == 0);
    CHECK((static_cast<unsigned int>(info.st_mode) & 0777U) == 0600U);
}

TEST_CASE("save deletes no text files when the session can't be written")
{
    const TemporaryFolder folder;
    const wxString textFolder = folder.getPath("session");
    FileResourceAccess::createFolder(textFolder);
    createFile(textFolder + "/99.txt", "a closed tab's text");

    const wxString sessionFolder = folder.getPath("readOnly");
    FileResourceAccess::createFolder(sessionFolder);
    SessionConfig session(sessionFolder);
    chmod(sessionFolder.fn_str(), 0555);

    CHECK_FALSE(SessionManager::save(session.config, textFolder, buildSession(), buildTexts(), {}));
    CHECK(wxFileName::FileExists(textFolder + "/99.txt"));
    chmod(sessionFolder.fn_str(), 0755);
}

TEST_CASE("a text that couldn't be written is written by the next save")
{
    const TemporaryFolder folder;
    const wxString textFolder = folder.getPath("session");
    SessionConfig session(folder.getRootPath());
    CHECK(SessionManager::save(session.config, textFolder, buildSession(), buildTexts(), {}));

    const std::map<int, std::string_view> changed = { { 5, "untitled text, changed" }, { 8, "edited text" } };
    const wxString textPath = textFolder + "/5.txt";
    chmod(textPath.fn_str(), 0444);
    CHECK_FALSE(SessionManager::save(session.config, textFolder, buildSession(), changed, {}));
    chmod(textPath.fn_str(), 0644);
    CHECK(readText(textFolder, 5) == "untitled text");

    CHECK(SessionManager::save(session.config, textFolder, buildSession(), changed, {}));
    CHECK(readText(textFolder, 5) == "untitled text, changed");
}

TEST_CASE("an unsaved tab with no text given is saved without one")
{
    const TemporaryFolder folder;
    const wxString textFolder = folder.getPath("session");
    SessionConfig session(folder.getRootPath());

    const std::map<int, std::string_view> onlyFirst = { { 5, "untitled text" } };
    CHECK_FALSE(SessionManager::save(session.config, textFolder, buildSession(), onlyFirst, {}));
    CHECK(std::holds_alternative<SessionTextLoad::Missing>(SessionManager::loadText(textFolder, 8)));
    CHECK(SessionManager::load(session.config, RestoreSession::UNSAVED_DOCUMENTS).windows.size() == 2);
}

//----------------------------------------------------------------------------------------------------------------------
