//----------------------------------------------------------------------------------------------------------------------
// File Resource Access
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>
#include <wx/file.h>
#include <wx/string.h>

// Models
#include "models/document.h"

//----------------------------------------------------------------------------------------------------------------------

// What loading a file found. A system error code is errno on macOS and Linux and GetLastError() on Windows, and
// wxSysErrorMsgStr() gives the system's message for it.
namespace FileLoad
{
struct Loaded
{
    std::string bytes;
};

// Nothing is at the path, or a folder on the way to it is missing.
struct Missing
{
    unsigned long systemErrorCode = 0;
};

struct Failed
{
    unsigned long systemErrorCode = 0;
};

// The file holds more bytes than the limit it was loaded with. Nothing is read when its size says so up front.
struct TooLarge
{
};

// A device or a pipe rather than a file, which could wait for a writer or never end. Nothing is read.
struct NotAFile
{
};
}

using FileLoadResult =
    std::variant<FileLoad::Loaded, FileLoad::Missing, FileLoad::Failed, FileLoad::TooLarge, FileLoad::NotAFile>;

// Who may read a file once it's saved. On Windows the file's ACL decides either way.
enum class FileAccess
{
    // Whoever could read the original, or for a new file, whoever the umask lets.
    USUAL,

    // Only this user, whatever the original allowed, for padish's own copies of what the user typed.
    OWNER_ONLY,
};

struct FileSaveResult
{
    // errno on macOS and Linux and GetLastError() on Windows. wxSysErrorMsgStr() gives the system's message for it.
    std::optional<unsigned long> systemErrorCode;

    // The file itself was truncated and written, so a failed save can leave it incomplete.
    bool writtenInPlace = false;
};

namespace FileResourceAccess
{
// A file whose size the system reports as 0, or can't give, as in /proc, is read until it ends.
FileLoadResult load(const wxString& path, std::uint64_t maxBytes);

// Writes a temporary file in the same folder, flushes it to disk and renames it over the original, so a failed save
// leaves the original as it was. With FileAccess::USUAL, the original's extended attributes, ACL, owner, mode and
// creation date carry over, though on a Windows volume that can't replace a file, such as some network shares, only
// the ACL does. Refuses a file the user may not write instead of replacing it, and writes through symlinks so the
// links stay, refusing too when a link changes during the save.
//
// Some files are written in place instead, as they can't be replaced and keep what they are:
// - a file with other hard links, which renaming would cut from them;
// - on macOS and Linux, a file whose owner or group a new file there can't take, such as another user's file, since
//   only root could give them back;
// - a file in a folder the user can't create files in.
// A failure there can leave the file incomplete, which the result says.
FileSaveResult save(const wxString& path, std::string_view bytes, FileAccess access);

// False for a folder.
bool exists(const wxString& path);

// True when both paths lead to one file: through symlinks, hard links, `..`, or another case on a file system that
// ignores case. A missing file only matches its own path.
bool isSameFile(const wxString& first, const wxString& second);

// The stamp of the file at the end of any symlinks. Empty when the system can't find the file or read its details.
std::optional<FileStamp> getStamp(const wxString& path);

// Creates the folders above it too, each for this user alone on macOS and Linux. True when the folder exists
// afterwards.
bool createFolder(const wxString& path);

// The names of the files in the folder, without its subfolders. Empty when the folder doesn't exist.
std::vector<wxString> listFiles(const wxString& folder);

bool deleteFile(const wxString& path);

// Opens the file, creating it for this user alone if needed, and takes an exclusive lock on it, which lasts until the
// file is closed or the process ends, however it ends. Null when another open file holds the lock, or the file can't
// be opened.
std::unique_ptr<wxFile> lockFile(const wxString& path);

// Opens the file, creating it for this user alone if needed, and takes a shared lock on it, which any number of open
// files can hold at once and which lasts as lockFile()'s does. Null when the file can't be opened.
std::unique_ptr<wxFile> shareFile(const wxString& path);

// Whether another open file holds a lock on the file this one shares. The check holds an exclusive lock on the file at
// checkPath, creating it if needed, so two copies checking at once each see the other. True when that lock is held
// elsewhere, or when this file's own lock can't be taken again afterwards, since either can hide another copy.
bool hasOtherLocks(const wxFile& file, const wxString& checkPath);
}

//----------------------------------------------------------------------------------------------------------------------
