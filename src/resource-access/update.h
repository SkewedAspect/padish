//----------------------------------------------------------------------------------------------------------------------
// Update Resource Access
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <functional>
#include <variant>

// Models
#include "models/update.h"

//----------------------------------------------------------------------------------------------------------------------

// What a check and its download ended with. Velopack's log says why one failed.
using UpdateDownloadResult = std::variant<UpdateStatus::UpToDate, UpdateStatus::Ready, UpdateStatus::Failed>;

// Velopack's installs and updates. Updates come from padish's GitHub releases. A build configured with
// PADISH_UPDATE_FEED_OVERRIDE takes them from PADISH_UPDATE_FEED instead when it's set: a local folder or an HTTP
// address holding what `vpk pack` made, for trying an update without publishing one.
namespace UpdateResourceAccess
{
// Lets Velopack act on the arguments its installer and updater start padish with, which can end the process. Runs
// before anything else in main().
void runStartupHooks();

// False for a copy Velopack didn't install, such as a development build, which gets no updates.
bool isInstalled();

// Checks for a newer version and downloads it, blocking until it is done and reporting progress in percent.
UpdateDownloadResult downloadUpdate(const std::function<void(int)>& onProgress);

// Starts Velopack's updater, which waits up to 60 seconds for padish to quit, then applies the downloaded update and,
// when restarting, starts padish again. So padish calls it as it quits. False when there's no downloaded update or the
// updater didn't start.
bool applyUpdate(bool restarting);
}

//----------------------------------------------------------------------------------------------------------------------
