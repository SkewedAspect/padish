//----------------------------------------------------------------------------------------------------------------------
// Update Manager
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <functional>
#include <memory>
#include <wx/confbase.h>
#include <wx/timer.h>

// Models
#include "models/update.h"

//----------------------------------------------------------------------------------------------------------------------

struct UpdateLink;

// Checks for a newer version and downloads it, on a worker thread: a minute after padish starts and every 6 hours after
// that while the settings allow it, and whenever checkForUpdates() asks.
class UpdateManager
{
public:
    // Reads the settings from the config before each scheduled check. Calls onStatusChanged on the main thread with
    // each change.
    UpdateManager(const wxConfigBase& config, std::function<void(const UpdateStatusModel&)> onStatusChanged);
    ~UpdateManager();

    UpdateManager(const UpdateManager&) = delete;
    UpdateManager& operator=(const UpdateManager&) = delete;

    // Lets the installer and updater finish what they started padish for, which can end the process. Runs before
    // anything else in main().
    static void runStartupHooks();

    // False for builds without the updater and for copies Velopack didn't install, such as development builds, which
    // never check.
    static bool isAvailable();

    const UpdateStatusModel& getStatus() const;

    // Does nothing while a check or download is running, or once an update is ready.
    void checkForUpdates();

    // Hands a downloaded update to Velopack's updater, which applies it once padish has quit, then starts padish again
    // when restart is true. Called as padish quits.
    void applyUpdate(bool restart) const;

private:
    const wxConfigBase& _config;
    std::function<void(const UpdateStatusModel&)> _onStatusChanged;
    UpdateStatusModel _status;
    std::unique_ptr<wxTimer> _timer;
    std::shared_ptr<UpdateLink> _link;

    void _onCheckDue();
    void _setStatus(const UpdateStatusModel& status);
};

//----------------------------------------------------------------------------------------------------------------------
