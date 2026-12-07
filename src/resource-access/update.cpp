//----------------------------------------------------------------------------------------------------------------------
// Update Resource Access
//----------------------------------------------------------------------------------------------------------------------

#include <functional>
#include <string>

#ifdef PADISH_UPDATER
#include <Velopack.hpp>
#include <exception>
#include <memory>
#include <optional>
#include <wx/string.h>
#include <wx/utils.h>

#include "about.h"
#endif

// Resource Access
#include "resource-access/update.h"

//----------------------------------------------------------------------------------------------------------------------

#ifdef PADISH_UPDATER
namespace
{
// Velopack's calls throw when this copy isn't one it installed, and when a check, download or update fails.
std::unique_ptr<Velopack::UpdateManager> openUpdateManager()
{
#ifdef PADISH_UPDATE_FEED_OVERRIDE
    wxString feed;
    if(wxGetEnv("PADISH_UPDATE_FEED", &feed) && !feed.empty())
    {
        return std::make_unique<Velopack::UpdateManager>(feed.utf8_string());
    }
#endif
    return std::make_unique<Velopack::UpdateManager>(std::make_unique<Velopack::GithubSource>(PADISH_HOMEPAGE));
}

// Velopack's progress is a C callback, handed back the pointer given with it.
void reportProgress(void* onProgress, size_t percent)
{
    (*static_cast<std::function<void(int)>*>(onProgress))(static_cast<int>(percent));
}
}
#endif

//----------------------------------------------------------------------------------------------------------------------

void UpdateResourceAccess::runStartupHooks()
{
#ifdef PADISH_UPDATER
    // Velopack would otherwise apply a downloaded update whenever padish starts, and on Windows that stops every copy
    // already running, unsaved text and all. padish applies it as it quits instead.
    Velopack::VelopackApp::Build().SetAutoApplyOnStartup(false).Run();
#endif
}

bool UpdateResourceAccess::isInstalled()
{
#ifdef PADISH_UPDATER
    try
    {
        openUpdateManager();
        return true;
    }
    catch(const std::exception&)
    {
        return false;
    }
#else
    return false;
#endif
}

UpdateDownloadResult UpdateResourceAccess::downloadUpdate([[maybe_unused]] const std::function<void(int)>& onProgress)
{
#ifdef PADISH_UPDATER
    try
    {
        std::unique_ptr<Velopack::UpdateManager> manager = openUpdateManager();
        std::optional<Velopack::UpdateInfo> update = manager->CheckForUpdates();
        if(!update)
        {
            return UpdateStatus::UpToDate{};
        }

        std::function<void(int)> report = onProgress;
        manager->DownloadUpdates(*update, &reportProgress, &report);
        return UpdateStatus::Ready{ update->TargetFullRelease.Version };
    }
    catch(const std::exception&)
    {
        return UpdateStatus::Failed{};
    }
#else
    return UpdateStatus::Failed{};
#endif
}

bool UpdateResourceAccess::applyUpdate([[maybe_unused]] bool restarting)
{
#ifdef PADISH_UPDATER
    try
    {
        std::unique_ptr<Velopack::UpdateManager> manager = openUpdateManager();
        std::optional<Velopack::VelopackAsset> pending = manager->UpdatePendingRestart();
        if(!pending)
        {
            return false;
        }

        // Updating on the way out happens after padish's windows have gone, so it does so without a progress window.
        manager->WaitExitThenApplyUpdates(*pending, !restarting, restarting);
        return true;
    }
    catch(const std::exception&)
    {
        return false;
    }
#else
    return false;
#endif
}

//----------------------------------------------------------------------------------------------------------------------
