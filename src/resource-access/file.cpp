//----------------------------------------------------------------------------------------------------------------------
// File Resource Access
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <wx/dir.h>
#include <wx/file.h>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/log.h>

#ifdef _WIN32
#include <io.h>
#include <wx/msw/wrapwin.h>
#else
#include <sys/file.h>
#include <sys/stat.h>
#endif

// Resource Access
#include "resource-access/file.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// macOS refuses a single read or write of more than INT_MAX bytes.
constexpr std::size_t MAX_TRANSFER_SIZE = INT_MAX;

// Linux's limit on symlinks in one path; macOS stops at 32. checkWritable() has already failed on a longer chain.
constexpr int MAX_SYMLINK_DEPTH = 40;

// Opening for reading and writing, without creating or truncating, asks the system whether this user may write the
// file. Returns the system's error for a read-only file, a read-only volume or a symlink loop, and nothing when the
// file is writable or doesn't exist yet. Comparing with ENOENT is POSIX; Windows reports a missing file differently.
std::optional<unsigned long> checkWritable(const wxString& path)
{
    wxFile file;
    if(file.Open(path, wxFile::read_write))
    {
        return std::nullopt;
    }

    const unsigned long error = wxSysErrorCode();
    if(error == ENOENT)
    {
        return std::nullopt;
    }
    return error;
}

// wxTempFile renames its temporary file over the path it's given, which would replace a symlink with a plain file.
// Following the chain to its end writes the target and leaves the links as they are. ResolveLink() only decodes a
// non-ASCII target correctly once the C library's character locale is UTF-8, which PadishApp::OnInit() sets.
wxString resolveSymlinks(const wxString& path)
{
    wxFileName name(path);
    for(int depth = 0; depth < MAX_SYMLINK_DEPTH && name.Exists(wxFILE_EXISTS_SYMLINK); ++depth)
    {
        name = name.ResolveLink();
    }
    return name.GetFullPath();
}

// Every path to a file, through links or not, leads to the same volume and the same number on it.
struct FileIdentity
{
    std::uint64_t volume = 0;
    std::uint64_t index = 0;
};

#ifdef _WIN32
// Windows' stat() always reports 0 for st_ino, so the number comes from the file's handle. Backup semantics let
// CreateFileW open a folder as well. ReFS would need GetFileInformationByHandleEx's 128-bit ID, which XP doesn't have.
std::optional<FileIdentity> readFileIdentity(const wxString& path)
{
    const HANDLE handle =
        CreateFileW(path.wc_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if(handle == INVALID_HANDLE_VALUE)
    {
        return std::nullopt;
    }
    BY_HANDLE_FILE_INFORMATION info{};
    const bool isRead = GetFileInformationByHandle(handle, &info) != 0;
    CloseHandle(handle);
    if(!isRead)
    {
        return std::nullopt;
    }
    return FileIdentity{ info.dwVolumeSerialNumber,
                         (static_cast<std::uint64_t>(info.nFileIndexHigh) << 32U) | info.nFileIndexLow };
}
#else
std::optional<FileIdentity> readFileIdentity(const wxString& path)
{
    // `struct` is needed because stat is also a function.
    struct stat info{};
    if(stat(path.fn_str(), &info) != 0)
    {
        return std::nullopt;
    }
    return FileIdentity{ static_cast<std::uint64_t>(info.st_dev), static_cast<std::uint64_t>(info.st_ino) };
}
#endif
}

//----------------------------------------------------------------------------------------------------------------------

FileLoadResult FileResourceAccess::load(const wxString& path)
{
    // wxWidgets reports file errors to its log, which a GUI app shows in a dialog of its own.
    const wxLogNull noLog;

    wxFile file;
    if(!file.Open(path, wxFile::read))
    {
        return { {}, wxSysErrorCode() };
    }

    const wxFileOffset length = file.Length();
    if(length == wxInvalidOffset)
    {
        return { {}, wxSysErrorCode() };
    }

    // A read can return fewer bytes than asked for, so each one continues where the last stopped. A file that shrinks
    // while being read ends early instead.
    std::string bytes(static_cast<std::size_t>(length), '\0');
    std::size_t total = 0;
    while(total < bytes.size())
    {
        const std::size_t request = std::min(bytes.size() - total, MAX_TRANSFER_SIZE);
        const ssize_t count = file.Read(&bytes[total], request);
        if(count == wxInvalidOffset)
        {
            return { {}, wxSysErrorCode() };
        }
        if(count == 0)
        {
            break;
        }
        total += static_cast<std::size_t>(count);
    }
    bytes.resize(total);

    return { std::move(bytes), std::nullopt };
}

FileSaveResult FileResourceAccess::save(const wxString& path, std::string_view bytes)
{
    // Declared first so it outlives the wxTempFile, whose destructor can log too.
    const wxLogNull noLog;

    const std::optional<unsigned long> writeError = checkWritable(path);
    if(writeError)
    {
        return { writeError };
    }

    wxTempFile file;
    if(!file.Open(resolveSymlinks(path)))
    {
        return { wxSysErrorCode() };
    }

    std::size_t total = 0;
    while(total < bytes.size())
    {
        const std::size_t count = std::min(bytes.size() - total, MAX_TRANSFER_SIZE);
        if(!file.Write(&bytes[total], count))
        {
            return { wxSysErrorCode() };
        }
        total += count;
    }

    if(!file.Commit())
    {
        const unsigned long error = wxSysErrorCode();

        // Commit() closes the temporary file, so its destructor no longer deletes it when the flush or rename fails.
        file.Discard();
        return { error };
    }

    return {};
}

bool FileResourceAccess::exists(const wxString& path)
{
    return wxFileName::FileExists(path);
}

bool FileResourceAccess::isSameFile(const wxString& first, const wxString& second)
{
    // wxFileName::SameAs() would also replace $NAME in the paths with environment variables.
    wxFileName firstName(first);
    wxFileName secondName(second);
    firstName.MakeAbsolute();
    secondName.MakeAbsolute();
    if(firstName.GetFullPath() == secondName.GetFullPath())
    {
        return true;
    }

    const std::optional<FileIdentity> firstIdentity = readFileIdentity(first);
    const std::optional<FileIdentity> secondIdentity = readFileIdentity(second);
    return firstIdentity && secondIdentity && firstIdentity->volume == secondIdentity->volume &&
           firstIdentity->index == secondIdentity->index;
}

bool FileResourceAccess::createFolder(const wxString& path)
{
    const wxLogNull noLog;
    return wxFileName::Mkdir(path, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
}

std::vector<wxString> FileResourceAccess::listFiles(const wxString& folder)
{
    const wxLogNull noLog;

    std::vector<wxString> names;
    if(!wxDir::Exists(folder))
    {
        return names;
    }
    const wxDir dir(folder);
    wxString name;
    for(bool found = dir.GetFirst(&name, wxEmptyString, wxDIR_FILES | wxDIR_HIDDEN); found; found = dir.GetNext(&name))
    {
        names.push_back(name);
    }
    return names;
}

bool FileResourceAccess::deleteFile(const wxString& path)
{
    const wxLogNull noLog;
    return wxRemoveFile(path);
}

// A lock on the open file rather than wxSingleInstanceChecker, which on macOS and Linux treats a lock file left by a
// crash as held whenever its process ID belongs to a running process. After a restart that can be any program. The
// system releases flock() and LockFileEx() locks when their process ends, so a crash leaves nothing behind.
std::unique_ptr<wxFile> FileResourceAccess::lockFile(const wxString& path)
{
    const wxLogNull noLog;

    auto file = std::make_unique<wxFile>();
    if(!file->Open(path, wxFile::write_append))
    {
        return nullptr;
    }
#ifdef _WIN32
    // Locks the first byte, which LockFileEx() allows past the end of the empty file.
    auto* const handle = reinterpret_cast<HANDLE>(_get_osfhandle(file->fd()));
    OVERLAPPED start{};
    if(LockFileEx(handle, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &start) == 0)
    {
        return nullptr;
    }
#else
    if(flock(file->fd(), LOCK_EX | LOCK_NB) != 0)
    {
        return nullptr;
    }
#endif
    return file;
}

//----------------------------------------------------------------------------------------------------------------------
