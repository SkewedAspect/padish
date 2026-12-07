//----------------------------------------------------------------------------------------------------------------------
// Application
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <memory>
#include <wx/app.h>
#include <wx/cmndata.h>
#include <wx/weakref.h>

// Clients
#include "clients/editorFrame.h"

// Models
#include "models/update.h"

//----------------------------------------------------------------------------------------------------------------------

class SessionKeeper;
class SettingsWindow;
class UpdateManager;

class PadishApp : public wxApp
{
public:
    PadishApp();
    ~PadishApp() override;

    PadishApp(const PadishApp&) = delete;
    PadishApp& operator=(const PadishApp&) = delete;
    PadishApp(PadishApp&&) = delete;
    PadishApp& operator=(PadishApp&&) = delete;

    bool OnInit() override;
    int OnExit() override;

#ifdef __WXOSX__
    // Files opened from Finder, with Open With, or by dropping them on padish's icon. At launch these arrive after
    // OnInit(), so the first file goes into the empty window it made.
    void MacOpenFiles(const wxArrayString& paths) override;
#endif

    // Unless Restore Session is No Documents, unsaved changes wait in the session instead of being asked about, and the
    // windows close without asking. False when they have to ask.
    bool saveSessionForQuit();

private:
    // Created in OnInit(), once padish knows whether the system lets it choose an appearance.
    std::unique_ptr<SettingsWindow> _settingsWindow;

    // The paper, orientation, margins and printer, kept until padish quits. Created in OnInit(), once wxWidgets has
    // its list of paper sizes.
    std::unique_ptr<wxPageSetupDialogData> _pageSetup;

    // Created in OnInit(), once wxWidgets can make its timer.
    std::unique_ptr<SessionKeeper> _sessionKeeper;
    std::unique_ptr<UpdateManager> _updates;

    // The window showing a check the user asked for, and then the update it finds.
    wxWeakRef<EditorFrame> _updateFrame;

    // Set by Restart in the update notice, for OnExit().
    bool _restarting = false;

    void _checkForUpdates(EditorFrame& frame);
    void _onUpdateStatusChanged(const UpdateStatusModel& status);
    bool _closeAllWindows();
    void _setUpPage();
    void _showAbout() const;
};

wxDECLARE_APP(PadishApp);

//----------------------------------------------------------------------------------------------------------------------
