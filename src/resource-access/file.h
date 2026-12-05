//----------------------------------------------------------------------------------------------------------------------
// File Resource Access
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <wx/file.h>
#include <wx/string.h>

// Models
#include "models/document.h"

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
FileSaveResult save(const wxString& path, std::string_view bytes);

// False for a folder.
bool exists(const wxString& path);

// True when both paths lead to one file: through symlinks, hard links, `..`, or another case on a file system that
// ignores case. A missing file only matches its own path.
bool isSameFile(const wxString& first, const wxString& second);

// The stamp of the file at the end of any symlinks. Empty when the system can't find the file or read its details.
std::optional<FileStamp> getStamp(const wxString& path);

// Creates the folders above it too. True when the folder exists afterwards.
bool createFolder(const wxString& path);

// The names of the files in the folder, without its subfolders. Empty when the folder doesn't exist.
std::vector<wxString> listFiles(const wxString& folder);

bool deleteFile(const wxString& path);

// Opens the file, creating it if needed, and takes an exclusive lock on it, which lasts until the file is closed or
// the process ends, however it ends. Null when another open file holds the lock, or the file can't be opened.
std::unique_ptr<wxFile> lockFile(const wxString& path);

// Opens the file, creating it if needed, and takes a shared lock on it, which any number of open files can hold at once
// and which lasts as lockFile()'s does. Null when the file can't be opened.
std::unique_ptr<wxFile> shareFile(const wxString& path);

// Whether another open file holds a lock on the file this one shares.
bool hasOtherLocks(const wxFile& file);
}

//----------------------------------------------------------------------------------------------------------------------
