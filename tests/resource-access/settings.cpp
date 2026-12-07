//----------------------------------------------------------------------------------------------------------------------
// Settings Resource Access Tests
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>
#include <initializer_list>
#include <wx/string.h>

// Resource Access
#include "resource-access/settings.h"

// Test Support
#include "support/temporaryFolder.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("refresh takes in the file as another copy left it, without the groups that copy deleted")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("settings.ini");
    SettingsResourceAccess other(path);
    other.Write("kept", "1");
    other.Write("changed", "1");
    other.Write("group/deleted", "1");
    REQUIRE(other.Flush());

    SettingsResourceAccess config(path);
    other.Write("changed", "2");
    other.Write("added", "2");
    other.DeleteGroup("group");
    other.Write("languages/python/tabWidth", "2");
    REQUIRE(other.Flush());

    config.refresh();
    CHECK(config.GetPath().empty());

    // Written out and read back, since what the config holds and what it writes can differ.
    config.Write("written", "3");
    REQUIRE(config.Flush());
    const SettingsResourceAccess reread(path);
    const SettingsResourceAccess& written = config;
    for(const SettingsResourceAccess* checked : { &written, &reread })
    {
        CHECK(checked->Read("kept", wxEmptyString) == "1");
        CHECK(checked->Read("changed", wxEmptyString) == "2");
        CHECK(checked->Read("added", wxEmptyString) == "2");
        CHECK(checked->Read("languages/python/tabWidth", wxEmptyString) == "2");
        CHECK(checked->Read("written", wxEmptyString) == "3");
        CHECK_FALSE(checked->HasGroup("group"));
    }
}

TEST_CASE("refresh keeps what this copy hasn't written while the file is as it last read or wrote it")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("settings.ini");
    SettingsResourceAccess config(path);
    config.Write("saved", "1");
    REQUIRE(config.Flush());

    config.Write("unsaved", "1");
    config.refresh();
    CHECK(config.Read("saved", wxEmptyString) == "1");
    CHECK(config.Read("unsaved", wxEmptyString) == "1");
}

TEST_CASE("a value read in by refresh keeps a $ as it is")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("settings.ini");
    SettingsResourceAccess config(path);
    SettingsResourceAccess other(path);
    other.Write("path", "/tmp/$HOME notes.txt");
    REQUIRE(other.Flush());

    config.refresh();
    CHECK(config.Read("path", wxEmptyString) == "/tmp/$HOME notes.txt");
}

//----------------------------------------------------------------------------------------------------------------------
