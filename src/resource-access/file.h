//----------------------------------------------------------------------------------------------------------------------
// File Resource Access
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <optional>
#include <string>
#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

struct FileLoadResult
{
    std::string bytes;

    // errno on macOS and Linux. wxSysErrorMsgStr() gives the system's message for it.
    std::optional<unsigned long> systemErrorCode;
};

struct FileSaveResult
{
    // errno on macOS and Linux. wxSysErrorMsgStr() gives the system's message for it.
    std::optional<unsigned long> systemErrorCode;
};

namespace FileResourceAccess
{
FileLoadResult load(const wxString& path);

// Writes a temporary file in the same folder, flushes it to disk and renames it over the original, so a failed save
// leaves the original as it was. Refuses a file the user may not write instead of replacing it, and writes through
// symlinks so the links stay.
FileSaveResult save(const wxString& path, const std::string& bytes);

// False for a folder.
bool exists(const wxString& path);

// True when both paths lead to one file: through symlinks, hard links, `..`, or another case on a file system that
// ignores case. A missing file only matches its own path.
bool isSameFile(const wxString& first, const wxString& second);
}

//----------------------------------------------------------------------------------------------------------------------
