//----------------------------------------------------------------------------------------------------------------------
// App Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <wx/stdpaths.h>

// Utils
#include "utils/app.h"

//----------------------------------------------------------------------------------------------------------------------

// wxWidgets 3.3 turns tabbing off in its app delegate's applicationWillFinishLaunching:, which AppKit doesn't call for
// padish, so tabbing stays on (wxWidgets issue #26938).
void AppUtil::disableWindowTabbing([[maybe_unused]] wxApp& app)
{
#ifdef __WXOSX__
    app.OSXEnableAutomaticTabbing(false);
#endif
}

wxString AppUtil::getDataFolder()
{
    return wxStandardPaths::Get().GetUserDataDir();
}

//----------------------------------------------------------------------------------------------------------------------
