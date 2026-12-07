//----------------------------------------------------------------------------------------------------------------------
// Session Manager
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include <wx/arrstr.h>

// Managers
#include "managers/document.h"
#include "managers/session.h"

// Models
#include "models/document.h"

// Engines
#include "engines/language.h"

// Resource Access
#include "resource-access/editorSettings.h"
#include "resource-access/file.h"

// Utils
#include "utils/config.h"
#include "utils/overloaded.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// Windows are numbered groups from back to front, and each holds its tabs as numbered groups in order.
constexpr const char* WINDOWS_GROUP = "/windows";
constexpr const char* GEOMETRY_GROUP = "geometry";
constexpr const char* TABS_GROUP = "tabs";
constexpr const char* UNSAVED_GROUP = "unsaved";

constexpr const char* SHOW_STATUS_BAR_KEY = "showStatusBar";
constexpr const char* ACTIVE_TAB_KEY = "activeTab";
constexpr const char* TAB_ID_KEY = "id";
constexpr const char* PATH_KEY = "path";
constexpr const char* ANCHOR_KEY = "anchor";
constexpr const char* CARET_KEY = "caret";
constexpr const char* FIRST_VISIBLE_LINE_KEY = "firstVisibleLine";
constexpr const char* ZOOM_KEY = "zoom";
constexpr const char* LANGUAGE_KEY = "language";
// A tab's fileEncoding, and in its unsaved group the encoding saving writes.
constexpr const char* ENCODING_KEY = "encoding";
constexpr const char* LINE_ENDING_KEY = "lineEnding";

// The length and hash of the text as its file was last written. A save writes the text again only when they differ.
constexpr const char* TEXT_STAMP_KEY = "textStamp";

// The tab's FileStamp, its numbers joined by colons.
constexpr const char* FILE_STAMP_KEY = "fileStamp";

// A text larger than this waits between writes, about a second per megabyte, and at most MAX_WRITE_WAIT.
constexpr std::size_t LARGE_TEXT_SIZE = 32UL * 1024 * 1024;
constexpr std::size_t BYTES_PER_MILLISECOND = 1000;
constexpr std::chrono::milliseconds MAX_WRITE_WAIT{ 300000 };

wxString getWindowGroup(std::size_t index)
{
    return wxString::Format("%s/%zu", WINDOWS_GROUP, index + 1);
}

wxString getTabGroup(const wxString& windowGroup, std::size_t index)
{
    return wxString::Format("%s/%s/%zu", windowGroup, TABS_GROUP, index + 1);
}

wxString getTextName(int tabID)
{
    return wxString::Format("%d.txt", tabID);
}

wxString getTextPath(const wxString& textFolder, int tabID)
{
    return textFolder + "/" + getTextName(tabID);
}

wxString formatTextStamp(std::string_view text)
{
    return wxString::Format("%zu:%zu", text.size(), std::hash<std::string_view>{}(text));
}

// Stored by name, so reordering the enum can't change a saved value.
const char* formatEncoding(Encoding encoding)
{
    switch(encoding)
    {
        case Encoding::UTF8:
            return "utf8";
        case Encoding::UTF8_BOM:
            return "utf8BOM";
        case Encoding::UTF16LE_BOM:
            return "utf16LE";
        case Encoding::UTF16BE_BOM:
            return "utf16BE";
        case Encoding::WINDOWS_1252:
            return "windows1252";
    }
    return "utf8";
}

std::optional<Encoding> readEncoding(const wxConfigBase& config, const wxString& key)
{
    const wxString value = config.Read(key, wxEmptyString);
    for(const Encoding encoding : ENCODINGS)
    {
        if(value == formatEncoding(encoding))
        {
            return encoding;
        }
    }
    return std::nullopt;
}

const char* formatLineEnding(LineEnding lineEnding)
{
    switch(lineEnding)
    {
        case LineEnding::LF:
            return "lf";
        case LineEnding::CRLF:
            return "crlf";
        case LineEnding::CR:
            return "cr";
        case LineEnding::MIXED:
            return "mixed";
        case LineEnding::NONE:
            return "none";
    }
    return "none";
}

LineEnding readLineEnding(const wxConfigBase& config, const wxString& key)
{
    const wxString value = config.Read(key, wxEmptyString);
    for(const LineEnding lineEnding : LINE_ENDINGS)
    {
        if(value == formatLineEnding(lineEnding))
        {
            return lineEnding;
        }
    }
    return LineEnding::NONE;
}

wxString formatLanguage(Language language)
{
    const std::string_view key = LanguageEngine::toKey(language);
    return wxString::FromUTF8(key.data(), key.size());
}

std::optional<Language> readLanguage(const wxConfigBase& config, const wxString& key)
{
    return LanguageEngine::fromKey(config.Read(key, wxEmptyString).utf8_string());
}

std::size_t readSize(const wxConfigBase& config, const wxString& key)
{
    const long value = config.ReadLong(key, 0);
    return value < 0 ? 0 : static_cast<std::size_t>(value);
}

// Not wxString::Format(): Windows XP's C library doesn't know printf's ll size.
wxString formatFileStamp(const FileStamp& stamp)
{
    return std::to_string(stamp.modified) + ":" + std::to_string(stamp.size) + ":" + std::to_string(stamp.index);
}

// Anything but three numbers reads as no stamp.
std::optional<FileStamp> readFileStamp(const wxConfigBase& config, const wxString& key)
{
    const wxArrayString parts = wxSplit(config.Read(key, wxEmptyString), ':', '\0');
    wxLongLong_t modified = 0;
    wxULongLong_t size = 0;
    wxULongLong_t index = 0;
    if(parts.size() != 3 || !parts[0].ToLongLong(&modified) || !parts[1].ToULongLong(&size) ||
       !parts[2].ToULongLong(&index))
    {
        return std::nullopt;
    }
    return FileStamp{
        static_cast<std::int64_t>(modified),
        static_cast<std::uint64_t>(size),
        static_cast<std::uint64_t>(index),
    };
}

std::map<wxString, int> readGeometry(const wxConfigBase& config, const wxString& group)
{
    std::map<wxString, int> geometry;
    if(!config.HasGroup(group))
    {
        return geometry;
    }

    // wxConfig lists the entries of its current group, and the changer puts the old one back when it goes.
    const wxConfigPathChanger changer(&config, group + "/");
    wxString name;
    long cookie = 0;
    for(bool found = config.GetFirstEntry(name, cookie); found; found = config.GetNextEntry(name, cookie))
    {
        geometry[name] = static_cast<int>(config.ReadLong(name, 0));
    }
    return geometry;
}

SessionTabModel readTab(const wxConfigBase& config, const wxString& group)
{
    SessionTabModel tab;
    tab.tabID = static_cast<int>(config.ReadLong(group + "/" + TAB_ID_KEY, 0));
    tab.path = config.Read(group + "/" + PATH_KEY, wxEmptyString);
    tab.anchor = readSize(config, group + "/" + ANCHOR_KEY);
    tab.caret = readSize(config, group + "/" + CARET_KEY);
    tab.firstVisibleLine = readSize(config, group + "/" + FIRST_VISIBLE_LINE_KEY);
    tab.zoom = static_cast<int>(config.ReadLong(group + "/" + ZOOM_KEY, 0));
    tab.overrides = EditorSettingsResourceAccess::readOverrides(config, group);
    tab.language = readLanguage(config, group + "/" + LANGUAGE_KEY);
    tab.stamp = readFileStamp(config, group + "/" + FILE_STAMP_KEY);
    if(!tab.path.empty())
    {
        tab.fileEncoding = readEncoding(config, group + "/" + ENCODING_KEY);
    }

    const wxString unsavedGroup = group + "/" + UNSAVED_GROUP;
    if(config.HasGroup(unsavedGroup))
    {
        UnsavedDocumentModel unsaved;
        unsaved.encoding = readEncoding(config, unsavedGroup + "/" + ENCODING_KEY).value_or(Encoding::UTF8);
        unsaved.lineEnding = readLineEnding(config, unsavedGroup + "/" + LINE_ENDING_KEY);
        tab.unsaved = unsaved;
    }
    return tab;
}

// Every window and tab, whatever Restore Session is. A tab without an ID can't have a text file, so it's skipped.
std::vector<SessionWindowModel> readWindows(const wxConfigBase& config)
{
    std::vector<SessionWindowModel> windows;
    for(std::size_t index = 0; config.HasGroup(getWindowGroup(index)); ++index)
    {
        const wxString group = getWindowGroup(index);
        SessionWindowModel window;
        window.geometry = readGeometry(config, group + "/" + GEOMETRY_GROUP);
        window.showStatusBar = ConfigUtil::readOptionalBool(config, group + "/" + SHOW_STATUS_BAR_KEY);
        window.activeTabID = static_cast<int>(config.ReadLong(group + "/" + ACTIVE_TAB_KEY, 0));
        for(std::size_t tabIndex = 0; config.HasGroup(getTabGroup(group, tabIndex)); ++tabIndex)
        {
            SessionTabModel tab = readTab(config, getTabGroup(group, tabIndex));
            if(tab.tabID > 0)
            {
                window.tabs.push_back(std::move(tab));
            }
        }
        windows.push_back(std::move(window));
    }
    return windows;
}

std::map<int, wxString> readTextStamps(const wxConfigBase& config)
{
    std::map<int, wxString> stamps;
    for(std::size_t index = 0; config.HasGroup(getWindowGroup(index)); ++index)
    {
        const wxString group = getWindowGroup(index);
        for(std::size_t tabIndex = 0; config.HasGroup(getTabGroup(group, tabIndex)); ++tabIndex)
        {
            const wxString tabGroup = getTabGroup(group, tabIndex);
            const wxString stamp = config.Read(tabGroup + "/" + UNSAVED_GROUP + "/" + TEXT_STAMP_KEY, wxEmptyString);
            if(!stamp.empty())
            {
                stamps[static_cast<int>(config.ReadLong(tabGroup + "/" + TAB_ID_KEY, 0))] = stamp;
            }
        }
    }
    return stamps;
}

void writeTab(wxConfigBase& config, const wxString& group, const SessionTabModel& tab,
              const std::map<int, wxString>& stamps)
{
    config.Write(group + "/" + TAB_ID_KEY, tab.tabID);
    config.Write(group + "/" + PATH_KEY, tab.path);
    config.Write(group + "/" + ANCHOR_KEY, static_cast<long>(tab.anchor));
    config.Write(group + "/" + CARET_KEY, static_cast<long>(tab.caret));
    config.Write(group + "/" + FIRST_VISIBLE_LINE_KEY, static_cast<long>(tab.firstVisibleLine));
    config.Write(group + "/" + ZOOM_KEY, tab.zoom);
    EditorSettingsResourceAccess::writeOverrides(config, group, tab.overrides);
    if(tab.language)
    {
        config.Write(group + "/" + LANGUAGE_KEY, formatLanguage(*tab.language));
    }
    if(tab.stamp)
    {
        config.Write(group + "/" + FILE_STAMP_KEY, formatFileStamp(*tab.stamp));
    }
    if(tab.fileEncoding)
    {
        config.Write(group + "/" + ENCODING_KEY, formatEncoding(*tab.fileEncoding));
    }

    if(tab.unsaved)
    {
        const wxString unsavedGroup = group + "/" + UNSAVED_GROUP;
        config.Write(unsavedGroup + "/" + ENCODING_KEY, formatEncoding(tab.unsaved->encoding));
        config.Write(unsavedGroup + "/" + LINE_ENDING_KEY, formatLineEnding(tab.unsaved->lineEnding));
        const auto stamp = stamps.find(tab.tabID);
        if(stamp != stamps.end())
        {
            config.Write(unsavedGroup + "/" + TEXT_STAMP_KEY, stamp->second);
        }
    }
}

void writeWindow(wxConfigBase& config, const wxString& group, const SessionWindowModel& window,
                 const std::map<int, wxString>& stamps)
{
    for(const auto& [name, value] : window.geometry)
    {
        config.Write(group + "/" + GEOMETRY_GROUP + "/" + name, value);
    }
    ConfigUtil::writeOptionalBool(config, group + "/" + SHOW_STATUS_BAR_KEY, window.showStatusBar);
    config.Write(group + "/" + ACTIVE_TAB_KEY, window.activeTabID);
    for(std::size_t index = 0; index < window.tabs.size(); ++index)
    {
        writeTab(config, getTabGroup(group, index), window.tabs[index], stamps);
    }
}

bool saveTextFile(const wxString& textFolder, const wxString& path, std::string_view text)
{
    return FileResourceAccess::createFolder(textFolder) &&
           !FileResourceAccess::save(path, text, FileAccess::OWNER_ONLY).systemErrorCode;
}
}

//----------------------------------------------------------------------------------------------------------------------
// Loading
//----------------------------------------------------------------------------------------------------------------------

std::unique_ptr<wxFile> SessionManager::lock(const wxString& folder)
{
    if(!FileResourceAccess::createFolder(folder))
    {
        return nullptr;
    }
    return FileResourceAccess::lockFile(folder + "/session.lock");
}

SessionModel SessionManager::load(const wxConfigBase& config, RestoreSession choice)
{
    SessionModel session;
    for(SessionWindowModel& window : readWindows(config))
    {
        if(choice != RestoreSession::ALL_DOCUMENTS)
        {
            const auto isSaved = [](const SessionTabModel& tab)
            {
                return !tab.unsaved;
            };
            window.tabs.erase(std::remove_if(window.tabs.begin(), window.tabs.end(), isSaved), window.tabs.end());
        }
        if(window.tabs.empty())
        {
            continue;
        }

        const int activeTabID = window.activeTabID;
        const auto isActive = [activeTabID](const SessionTabModel& tab)
        {
            return tab.tabID == activeTabID;
        };
        if(std::none_of(window.tabs.begin(), window.tabs.end(), isActive))
        {
            window.activeTabID = window.tabs.front().tabID;
        }
        session.windows.push_back(std::move(window));
    }
    return session;
}

SessionTextLoadResult SessionManager::loadText(const wxString& textFolder, int tabID)
{
    FileLoadResult file = FileResourceAccess::load(getTextPath(textFolder, tabID), MAX_TEXT_SIZE);
    return std::visit(
        Overloaded{
            [](FileLoad::Loaded& loaded) -> SessionTextLoadResult
            { return SessionTextLoad::Loaded{ std::move(loaded.bytes) }; },
            [](const FileLoad::Missing&) -> SessionTextLoadResult { return SessionTextLoad::Missing{}; },
            [](const FileLoad::Failed& failed) -> SessionTextLoadResult
            { return SessionTextLoad::Failed{ failed.systemErrorCode }; },
            [](const FileLoad::TooLarge&) -> SessionTextLoadResult { return SessionTextLoad::TooLarge{}; },
            [](const FileLoad::NotAFile&) -> SessionTextLoadResult { return SessionTextLoad::NotAFile{}; },
        },
        file);
}

SessionTabDocuments SessionManager::loadTabDocuments(const wxString& textFolder, const SessionTabModel& tab)
{
    SessionTabDocuments documents;
    if(tab.unsaved)
    {
        documents.unsavedText = loadText(textFolder, tab.tabID);
    }
    if(!tab.path.empty())
    {
        DocumentModel file;
        file.path = tab.path;
        file.stamp = tab.stamp;
        const bool isUnchanged = tab.stamp && DocumentManager::checkDisk(file).status == DiskStatus::UNCHANGED;
        documents.file = DocumentManager::load(tab.path, isUnchanged ? tab.fileEncoding : std::nullopt);
    }
    return documents;
}

bool SessionManager::hasDocument(const SessionTabDocuments& documents)
{
    const bool isFileLoaded = documents.file && std::holds_alternative<DocumentLoad::Loaded>(*documents.file);
    const bool isTextLoaded =
        documents.unsavedText && std::holds_alternative<SessionTextLoad::Loaded>(*documents.unsavedText);
    const bool wasEmpty = !documents.file && !documents.unsavedText;
    return isFileLoaded || isTextLoaded || wasEmpty;
}

std::optional<std::chrono::steady_clock::time_point>
SessionManager::findTextDue(const WrittenSessionText& written, std::uint64_t revision, std::size_t size)
{
    if(written.revision == revision)
    {
        return std::nullopt;
    }
    if(size <= LARGE_TEXT_SIZE)
    {
        return written.time;
    }
    return written.time + std::min(std::chrono::milliseconds(size / BYTES_PER_MILLISECOND), MAX_WRITE_WAIT);
}

int SessionManager::findHighestTabID(const wxConfigBase& config, const wxString& textFolder)
{
    int highest = 0;
    for(const SessionWindowModel& window : readWindows(config))
    {
        for(const SessionTabModel& tab : window.tabs)
        {
            highest = std::max(highest, tab.tabID);
        }
    }

    for(const wxString& name : FileResourceAccess::listFiles(textFolder))
    {
        wxString stem;
        long tabID = 0;
        if(name.EndsWith(".txt", &stem) && stem.ToLong(&tabID) && tabID > highest)
        {
            highest = static_cast<int>(tabID);
        }
    }
    return highest;
}

//----------------------------------------------------------------------------------------------------------------------
// Saving
//----------------------------------------------------------------------------------------------------------------------

bool SessionManager::save(wxConfigBase& config, const wxString& textFolder, const SessionModel& session,
                          const std::map<int, std::string_view>& texts, const std::set<int>& unchangedTabIDs)
{
    const std::map<int, wxString> writtenStamps = readTextStamps(config);
    std::map<int, wxString> stamps;
    std::set<wxString> textNames;
    bool isEverythingWritten = true;

    for(const SessionWindowModel& window : session.windows)
    {
        for(const SessionTabModel& tab : window.tabs)
        {
            if(!tab.unsaved)
            {
                continue;
            }
            textNames.insert(getTextName(tab.tabID));
            const wxString path = getTextPath(textFolder, tab.tabID);
            const auto written = writtenStamps.find(tab.tabID);
            const bool isWritten = written != writtenStamps.end() && FileResourceAccess::exists(path);
            if(unchangedTabIDs.count(tab.tabID) != 0 && isWritten)
            {
                stamps[tab.tabID] = written->second;
                continue;
            }

            // A tab left without a stamp has its text written by the next save.
            const auto text = texts.find(tab.tabID);
            if(text == texts.end())
            {
                isEverythingWritten = false;
                continue;
            }

            const wxString stamp = formatTextStamp(text->second);
            const bool isCurrent = isWritten && written->second == stamp;
            if(!isCurrent && !saveTextFile(textFolder, path, text->second))
            {
                isEverythingWritten = false;
                continue;
            }
            stamps[tab.tabID] = stamp;
        }
    }

    // A window or tab that's gone would otherwise stay in the config.
    config.DeleteGroup(WINDOWS_GROUP);
    for(std::size_t index = 0; index < session.windows.size(); ++index)
    {
        writeWindow(config, getWindowGroup(index), session.windows[index], stamps);
    }
    if(!config.Flush())
    {
        return false;
    }

    // Until the config is written, the session on disk still names the tabs these files belong to.
    for(const wxString& name : FileResourceAccess::listFiles(textFolder))
    {
        if(textNames.count(name) == 0)
        {
            FileResourceAccess::deleteFile(textFolder + "/" + name);
        }
    }
    return isEverythingWritten;
}

//----------------------------------------------------------------------------------------------------------------------
