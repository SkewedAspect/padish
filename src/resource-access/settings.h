//----------------------------------------------------------------------------------------------------------------------
// Settings Resource Access
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <string>
#include <wx/fileconf.h>
#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

// settings.ini, which every running copy of padish reads and writes. wxFileConfig reads its file once and writes all of
// it on every save, so one copy saving what it read at launch would undo what another copy saved since.
class SettingsResourceAccess : public wxFileConfig
{
public:
    explicit SettingsResourceAccess(const wxString& path);

    // Takes in the file as another copy left it, when it has changed since this copy last read or wrote it. Otherwise
    // keeps what this copy holds, including changes it couldn't write. An entry outside any group that the other copy
    // deleted is kept.
    void refresh();

    bool Flush(bool currentOnly = false) override;

private:
    wxString _path;

    // The file as this copy last read or wrote it. Empty for a missing file.
    std::string _bytes;
};

//----------------------------------------------------------------------------------------------------------------------
