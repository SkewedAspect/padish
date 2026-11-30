//----------------------------------------------------------------------------------------------------------------------
// Application
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <clocale>
#include <vector>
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

        // On macOS, wxWidgets' Quit menu item ends the app without closing any window, and quitting from the Dock or
        // logging out asks only the first window. Asking every window gives each one its unsaved-changes prompt.
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { _closeAllWindows(); }, wxID_EXIT);
        Bind(wxEVT_QUERY_END_SESSION,
             [this](wxCloseEvent& event)
             {
                 if(!_closeAllWindows())
                 {
                     event.Veto();
                 }
             });

        // Top-level windows have no parent to delete them; wxWidgets deletes them itself after they close.
        auto* frame = new EditorFrame();
        frame->Show();

        for(int index = 1; index < argc; ++index)
        {
            frame->openFile(argv[index]);
        }
        return true;
    }

private:
    // Stops at the first window the user keeps open. Returns false if any window stayed open.
    bool _closeAllWindows()
    {
        // Closing a window changes wxTopLevelWindows, so this walks a copy.
        const std::vector<wxWindow*> windows(wxTopLevelWindows.begin(), wxTopLevelWindows.end());

        // A window that already closed stays in the list until the next idle event.
        return std::all_of(windows.begin(), windows.end(),
                           [this](wxWindow* window) { return IsScheduledForDestruction(window) || window->Close(); });
    }
};

// Defines main() for the current platform, which creates the PadishApp and runs its event loop.
wxIMPLEMENT_APP(PadishApp);

//----------------------------------------------------------------------------------------------------------------------
