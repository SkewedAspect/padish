//----------------------------------------------------------------------------------------------------------------------
// Update Resource Access
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <functional>
#include <string>

//----------------------------------------------------------------------------------------------------------------------

// Velopack's log says why a check or download failed.
struct UpdateDownloadResult
{
    // The version now downloaded and waiting to be applied. Empty when the feed has nothing newer, or on failure.
    std::string version;

    bool failed = false;
};

// Velopack's installs and updates. Updates come from padish's GitHub releases, or from PADISH_UPDATE_FEED when it is
// set: a local folder or an HTTP address holding what `vpk pack` made, for trying an update without publishing one.
namespace UpdateResourceAccess
{
// Lets Velopack act on the arguments its installer and updater start padish with, which can end the process. Runs
// before anything else in main().
void runStartupHooks();

// False for a copy Velopack didn't install, such as a development build, which gets no updates.
bool isInstalled();

// Checks for a newer version and downloads it, blocking until it is done and reporting progress in percent.
UpdateDownloadResult downloadUpdate(const std::function<void(int)>& onProgress);

// Each starts Velopack's updater, which waits up to 60 seconds for padish to quit and then applies the downloaded
// update, so padish calls them as it quits. False when there's no downloaded update or the updater didn't start.
bool applyUpdateOnExit();
bool applyUpdateAndRestart();
}

//----------------------------------------------------------------------------------------------------------------------
