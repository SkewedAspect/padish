//----------------------------------------------------------------------------------------------------------------------
// Settings Resource Access
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/mstream.h>

// Resource Access
#include "resource-access/settings.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// Empty for a missing file. Nothing when the file can't be read, as while another copy replaces it on Windows.
std::optional<std::string> readBytes(const wxString& path)
{
    if(!wxFileName::FileExists(path))
    {
        return std::string();
    }

    // wxFile logs a file it can't open, which a GUI app shows in a dialog of its own.
    const wxLogNull noLog;
    wxFile file;
    if(!file.Open(path))
    {
        return std::nullopt;
    }
    const wxFileOffset length = file.Length();
    if(length < 0)
    {
        return std::nullopt;
    }
    std::string bytes(static_cast<std::size_t>(length), '\0');
    if(file.Read(bytes.data(), bytes.size()) != length)
    {
        return std::nullopt;
    }
    return bytes;
}

// The names in the config's current group.
std::vector<wxString> listEntries(const wxConfigBase& config)
{
    std::vector<wxString> names;
    wxString name;
    long index = 0;
    for(bool found = config.GetFirstEntry(name, index); found; found = config.GetNextEntry(name, index))
    {
        names.push_back(name);
    }
    return names;
}

std::vector<wxString> listGroups(const wxConfigBase& config)
{
    std::vector<wxString> names;
    wxString name;
    long index = 0;
    for(bool found = config.GetFirstGroup(name, index); found; found = config.GetNextGroup(name, index))
    {
        names.push_back(name);
    }
    return names;
}

// Copies every entry, in every group. Each value goes across as a string, which is how wxFileConfig keeps them all.
void copyEntries(wxConfigBase& from, wxConfigBase& to)
{
    // Grows as each group's own groups are found.
    std::vector<wxString> groups = { "/" };
    for(std::size_t index = 0; index < groups.size(); ++index)
    {
        const wxString group = groups[index];
        from.SetPath(group);
        to.SetPath(group);
        for(const wxString& name : listEntries(from))
        {
            to.Write(name, from.Read(name, wxEmptyString));
        }
        for(const wxString& name : listGroups(from))
        {
            groups.push_back(group + name + "/");
        }
    }
}
}

//----------------------------------------------------------------------------------------------------------------------

SettingsResourceAccess::SettingsResourceAccess(const wxString& path)
    : wxFileConfig(wxEmptyString, wxEmptyString, path, wxEmptyString, wxCONFIG_USE_LOCAL_FILE),
      _path(path),
      _bytes(readBytes(path).value_or(std::string()))
{
    // wxConfig replaces $NAME and ${NAME} in the values it reads with environment variables, which would change a
    // recent file's path with a $ in it.
    SetExpandEnvVars(false);
}

void SettingsResourceAccess::refresh()
{
    std::optional<std::string> bytes = readBytes(_path);
    if(!bytes || *bytes == _bytes)
    {
        return;
    }

    // wxFileConfig logs lines it can't read, which a GUI app shows in a dialog of its own.
    const wxLogNull noLog;
    wxMemoryInputStream stream(bytes->data(), bytes->size());
    wxFileConfig saved(stream);
    saved.SetExpandEnvVars(false);

    // The groups are replaced, and the entries outside any group overwritten, which leaves any that the other copy
    // deleted. Padish never deletes one. DeleteAll() would delete the file as well, and wxFileConfig's DeleteEntry()
    // keeps the root group's first line after freeing it, unless it was that group's last entry, and then links the
    // next entry written to the freed line, which leaves it out of the file.
    const wxString path = GetPath();
    SetPath("/");
    for(const wxString& name : listGroups(*this))
    {
        DeleteGroup(name);
    }
    copyEntries(saved, *this);
    SetPath(path);
    _bytes = std::move(*bytes);
}

bool SettingsResourceAccess::Flush(bool currentOnly)
{
    if(!wxFileConfig::Flush(currentOnly))
    {
        return false;
    }

    // Kept as it was when the file can't be read back, so the next refresh() reads in this copy's own file again.
    std::optional<std::string> bytes = readBytes(_path);
    if(bytes)
    {
        _bytes = std::move(*bytes);
    }
    return true;
}

//----------------------------------------------------------------------------------------------------------------------
