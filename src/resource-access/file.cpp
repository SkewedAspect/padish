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

// What the system reports about the file at the end of any symlinks. Every path to one file, through links or not,
// leads to the same volume and the same index on it.
struct FileDetails
{
    std::uint64_t volume = 0;
    std::uint64_t index = 0;
    std::int64_t modified = 0;
    std::uint64_t size = 0;
};

#ifdef _WIN32
// Joins the two halves Windows reports a 64-bit number in.
std::uint64_t joinHalves(DWORD high, DWORD low)
{
    return (static_cast<std::uint64_t>(high) << 32U) | low;
}

// Windows' stat() always reports 0 for st_ino, so the details come from the file's handle. Backup semantics let
// CreateFileW open a folder as well. ReFS would need GetFileInformationByHandleEx's 128-bit ID, which XP doesn't have.
std::optional<FileDetails> readFileDetails(const wxString& path)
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
    return FileDetails{
        info.dwVolumeSerialNumber,
        joinHalves(info.nFileIndexHigh, info.nFileIndexLow),
        static_cast<std::int64_t>(joinHalves(info.ftLastWriteTime.dwHighDateTime, info.ftLastWriteTime.dwLowDateTime)),
        joinHalves(info.nFileSizeHigh, info.nFileSizeLow),
    };
}
#else
std::optional<FileDetails> readFileDetails(const wxString& path)
{
    // `struct` is needed because stat is also a function.
    struct stat info{};
    if(stat(path.fn_str(), &info) != 0)
    {
        return std::nullopt;
    }
#ifdef __APPLE__
    const timespec& modified = info.st_mtimespec;
#else
    const timespec& modified = info.st_mtim;
#endif
    constexpr std::int64_t nanosecondsPerSecond = 1000000000;
    return FileDetails{
        static_cast<std::uint64_t>(info.st_dev),
        static_cast<std::uint64_t>(info.st_ino),
        (static_cast<std::int64_t>(modified.tv_sec) * nanosecondsPerSecond) +
            static_cast<std::int64_t>(modified.tv_nsec),
        static_cast<std::uint64_t>(info.st_size),
    };
}
#endif

// Each lock covers the file's first byte, which LockFileEx() allows past the end of the empty file. The system releases
// flock() and LockFileEx() locks when their process ends, so a crash leaves nothing behind.
#ifdef _WIN32
// The C runtime keeps the Windows handle behind each file descriptor as an integer.
HANDLE getHandle(const wxFile& file)
{
    return reinterpret_cast<HANDLE>(_get_osfhandle(file.fd()));
}

bool takeExclusiveLock(const wxFile& file)
{
    OVERLAPPED start{};
    return LockFileEx(getHandle(file), LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &start) != 0;
}

// Waits while another file holds an exclusive lock, which hasOtherLocks() takes only for a moment.
bool takeSharedLock(const wxFile& file)
{
    OVERLAPPED start{};
    return LockFileEx(getHandle(file), 0, 0, 1, 0, &start) != 0;
}

void releaseLock(const wxFile& file)
{
    OVERLAPPED start{};
    UnlockFileEx(getHandle(file), 0, 1, 0, &start);
}
#else
bool takeExclusiveLock(const wxFile& file)
{
    return flock(file.fd(), LOCK_EX | LOCK_NB) == 0;
}

// Waits while another file holds an exclusive lock, which hasOtherLocks() takes only for a moment.
bool takeSharedLock(const wxFile& file)
{
    return flock(file.fd(), LOCK_SH) == 0;
}

void releaseLock(const wxFile& file)
{
    flock(file.fd(), LOCK_UN);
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

    const std::optional<FileDetails> firstDetails = readFileDetails(first);
    const std::optional<FileDetails> secondDetails = readFileDetails(second);
    return firstDetails && secondDetails && firstDetails->volume == secondDetails->volume &&
           firstDetails->index == secondDetails->index;
}

std::optional<FileStamp> FileResourceAccess::getStamp(const wxString& path)
{
    const std::optional<FileDetails> details = readFileDetails(path);
    if(!details)
    {
        return std::nullopt;
    }
    return FileStamp{ details->modified, details->size, details->index };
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
// crash as held whenever its process ID belongs to a running process. After a restart that can be any program.
std::unique_ptr<wxFile> FileResourceAccess::lockFile(const wxString& path)
{
    const wxLogNull noLog;

    auto file = std::make_unique<wxFile>();
    if(!file->Open(path, wxFile::write_append) || !takeExclusiveLock(*file))
    {
        return nullptr;
    }
    return file;
}

std::unique_ptr<wxFile> FileResourceAccess::shareFile(const wxString& path)
{
    const wxLogNull noLog;

    auto file = std::make_unique<wxFile>();
    if(!file->Open(path, wxFile::write_append) || !takeSharedLock(*file))
    {
        return nullptr;
    }
    return file;
}

// Neither system turns a shared lock into an exclusive one without letting go of it first, so this file's lock is
// briefly released, and then taken again as shared whatever the answer.
bool FileResourceAccess::hasOtherLocks(const wxFile& file)
{
    releaseLock(file);
    const bool isAlone = takeExclusiveLock(file);
    if(isAlone)
    {
        releaseLock(file);
    }
    takeSharedLock(file);
    return !isAlone;
}

//----------------------------------------------------------------------------------------------------------------------
