//----------------------------------------------------------------------------------------------------------------------
// Update Manager Tests
//
// The test binary is never a copy Velopack installed, so only that case is tested here. Checking, downloading and
// applying are tried on installed copies, with `vpk pack` and PADISH_UPDATE_FEED, in a build configured with
// PADISH_UPDATE_FEED_OVERRIDE.
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>
#include <variant>
#include <wx/fileconf.h>
#include <wx/filename.h>
#include <wx/sstream.h>

// Managers
#include "managers/update.h"

// Test Support
#include "support/temporaryFolder.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("a copy Velopack didn't install never checks")
{
    const TemporaryFolder folder;
    wxStringInputStream stream("");
    const wxFileConfig config(stream);
    int changes = 0;
    UpdateManager updates(folder.getPath("data"), config, [&changes](const UpdateStatusModel&) { ++changes; });

    CHECK_FALSE(UpdateManager::isAvailable());
    updates.checkForUpdates();
    CHECK(std::holds_alternative<UpdateStatus::Idle>(updates.getStatus()));
    CHECK(changes == 0);

    CHECK_FALSE(updates.canApplyUpdate());
    updates.applyUpdate(true);
    CHECK(std::holds_alternative<UpdateStatus::Idle>(updates.getStatus()));

    // It doesn't mark itself as running, so it never stops an installed copy from updating.
    CHECK_FALSE(wxFileName::Exists(folder.getPath("data/instances.lock")));
}

//----------------------------------------------------------------------------------------------------------------------
