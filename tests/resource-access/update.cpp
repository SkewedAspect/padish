//----------------------------------------------------------------------------------------------------------------------
// Update Resource Access Tests
//
// The test binary is never a copy Velopack installed, and Velopack finds an install from the running executable's
// path, so only that case is tested here. Installed copies are tried by hand with `vpk pack` and PADISH_UPDATE_FEED, in
// a build configured with PADISH_UPDATE_FEED_OVERRIDE.
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>
#include <variant>

// Resource Access
#include "resource-access/update.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("a copy Velopack didn't install gets no updates")
{
    CHECK_FALSE(UpdateResourceAccess::isInstalled());

    bool reported = false;
    const UpdateDownloadResult result = UpdateResourceAccess::downloadUpdate([&reported](int) { reported = true; });
    CHECK(std::holds_alternative<UpdateStatus::Failed>(result));
    CHECK_FALSE(reported);

    CHECK_FALSE(UpdateResourceAccess::applyUpdate(false));
    CHECK_FALSE(UpdateResourceAccess::applyUpdate(true));
}

//----------------------------------------------------------------------------------------------------------------------
