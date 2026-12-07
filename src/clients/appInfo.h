//----------------------------------------------------------------------------------------------------------------------
// App Info
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

// Facts about padish itself: where it keeps its files, and what its About box and Help menu show.
namespace AppInfo
{
// Where padish keeps its settings and themes: ~/Library/Application Support/padish on macOS.
wxString getDataFolder();

// Where padish keeps the session, which holds the unsaved text of open documents. On Windows that's the local AppData
// folder, which a roaming profile doesn't copy to a server. Elsewhere it's the data folder.
wxString getSessionFolder();

// The project's version, such as 0.0.0.
wxString getVersion();

// LICENSE's copyright line.
wxString getCopyright();

// The project's page on GitHub.
wxString getHomepage();

// A new bug report on GitHub with padish's version and the system it runs on filled in. GitHub fills them in only
// once .github/ISSUE_TEMPLATE/bug.yml is on the repository's default branch.
wxString getBugReportUrl();

// LICENSE followed by THIRD_PARTY_NOTICES.md: the licences a copy of padish carries.
wxString getLicences();
}

//----------------------------------------------------------------------------------------------------------------------
