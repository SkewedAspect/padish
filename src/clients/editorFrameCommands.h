//----------------------------------------------------------------------------------------------------------------------
// Editor Frame Commands
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/defs.h>

//----------------------------------------------------------------------------------------------------------------------

// EditorFrame's commands without a wxWidgets stock ID: its menus' and its update notice's buttons. A control's update
// event goes up to the window's handlers for its ID, so they're one list and never share an ID.
enum EditorFrameCommand
{
    FIND_NEXT = wxID_HIGHEST + 1,
    FIND_PREVIOUS,
    GO_TO_LINE,
    WORD_WRAP,
    LINE_NUMBERS,
    STATUS_BAR,
    NEW_TAB,
    CLOSE_WINDOW,
    RELOAD_FROM_DISK,
    NEXT_TAB,
    PREVIOUS_TAB,
    CLEAR_RECENT_FILES,
    LINE_ENDING_LF,
    LINE_ENDING_CRLF,
    LINE_ENDING_CR,
    ENCODING_UTF8,
    ENCODING_UTF8_BOM,
    ENCODING_UTF16LE,
    ENCODING_UTF16BE,
    ENCODING_WINDOWS_1252,
    REOPEN_UTF8,
    REOPEN_UTF16LE,
    REOPEN_UTF16BE,
    REOPEN_WINDOWS_1252,
    INDENT_USING_SPACES,
    USE_DEFAULT_SETTINGS,
    AUTOMATIC_LANGUAGE,
    PROJECT_PAGE,
    REPORT_BUG,
    CHECK_FOR_UPDATES,
    RESTART_TO_UPDATE,
    HIDE_UPDATE_BAR,

    // Open Recent's files, Format > Tab Width's widths and View > Language's languages take the IDs from here up, so
    // this stays the last.
    RECENT_FILE,
};

//----------------------------------------------------------------------------------------------------------------------
