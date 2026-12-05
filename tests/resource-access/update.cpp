//----------------------------------------------------------------------------------------------------------------------
// Update Resource Access Tests
//
// The test binary is never a copy Velopack installed, and Velopack finds an install from the running executable's
// path, so only that case is tested here. Installed copies are tried by hand with `vpk pack` and PADISH_UPDATE_FEED.
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>

// Resource Access
#include "resource-access/update.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("a copy Velopack didn't install gets no updates")
{
    CHECK_FALSE(UpdateResourceAccess::isInstalled());

    bool reported = false;
    const UpdateDownloadResult result = UpdateResourceAccess::downloadUpdate([&reported](int) { reported = true; });
    CHECK(result.version.empty());
    CHECK(result.failed);
    CHECK_FALSE(reported);

    CHECK_FALSE(UpdateResourceAccess::applyUpdateOnExit());
    CHECK_FALSE(UpdateResourceAccess::applyUpdateAndRestart());
}

//----------------------------------------------------------------------------------------------------------------------
