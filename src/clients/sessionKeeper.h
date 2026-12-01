//----------------------------------------------------------------------------------------------------------------------
// Session Keeper
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <memory>
#include <wx/file.h>
#include <wx/fileconf.h>
#include <wx/string.h>
#include <wx/timer.h>

// Clients
#include "clients/editorFrame.h"

// Models
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

// Keeps the open windows and documents for the next launch: restores them at launch, saves them as they change, and
// saves them for a quit. One padish at a time keeps the session, and any other leaves it alone.
class SessionKeeper
{
public:
    // The folder holds the session, beside the settings.
    explicit SessionKeeper(const wxString& folder);

    // Opens the windows Restore Session chooses from the session. Returns the front one, or null when it opened none.
    EditorFrame* restore(RestoreSession choice);

    // Saves within a few seconds, unless a save is already due.
    void saveSoon();
    void save();

    // For a quit that leaves the unsaved changes in the session instead of asking about each. Returns false when this
    // padish doesn't keep the session, or it couldn't be saved. Once it returns true nothing more is saved, so the
    // windows closing for the quit can't take their documents out of the session.
    bool saveForQuit();

private:
    enum class State
    {
        // Another padish keeps the session, or an unsaved text in it couldn't be read and stays as it is.
        LEFT_ALONE,
        RESTORING,
        KEEPING,
        QUITTING,
    };

    State _state = State::LEFT_ALONE;
    std::unique_ptr<wxFile> _lock;
    std::unique_ptr<wxFileConfig> _config;
    wxString _textFolder;
    wxTimer _timer;
    bool _hasReportedFailure = false;

    bool _write();
};

//----------------------------------------------------------------------------------------------------------------------
