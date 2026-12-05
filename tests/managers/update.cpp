//----------------------------------------------------------------------------------------------------------------------
// Update Manager Tests
//
// The test binary is never a copy Velopack installed, so only that case is tested here. Checking, downloading and
// applying are tried on installed copies, with `vpk pack` and PADISH_UPDATE_FEED.
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>
#include <variant>
#include <wx/fileconf.h>
#include <wx/sstream.h>

// Managers
#include "managers/update.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("a copy Velopack didn't install never checks")
{
    wxStringInputStream stream("");
    const wxFileConfig config(stream);
    int changes = 0;
    UpdateManager updates(config, [&changes](const UpdateStatusModel&) { ++changes; });

    CHECK_FALSE(UpdateManager::isAvailable());
    updates.checkForUpdates();
    CHECK(std::holds_alternative<UpdateStatus::Idle>(updates.getStatus()));
    CHECK(changes == 0);

    updates.applyUpdate(true);
    CHECK(std::holds_alternative<UpdateStatus::Idle>(updates.getStatus()));
}

//----------------------------------------------------------------------------------------------------------------------
