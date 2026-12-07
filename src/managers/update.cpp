//----------------------------------------------------------------------------------------------------------------------
// Update Manager
//----------------------------------------------------------------------------------------------------------------------

#include <functional>
#include <memory>
#include <utility>
#include <variant>
#include <wx/app.h>
#include <wx/confbase.h>
#include <wx/file.h>
#include <wx/string.h>
#include <wx/thread.h>
#include <wx/timer.h>

// Managers
#include "managers/settings.h"
#include "managers/update.h"

// Resource Access
#include "resource-access/file.h"
#include "resource-access/update.h"

//----------------------------------------------------------------------------------------------------------------------

// Shared by the manager and its worker thread. A download can't be cancelled, and padish doesn't wait for one as it
// quits, so the thread can outlive the manager and the app.
struct UpdateLink
{
    wxCriticalSection lock;

    // Empty once the manager has gone. Only the main thread changes it, under the lock.
    std::function<void(const UpdateStatusModel&)> setStatus;
};

namespace
{
constexpr int FIRST_CHECK_DELAY_MS = 60 * 1000;
constexpr int CHECK_INTERVAL_MS = 6 * 60 * 60 * 1000;

// Velopack's check and download block, so they run here, and each status goes back to the main thread.
class UpdateThread : public wxThread
{
public:
    explicit UpdateThread(std::shared_ptr<UpdateLink> link) : wxThread(wxTHREAD_DETACHED), _link(std::move(link)) { }

protected:
    ExitCode Entry() override
    {
        int lastPercent = -1;
        const UpdateDownloadResult result = UpdateResourceAccess::downloadUpdate(
            [this, &lastPercent](int percent)
            {
                // Velopack reports the same percentage many times over.
                if(percent != lastPercent)
                {
                    lastPercent = percent;
                    _sendStatus(UpdateStatus::Downloading{ percent });
                }
            });

        if(result.failed)
        {
            _sendStatus(UpdateStatus::Failed{});
        }
        else if(result.version.empty())
        {
            _sendStatus(UpdateStatus::UpToDate{});
        }
        else
        {
            _sendStatus(UpdateStatus::Ready{ result.version });
        }
        return nullptr;
    }

private:
    std::shared_ptr<UpdateLink> _link;

    // The app outlives the manager, so the lock keeps the app from going while a status is queued on it.
    void _sendStatus(const UpdateStatusModel& status) const
    {
        const wxCriticalSectionLocker locker(_link->lock);
        if(!_link->setStatus)
        {
            return;
        }

        wxTheApp->CallAfter(
            [link = _link, status]
            {
                if(link->setStatus)
                {
                    link->setStatus(status);
                }
            });
    }
};

bool isBusy(const UpdateStatusModel& status)
{
    return std::holds_alternative<UpdateStatus::Checking>(status) ||
           std::holds_alternative<UpdateStatus::Downloading>(status) ||
           std::holds_alternative<UpdateStatus::Ready>(status);
}
}

//----------------------------------------------------------------------------------------------------------------------

UpdateManager::UpdateManager(const wxString& dataFolder, const wxConfigBase& config,
                             std::function<void(const UpdateStatusModel&)> onStatusChanged)
    : _config(config),
      _onStatusChanged(std::move(onStatusChanged)),
      _link(std::make_shared<UpdateLink>())
{
    _link->setStatus = [this](const UpdateStatusModel& status)
    {
        _setStatus(status);
    };
    if(!isAvailable())
    {
        return;
    }

    if(FileResourceAccess::createFolder(dataFolder))
    {
        _instanceLock = FileResourceAccess::shareFile(dataFolder + "/instances.lock");
        _instanceCheckPath = dataFolder + "/instances.check.lock";
    }
    _timer = std::make_unique<wxTimer>();
    _timer->Bind(wxEVT_TIMER, [this](wxTimerEvent&) { _onCheckDue(); });
    _timer->StartOnce(FIRST_CHECK_DELAY_MS);
}

UpdateManager::~UpdateManager()
{
    const wxCriticalSectionLocker locker(_link->lock);
    _link->setStatus = nullptr;
}

void UpdateManager::runStartupHooks()
{
    UpdateResourceAccess::runStartupHooks();
}

bool UpdateManager::isAvailable()
{
    static const bool AVAILABLE = UpdateResourceAccess::isInstalled();
    return AVAILABLE;
}

const UpdateStatusModel& UpdateManager::getStatus() const
{
    return _status;
}

void UpdateManager::checkForUpdates()
{
    if(!isAvailable() || isBusy(_status))
    {
        return;
    }

    auto thread = std::make_unique<UpdateThread>(_link);
    if(thread->Run() != wxTHREAD_NO_ERROR)
    {
        _setStatus(UpdateStatus::Failed{});
        return;
    }

    // A detached thread deletes itself when it finishes, so once it has started it owns itself.
    // NOLINTNEXTLINE(bugprone-unused-return-value)
    thread.release();
    _setStatus(UpdateStatus::Checking{});
}

bool UpdateManager::canApplyUpdate() const
{
    if(!std::holds_alternative<UpdateStatus::Ready>(_status))
    {
        return false;
    }
    return _instanceLock == nullptr || !FileResourceAccess::hasOtherLocks(*_instanceLock, _instanceCheckPath);
}

void UpdateManager::applyUpdate(bool restarting) const
{
    if(!canApplyUpdate())
    {
        return;
    }

    if(restarting)
    {
        UpdateResourceAccess::applyUpdateAndRestart();
    }
    else
    {
        UpdateResourceAccess::applyUpdateOnExit();
    }
}

void UpdateManager::_onCheckDue()
{
    if(SettingsManager::load(_config).useAutomaticUpdates)
    {
        checkForUpdates();
    }
    _timer->StartOnce(CHECK_INTERVAL_MS);
}

void UpdateManager::_setStatus(const UpdateStatusModel& status)
{
    _status = status;
    _onStatusChanged(_status);
}

//----------------------------------------------------------------------------------------------------------------------
