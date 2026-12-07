//----------------------------------------------------------------------------------------------------------------------
// Temporary Folder
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <doctest/doctest.h>
#include <string>
#include <sys/stat.h>
#include <wx/file.h>
#include <wx/filename.h>

//----------------------------------------------------------------------------------------------------------------------

// A new folder in the system's temporary folder, deleted with everything in it when the test ends.
class TemporaryFolder
{
public:
    TemporaryFolder()
    {
        std::string pattern = wxFileName::GetTempDir().utf8_string() + "/padishTests-XXXXXX";
        if(mkdtemp(pattern.data()) == nullptr)
        {
            FAIL("couldn't create a temporary folder");
        }
        _rootPath = wxString::FromUTF8(pattern);
    }

    ~TemporaryFolder()
    {
        // wxFileName::Rmdir() turns an empty path into "/" before deleting recursively.
        if(_rootPath.empty())
        {
            return;
        }
        chmod(_rootPath.fn_str(), 0755);
        wxFileName::Rmdir(_rootPath, wxPATH_RMDIR_RECURSIVE);
    }

    const wxString& getRootPath() const
    {
        return _rootPath;
    }

    wxString getPath(const wxString& name) const
    {
        return _rootPath + "/" + name;
    }

private:
    wxString _rootPath;
};

// A limit for FileResourceAccess::load() that no test's file reaches.
inline constexpr std::uint64_t ANY_SIZE = UINT64_MAX;

// Writes the file with wxFile, not through the code under test.
inline void createFile(const wxString& path, const std::string& bytes)
{
    wxFile file(path, wxFile::write);
    file.Write(bytes.data(), bytes.size());
}

// Reads the file with wxFile, not through the code under test. Empty when there's no file.
inline std::string readFile(const wxString& path)
{
    if(!wxFile::Exists(path))
    {
        return {};
    }
    wxFile file(path);
    std::string bytes(static_cast<std::size_t>(std::max<wxFileOffset>(file.Length(), 0)), '\0');
    file.Read(bytes.data(), bytes.size());
    return bytes;
}

//----------------------------------------------------------------------------------------------------------------------
