//----------------------------------------------------------------------------------------------------------------------
// Session Manager
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <wx/confbase.h>
#include <wx/file.h>
#include <wx/string.h>

// Models
#include "models/session.h"
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

// At most one of the failure fields is set.
struct SessionTextLoadResult
{
    std::string text;

    // The tab has no text file: its text was never written, or the file was deleted.
    bool missing = false;

    // errno on macOS and Linux when the file is there but couldn't be read.
    std::optional<unsigned long> systemErrorCode;

    // The file holds more than a tab can, which a file written by padish never does.
    bool tooLarge = false;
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

// Writes each unsaved tab's text from texts, by tab ID, when it differs from what the tab's file holds. A tab in
// unchangedTabIDs keeps the file the last save wrote for it, without its text being read or hashed. Then writes the
// session to the config, and only once that's written, deletes the files in the text folder it doesn't name. Returns
// false when any part couldn't be written. A text that wasn't written is written by the next save.
bool save(wxConfigBase& config, const wxString& textFolder, const SessionModel& session,
          const std::map<int, std::string_view>& texts, const std::set<int>& unchangedTabIDs);

// The highest tab ID the session or the text folder uses, or 0. A new tab takes an ID above it, so it can't write
// over another tab's text.
int findHighestTabID(const wxConfigBase& config, const wxString& textFolder);
}

//----------------------------------------------------------------------------------------------------------------------
