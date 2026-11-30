//----------------------------------------------------------------------------------------------------------------------
// File Resource Access
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <sys/stat.h>
#include <utility>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>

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

FileSaveResult FileResourceAccess::save(const wxString& path, const std::string& bytes)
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

    // `struct` is needed because stat is also a function.
    struct stat firstInfo{};
    struct stat secondInfo{};
    if(stat(first.fn_str(), &firstInfo) != 0 || stat(second.fn_str(), &secondInfo) != 0)
    {
        return false;
    }
    return firstInfo.st_dev == secondInfo.st_dev && firstInfo.st_ino == secondInfo.st_ino;
}

//----------------------------------------------------------------------------------------------------------------------
