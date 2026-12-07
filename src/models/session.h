//----------------------------------------------------------------------------------------------------------------------
// Session
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <vector>
#include <wx/string.h>

// Models
#include "models/document.h"
#include "models/editorSettings.h"
#include "models/language.h"

//----------------------------------------------------------------------------------------------------------------------

// A document with changes that aren't saved to its file. Its text is kept in a file of its own, named by the tab's ID.
struct UnsavedDocumentModel
{
    Encoding encoding = Encoding::UTF8;
    LineEnding lineEnding = LineEnding::NONE;
};

struct SessionTabModel
{
    // Names the tab's text file, so it's unique among the session's tabs.
    int tabID = 0;

    // Empty for a document that hasn't been saved yet.
    wxString path;

    // Byte offsets into the text.
    std::size_t anchor = 0;
    std::size_t caret = 0;

    // A line of the document, not of the screen, so it stays right when the window's width wraps lines differently.
    std::size_t firstVisibleLine = 0;

    int zoom = 0;
    EditorOverridesModel overrides;

    // Chosen from View > Language. Empty when the tab uses the language detected from its file.
    std::optional<Language> language;
    std::optional<UnsavedDocumentModel> unsaved;

    // The file as the tab last saw it. A tab with unsaved changes takes it back, so a change made while padish was
    // closed shows up at the first check.
    std::optional<FileStamp> stamp;

    // The encoding the tab last read or wrote its file in, as DocumentModel's. While the file keeps its stamp it's read
    // in this again, so a file reopened in another encoding stays that way. Empty for an Untitled tab.
    std::optional<Encoding> fileEncoding;
};

struct SessionWindowModel
{
    // wxTopLevelWindow's saved geometry, whose field names differ between platforms.
    std::map<wxString, int> geometry;

    // Empty when the window follows the settings.
    std::optional<bool> showStatusBar;

    std::vector<SessionTabModel> tabs;
    int activeTabID = 0;
};

// The windows from back to front.
struct SessionModel
{
    std::vector<SessionWindowModel> windows;
};

//----------------------------------------------------------------------------------------------------------------------
