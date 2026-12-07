//----------------------------------------------------------------------------------------------------------------------
// File Resource Access
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <wx/dir.h>
#include <wx/file.h>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/log.h>

#ifdef _WIN32
#include <io.h>
#include <wx/msw/wrapwin.h>

// After windows.h, which it needs.
#include <aclapi.h>
#else
#include <cstdio>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __APPLE__
#include <copyfile.h>
#include <sys/acl.h>
#include <sys/attr.h>
#else
#include <sys/xattr.h>
#endif
#endif

// Resource Access
#include "resource-access/file.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// macOS refuses a single read or write of more than INT_MAX bytes.
constexpr std::size_t MAX_TRANSFER_SIZE = INT_MAX;

// How much each read asks for when the system doesn't know a file's size.
constexpr std::size_t CHUNK_SIZE = 65536;

// Linux's limit on symlinks in one path; macOS stops at 32. checkWritable() has already failed on a longer chain.
constexpr int MAX_SYMLINK_DEPTH = 40;

// What padish creates for itself is this user's alone, whatever the umask: its folders hold copies of what the user
// typed. These are POSIX modes, of which Windows takes only whether a file can be written.
constexpr int PRIVATE_FOLDER_PERMISSIONS = 0700;
constexpr int PRIVATE_FILE_PERMISSIONS = 0600;

// The error a save gives when a symlink on its path changed after the save checked it.
#ifdef _WIN32
constexpr unsigned long PATH_CHANGED_ERROR = ERROR_RETRY;
#else
constexpr unsigned long PATH_CHANGED_ERROR = EAGAIN;
#endif

// The error the system gives for a path that leads nowhere: the file isn't there, or a folder on the way to it isn't.
bool isMissingError(unsigned long error)
{
#ifdef _WIN32
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
#else
    return error == ENOENT;
#endif
}

// Opening for reading and writing, without creating or truncating, asks the system whether this user may write the
// file. Returns the system's error for a read-only file, a read-only volume or a symlink loop, and nothing when the
// file is writable or doesn't exist yet.
std::optional<unsigned long> checkWritable(const wxString& path)
{
    wxFile file;
    if(file.Open(path, wxFile::read_write))
    {
        return std::nullopt;
    }

    const unsigned long error = wxSysErrorCode();
    if(isMissingError(error))
    {
        return std::nullopt;
    }
    return error;
}

// Saving renames a temporary file over the path it's given, which would replace a symlink with a plain file. Following
// the chain to its end writes the target and leaves the links as they are. ResolveLink() only decodes a non-ASCII
// target correctly once the C library's character locale is UTF-8, which PadishApp::OnInit() sets.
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

    // How many names the file has: more than one when it has hard links.
    std::uint64_t links = 0;
};

#ifdef _WIN32
// Windows reports a file's size and index as two 32-bit halves.
std::uint64_t joinHalves(DWORD high, DWORD low)
{
    return (static_cast<std::uint64_t>(high) << 32U) | low;
}

// The C runtime keeps the Windows handle behind each file descriptor as an integer.
HANDLE getHandle(const wxFile& file)
{
    return reinterpret_cast<HANDLE>(_get_osfhandle(file.fd()));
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
        info.nNumberOfLinks,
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
        static_cast<std::uint64_t>(info.st_nlink),
    };
}
#endif

// Whether both paths lead to one file, or both to nothing.
bool leadToSameFile(const wxString& first, const wxString& second)
{
    const std::optional<FileDetails> firstDetails = readFileDetails(first);
    const std::optional<FileDetails> secondDetails = readFileDetails(second);
    if(!firstDetails || !secondDetails)
    {
        return !firstDetails && !secondDetails;
    }
    return firstDetails->volume == secondDetails->volume && firstDetails->index == secondDetails->index;
}

//----------------------------------------------------------------------------------------------------------------------
// Loading
//----------------------------------------------------------------------------------------------------------------------

// A read can return fewer bytes than asked for, so each one continues where the last stopped. A file that shrinks
// while being read ends early instead.
FileLoadResult readKnownSize(wxFile& file, std::size_t size)
{
    std::string bytes(size, '\0');
    std::size_t total = 0;
    while(total < bytes.size())
    {
        const std::size_t request = std::min(bytes.size() - total, MAX_TRANSFER_SIZE);
        const ssize_t count = file.Read(&bytes[total], request);
        if(count == wxInvalidOffset)
        {
            return FileLoad::Failed{ wxSysErrorCode() };
        }
        if(count == 0)
        {
            break;
        }
        total += static_cast<std::size_t>(count);
    }
    bytes.resize(total);
    return FileLoad::Loaded{ std::move(bytes) };
}

// Files in /proc report a size of 0, or none at all, so they're read until a read returns nothing.
FileLoadResult readToEnd(wxFile& file, std::uint64_t maxBytes)
{
    std::string bytes;
    while(true)
    {
        const std::size_t start = bytes.size();
        bytes.resize(start + CHUNK_SIZE);
        const ssize_t count = file.Read(&bytes[start], CHUNK_SIZE);
        if(count == wxInvalidOffset)
        {
            return FileLoad::Failed{ wxSysErrorCode() };
        }
        bytes.resize(start + static_cast<std::size_t>(count));
        if(count == 0)
        {
            return FileLoad::Loaded{ std::move(bytes) };
        }
        if(bytes.size() > maxBytes)
        {
            return FileLoad::TooLarge{};
        }
    }
}

// Opening a FIFO for reading waits until something opens it for writing, so on macOS and Linux nothing waits.
// O_NONBLOCK makes no difference to reading a regular file, which is all that's read from what this opens. O_NOCTTY
// keeps a terminal from becoming padish's controlling terminal, which Linux would otherwise allow.
bool openForReading(wxFile& file, const wxString& path)
{
#ifdef _WIN32
    return file.Open(path, wxFile::read);
#else
    const int descriptor = open(path.fn_str(), O_RDONLY | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);
    if(descriptor == -1)
    {
        return false;
    }
    file.Attach(descriptor);
    return true;
#endif
}

// Only a regular file is read: a device or a pipe could wait for a writer, or never end, as /dev/zero never does. A
// folder fails as reading it would. Nothing comes back for a regular file.
std::optional<FileLoadResult> refuseIfNotAFile(const wxFile& file)
{
#ifdef _WIN32
    // Windows won't open a folder as a file.
    if(GetFileType(getHandle(file)) != FILE_TYPE_DISK)
    {
        return FileLoad::NotAFile{};
    }
#else
    // `struct` is needed because stat is also a function.
    struct stat info{};
    if(fstat(file.fd(), &info) != 0)
    {
        return FileLoad::Failed{ wxSysErrorCode() };
    }
    if(S_ISDIR(info.st_mode))
    {
        return FileLoad::Failed{ EISDIR };
    }
    if(!S_ISREG(info.st_mode))
    {
        return FileLoad::NotAFile{};
    }
#endif
    return std::nullopt;
}

//----------------------------------------------------------------------------------------------------------------------
// Saving
//----------------------------------------------------------------------------------------------------------------------

// The error a folder gives when this user may not create a file in it.
bool isPermissionError(unsigned long error)
{
#ifdef _WIN32
    return error == ERROR_ACCESS_DENIED;
#else
    return error == EACCES || error == EPERM;
#endif
}

// A write can take fewer bytes than it was given, so each one continues where the last stopped. Then the file is
// flushed to the disk, which wx 3.2's wxFile doesn't do.
std::optional<unsigned long> writeAll(wxFile& file, std::string_view bytes)
{
    std::size_t total = 0;
    while(total < bytes.size())
    {
        const std::size_t count = file.Write(&bytes[total], std::min(bytes.size() - total, MAX_TRANSFER_SIZE));
        if(count == 0)
        {
            return wxSysErrorCode();
        }
        total += count;
    }

#ifdef _WIN32
    const bool isFlushed = FlushFileBuffers(getHandle(file)) != 0;
#else
    const bool isFlushed = fsync(file.fd()) == 0;
#endif
    if(!isFlushed)
    {
        return wxSysErrorCode();
    }
    return std::nullopt;
}

// Truncates the file and writes it. Opening is the last step that can fail with the file still as it was.
FileSaveResult writeInPlace(const wxString& path, std::string_view bytes)
{
    wxFile file;
    if(!file.Open(path, wxFile::write))
    {
        return { wxSysErrorCode(), false };
    }
    return { writeAll(file, bytes), true };
}

#ifdef _WIN32
// Gives the copy the original's own ACL entries, and whether it inherits its folder's, as a file renamed into the
// folder would otherwise take the folder's alone. Both files are in one folder, so the inherited entries match. Best
// effort, as the rest of the metadata is: a file saved without its ACL beats a save that fails.
void copyACL(const wxString& original, const wxString& copy)
{
    PACL acl = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    if(GetNamedSecurityInfoW(original.wc_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &acl,
                             nullptr, &descriptor) != ERROR_SUCCESS)
    {
        return;
    }
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    const bool isProtected =
        GetSecurityDescriptorControl(descriptor, &control, &revision) != 0 && (control & SE_DACL_PROTECTED) != 0;
    const auto inheritance = static_cast<SECURITY_INFORMATION>(isProtected ? PROTECTED_DACL_SECURITY_INFORMATION
                                                                           : UNPROTECTED_DACL_SECURITY_INFORMATION);

    // SetNamedSecurityInfoW() takes the path as writable, though it doesn't write it.
    std::wstring copyPath = copy.ToStdWstring();
    SetNamedSecurityInfoW(copyPath.data(), SE_FILE_OBJECT,
                          static_cast<SECURITY_INFORMATION>(DACL_SECURITY_INFORMATION) | inheritance, nullptr, nullptr,
                          acl, nullptr);
    LocalFree(descriptor);
}

// ReplaceFileW() gives the new file the original's ACL, attributes, creation date and alternate streams. A new file
// gets a plain rename. So does a file ReplaceFileW() can't replace, as on some network shares, which keeps the save
// atomic; copyACL() gives it the original's ACL first when the original is still there.
std::optional<unsigned long> replaceFile(const wxString& target, const wxString& replacement, bool exists)
{
    if(exists)
    {
        if(ReplaceFileW(target.wc_str(), replacement.wc_str(), nullptr, REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr,
                        nullptr) != 0)
        {
            return std::nullopt;
        }
        if(FileResourceAccess::exists(target))
        {
            copyACL(target, replacement);
        }
    }
    if(MoveFileExW(replacement.wc_str(), target.wc_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0)
    {
        return std::nullopt;
    }
    return wxSysErrorCode();
}
#else
std::optional<unsigned long> replaceFile(const wxString& target, const wxString& replacement,
                                         [[maybe_unused]] bool exists)
{
    if(std::rename(replacement.fn_str(), target.fn_str()) != 0)
    {
        return wxSysErrorCode();
    }
    return std::nullopt;
}

#ifdef __APPLE__
// macOS keeps a file's creation date apart from its other times, and only setattrlist() changes it.
void copyCreationDate(const wxString& from, const wxString& to)
{
    attrlist request{};
    request.bitmapcount = ATTR_BIT_MAP_COUNT;
    request.commonattr = ATTR_CMN_CRTIME;

    // getattrlist() fills a buffer laid out exactly so: the length it wrote, then the date.
    struct CreationDate
    {
        std::uint32_t length;
        timespec created;
    } __attribute__((aligned(4), packed));
    CreationDate date{};
    if(getattrlist(from.fn_str(), &request, &date, sizeof(date), 0) != 0)
    {
        return;
    }
    timespec created = date.created;
    setattrlist(to.fn_str(), &request, &created, sizeof(created), 0);
}

// The ACL copied from the original can deny deleting the temporary file as well as the original, as a file guarded
// against deletion has. A save that then fails takes it off, so the temporary file can go.
void removeACL(const wxString& path)
{
    acl_t empty = acl_init(0);
    acl_set_file(path.fn_str(), ACL_TYPE_EXTENDED, empty);
    acl_free(empty);
}
#else
// Linux keeps POSIX ACLs as extended attributes, so copying those copies the ACL too. An attribute this user may not
// set, such as a security.* one, is left behind.
void copyExtendedAttributes(const wxString& from, const wxFile& to)
{
    const std::string path(from.fn_str());
    const ssize_t listSize = listxattr(path.c_str(), nullptr, 0);
    if(listSize <= 0)
    {
        return;
    }
    std::string names(static_cast<std::size_t>(listSize), '\0');
    const ssize_t listed = listxattr(path.c_str(), names.data(), names.size());
    if(listed <= 0)
    {
        return;
    }
    names.resize(static_cast<std::size_t>(listed));

    // The names follow one another, each ending in a NUL.
    std::size_t start = 0;
    while(start < names.size())
    {
        const std::size_t end = names.find('\0', start);
        if(end == std::string::npos)
        {
            return;
        }
        const char* name = &names[start];
        const ssize_t valueSize = getxattr(path.c_str(), name, nullptr, 0);
        if(valueSize >= 0)
        {
            std::string value(static_cast<std::size_t>(valueSize), '\0');
            const ssize_t read = getxattr(path.c_str(), name, value.data(), value.size());
            if(read >= 0)
            {
                fsetxattr(to.fd(), name, value.data(), static_cast<std::size_t>(read), 0);
            }
        }
        start = end + 1;
    }
}
#endif

// Gives the temporary file the original's owner and group, unless it has them already: a new file takes its folder's
// group on macOS, and the user's own on Linux. Only root can give a file to another user, or to a group the user isn't
// in, so false means renaming would take the file from its owner or its group. Changing them clears the set-user-ID bit
// a mode may hold, so this comes before copyMetadata().
bool takeOwner(const wxString& original, const wxFile& temporary)
{
    // `struct` is needed because stat is also a function.
    struct stat originalInfo{};
    struct stat temporaryInfo{};
    if(stat(original.fn_str(), &originalInfo) != 0 || fstat(temporary.fd(), &temporaryInfo) != 0)
    {
        return true;
    }
    if(originalInfo.st_uid == temporaryInfo.st_uid && originalInfo.st_gid == temporaryInfo.st_gid)
    {
        return true;
    }
    return fchown(temporary.fd(), originalInfo.st_uid, originalInfo.st_gid) == 0;
}

// Gives the temporary file the original's mode, ACL, extended attributes (where macOS keeps Finder tags) and creation
// date. Each is best effort: a file saved without one beats a save that fails. A new file gets the mode its
// folder's umask allows, as one made by open() would, rather than the temporary file's 0600.
void copyMetadata(const wxString& original, bool exists, [[maybe_unused]] const wxString& temporaryPath,
                  const wxFile& temporary)
{
    if(!exists)
    {
        // Masking is how a umask applies.
        const mode_t mask = umask(0);
        umask(mask);
        const unsigned int mode = 0666U & ~static_cast<unsigned int>(mask);
        fchmod(temporary.fd(), static_cast<mode_t>(mode));
        return;
    }

    // `struct` is needed because stat is also a function.
    struct stat info{};
    if(stat(original.fn_str(), &info) != 0)
    {
        return;
    }

    // The mask keeps the permission bits, since st_mode also holds the file's type.
    fchmod(temporary.fd(), info.st_mode & static_cast<mode_t>(07777));
#ifdef __APPLE__
    copyfile(original.fn_str(), temporaryPath.fn_str(), nullptr, COPYFILE_ACL | COPYFILE_XATTR);
    copyCreationDate(original, temporaryPath);
#else
    copyExtendedAttributes(original, temporary);
#endif
}
#endif
}

//----------------------------------------------------------------------------------------------------------------------
// Locks
//----------------------------------------------------------------------------------------------------------------------

namespace
{
// Each lock covers the file's first byte, which LockFileEx() allows past the end of the empty file. The system releases
// flock() and LockFileEx() locks when their process ends, so a crash leaves nothing behind.
#ifdef _WIN32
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

FileLoadResult FileResourceAccess::load(const wxString& path, std::uint64_t maxBytes)
{
    wxFile file;
    if(!openForReading(file, path))
    {
        const unsigned long error = wxSysErrorCode();
        if(isMissingError(error))
        {
            return FileLoad::Missing{ error };
        }
        return FileLoad::Failed{ error };
    }
    if(std::optional<FileLoadResult> refusal = refuseIfNotAFile(file))
    {
        return std::move(*refusal);
    }

    // A 32-bit build can't make a string as long as some files are.
    const std::uint64_t limit = std::min<std::uint64_t>(maxBytes, std::string().max_size());

    // wxFile finds the length by seeking to the end, which a file in /proc can't do.
    const wxFileOffset length = file.Length();
    if(length == wxInvalidOffset || length == 0)
    {
        return readToEnd(file, limit);
    }
    if(static_cast<std::uint64_t>(length) > limit)
    {
        return FileLoad::TooLarge{};
    }
    return readKnownSize(file, static_cast<std::size_t>(length));
}

FileSaveResult FileResourceAccess::save(const wxString& path, std::string_view bytes, FileAccess access)
{
    const std::optional<unsigned long> writeError = checkWritable(path);
    if(writeError)
    {
        return { writeError };
    }

    // checkWritable() let the system follow the links, which on Linux refuses another user's link in a shared folder
    // such as /tmp, but resolveSymlinks() reads them itself. A link swapped in between could send the save to a file
    // the system wouldn't have opened, so both must reach the same one.
    const wxString target = resolveSymlinks(path);
    if(target != path && !leadToSameFile(path, target))
    {
        return { PATH_CHANGED_ERROR };
    }

    // padish's own copies are always replaced, which makes them this user's alone.
    const std::optional<FileDetails> details = readFileDetails(target);
    if(details && access == FileAccess::USUAL && details->links > 1)
    {
        return writeInPlace(target, bytes);
    }

    // The temporary file's name is the target's with random characters added, in the target's folder, so the rename
    // stays on one volume.
    wxFile temporary;
    const wxString temporaryPath = wxFileName::CreateTempFileName(target, &temporary);
    if(temporaryPath.empty())
    {
        const unsigned long error = wxSysErrorCode();
        if(details && isPermissionError(error))
        {
            return writeInPlace(target, bytes);
        }
        return { error };
    }

#ifndef _WIN32
    if(details && access == FileAccess::USUAL && !takeOwner(target, temporary))
    {
        temporary.Close();
        wxRemoveFile(temporaryPath);
        return writeInPlace(target, bytes);
    }
#endif

    // padish's own copies keep the temporary file's permissions, which are this user's alone.
    std::optional<unsigned long> error = writeAll(temporary, bytes);
#ifndef _WIN32
    if(!error && access == FileAccess::USUAL)
    {
        copyMetadata(target, details.has_value(), temporaryPath, temporary);
    }
#endif
    temporary.Close();
    if(!error)
    {
        error = replaceFile(target, temporaryPath, details.has_value());
    }
    if(error)
    {
        // A replace that failed after the original was gone leaves the text only in the temporary file, which stays.
        if(!details || FileResourceAccess::exists(target))
        {
#ifdef __APPLE__
            removeACL(temporaryPath);
#endif
            wxRemoveFile(temporaryPath);
        }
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
    return wxFileName::Mkdir(path, PRIVATE_FOLDER_PERMISSIONS, wxPATH_MKDIR_FULL);
}

std::vector<wxString> FileResourceAccess::listFiles(const wxString& folder)
{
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
    return wxRemoveFile(path);
}

// A lock on the open file rather than wxSingleInstanceChecker, which on macOS and Linux treats a lock file left by a
// crash as held whenever its process ID belongs to a running process. After a restart that can be any program.
std::unique_ptr<wxFile> FileResourceAccess::lockFile(const wxString& path)
{
    auto file = std::make_unique<wxFile>();
    if(!file->Open(path, wxFile::write_append, PRIVATE_FILE_PERMISSIONS) || !takeExclusiveLock(*file))
    {
        return nullptr;
    }
    return file;
}

std::unique_ptr<wxFile> FileResourceAccess::shareFile(const wxString& path)
{
    auto file = std::make_unique<wxFile>();
    if(!file->Open(path, wxFile::write_append, PRIVATE_FILE_PERMISSIONS) || !takeSharedLock(*file))
    {
        return nullptr;
    }
    return file;
}

// Neither system turns a shared lock into an exclusive one without letting go of it first, so this file's lock is
// briefly released, and then taken again as shared whatever the answer. Two copies doing that at once could each find
// the other's lock gone, which the check file's lock prevents.
bool FileResourceAccess::hasOtherLocks(const wxFile& file, const wxString& checkPath)
{
    const std::unique_ptr<wxFile> check = lockFile(checkPath);
    if(check == nullptr)
    {
        return true;
    }

    releaseLock(file);
    const bool isAlone = takeExclusiveLock(file);
    if(isAlone)
    {
        releaseLock(file);
    }
    return !takeSharedLock(file) || !isAlone;
}

//----------------------------------------------------------------------------------------------------------------------
