//----------------------------------------------------------------------------------------------------------------------
// App Info
//----------------------------------------------------------------------------------------------------------------------

#include <wx/stdpaths.h>
#include <wx/utils.h>
#include <wx/version.h>

// Clients
#include "clients/appInfo.h"

// Utils
#include "utils/url.h"

// Generated
#include "about.h"

//----------------------------------------------------------------------------------------------------------------------

#ifdef __WXGTK__
namespace
{
// wxWidgets' Unix data folder is ~/.padish whatever the file layout. Linux apps keep theirs in XDG_CONFIG_HOME
// (~/.config unless set), which is wxWidgets' config folder in the XDG layout. The layout is process-wide, so it's set
// here once, the first time padish asks for its folder, and every later wxStandardPaths call uses it too.
wxString findXDGDataFolder()
{
    wxStandardPaths& paths = wxStandardPaths::Get();
    paths.SetFileLayout(wxStandardPaths::FileLayout_XDG);
    return paths.GetUserConfigDir() + "/padish";
}
}
#endif

//----------------------------------------------------------------------------------------------------------------------

wxString AppInfo::getDataFolder()
{
#ifdef __WXGTK__
    static const wxString XDG_DATA_FOLDER = findXDGDataFolder();
    return XDG_DATA_FOLDER;
#else
    return wxStandardPaths::Get().GetUserDataDir();
#endif
}

wxString AppInfo::getSessionFolder()
{
#ifdef __WXMSW__
    return wxStandardPaths::Get().GetUserLocalDataDir();
#else
    return getDataFolder();
#endif
}

wxString AppInfo::getVersion()
{
    return wxString::FromUTF8(PADISH_VERSION);
}

wxString AppInfo::getCopyright()
{
    return wxString::FromUTF8(PADISH_COPYRIGHT);
}

wxString AppInfo::getHomepage()
{
    return wxString::FromUTF8(PADISH_HOMEPAGE);
}

// version and system are the IDs of fields in .github/ISSUE_TEMPLATE/bug.yml.
wxString AppInfo::getBugReportUrl()
{
    const wxString system = wxGetOsDescription() + ", " + wxGetCpuArchitectureName() + ", " + wxVERSION_STRING;
    return getHomepage() + "/issues/new?template=bug.yml&version=" + UrlUtil::encodeQueryValue(getVersion()) +
           "&system=" + UrlUtil::encodeQueryValue(system);
}

wxString AppInfo::getLicences()
{
    return wxString::FromUTF8(PADISH_LICENCES);
}

//----------------------------------------------------------------------------------------------------------------------
