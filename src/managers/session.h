//----------------------------------------------------------------------------------------------------------------------
// Session Manager
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <wx/confbase.h>
#include <wx/file.h>
#include <wx/string.h>

// Managers
#include "managers/document.h"

// Models
#include "models/session.h"
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

// What loading a tab's unsaved text found.
namespace SessionTextLoad
{
struct Loaded
{
    std::string text;
};

// The tab has no text file: its text was never written, or the file was deleted.
struct Missing
{
};

// The file is there but couldn't be read. The code is errno on macOS and Linux and GetLastError() on Windows, and
// wxSysErrorMsgStr() gives the system's message for it.
struct Failed
{
    unsigned long systemErrorCode = 0;
};

// The file holds more than a tab can, which a file written by padish never does.
struct TooLarge
{
};

// A device or a pipe stands where the file should be, which padish never puts there.
struct NotAFile
{
};
}

using SessionTextLoadResult = std::variant<SessionTextLoad::Loaded, SessionTextLoad::Missing, SessionTextLoad::Failed,
                                           SessionTextLoad::TooLarge, SessionTextLoad::NotAFile>;

// What a tab from the session opens with.
struct SessionTabDocuments
{
    // Empty for an Untitled tab.
    std::optional<DocumentLoadResult> file;

    // Empty for a tab without unsaved changes.
    std::optional<SessionTextLoadResult> unsavedText;
};

// What a save wrote for an unsaved tab: the revision of the tab's text, and when.
struct WrittenSessionText
{
    std::uint64_t revision = 0;
    std::chrono::steady_clock::time_point time;
};

// The session's windows and tabs are kept in the config, and the text of each tab with unsaved changes in a file of
// its own in the text folder.
namespace SessionManager
{
// Takes the session for this process, creating its folder if needed. The session is this process's while the returned
// file is open. Null when another padish has it.
std::unique_ptr<wxFile> lock(const wxString& folder);

// The windows and tabs to open at launch. With any choice but All Documents, only the tabs with unsaved changes come
// back, and a window left with none is dropped. A window whose active tab was dropped shows its first tab.
SessionModel load(const wxConfigBase& config, RestoreSession choice);

SessionTextLoadResult loadText(const wxString& textFolder, int tabID);

// The tab's file and its unsaved text. A file that hasn't changed since the session last saw it is read in the
// encoding the tab read it in, which may be one chosen for it. A changed one is detected again.
SessionTabDocuments loadTabDocuments(const wxString& textFolder, const SessionTabModel& tab);

// False when a tab from the session has nothing left to show: its file couldn't be loaded and it has no unsaved text,
// or it's an Untitled tab whose unsaved text is gone. An Untitled tab without unsaved changes was empty, and comes
// back empty.
bool hasDocument(const SessionTabDocuments& documents);

// When an unsaved tab's text is next due to be written, given what the last save wrote for it. Empty when the text
// hasn't changed since. Typing stalls while a large text is hashed and written, so one of more than 32 MB waits after
// its last write, about a second per megabyte and at most five minutes.
std::optional<std::chrono::steady_clock::time_point> findTextDue(const WrittenSessionText& written,
                                                                 std::uint64_t revision, std::size_t size);

// Writes each unsaved tab's text from texts, by tab ID, when it differs from what the tab's file holds. A tab in
// unchangedTabIDs keeps the file the last save wrote for it, without its text being read or hashed. Then writes the
// session to the config, and only once that's written, deletes the files in the text folder it doesn't name. Returns
// false when any part couldn't be written. A text that wasn't written is written by the next save.
//
// Two checks keep a text from being written again, and each skips work the other can't. The caller's revisions,
// through unchangedTabIDs and findTextDue(), skip reading and hashing a text that hasn't changed, and hold large ones
// back. The stamp written beside each text skips the write when a changed revision holds the same text, as after a
// restore, a restyle or an undo back to it.
bool save(wxConfigBase& config, const wxString& textFolder, const SessionModel& session,
          const std::map<int, std::string_view>& texts, const std::set<int>& unchangedTabIDs);

// The highest tab ID the session or the text folder uses, or 0. A new tab takes an ID above it, so it can't write
// over another tab's text.
int findHighestTabID(const wxConfigBase& config, const wxString& textFolder);
}

//----------------------------------------------------------------------------------------------------------------------
