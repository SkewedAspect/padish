//----------------------------------------------------------------------------------------------------------------------
// Application
//----------------------------------------------------------------------------------------------------------------------

#include <clocale>
#include <wx/app.h>

// Clients
#include "clients/editorFrame.h"

//----------------------------------------------------------------------------------------------------------------------

// wxIMPLEMENT_APP generates a wxGetApp() that returns this class; inside an anonymous namespace that function would
// be unused and fail the build.
// NOLINTNEXTLINE(misc-use-internal-linkage)
class PadishApp : public wxApp
{
public:
    bool OnInit() override
    {
        // wxFileName::ResolveLink() decodes symlink targets with the C library's character locale, which is ASCII until
        // set, and an app launched from Finder has no LANG to set it from. macOS file names are always UTF-8.
        std::setlocale(LC_CTYPE, "UTF-8");

        // Top-level windows have no parent to delete them; wxWidgets deletes them itself after they close.
        auto* frame = new EditorFrame();
        frame->Show();
        return true;
    }
};

// Defines main() for the current platform, which creates the PadishApp and runs its event loop.
wxIMPLEMENT_APP(PadishApp);

//----------------------------------------------------------------------------------------------------------------------
