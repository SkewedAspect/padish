//----------------------------------------------------------------------------------------------------------------------
// URL Utility Tests
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>
#include <wx/string.h>

// Utils
#include "utils/url.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("encodeQueryValue keeps letters, digits and -._~ and encodes every other byte")
{
    CHECK(UrlUtil::encodeQueryValue("") == "");
    CHECK(UrlUtil::encodeQueryValue("AZaz09-._~") == "AZaz09-._~");
    CHECK(UrlUtil::encodeQueryValue("a b") == "a%20b");
    CHECK(UrlUtil::encodeQueryValue("a&b=c#d+e/f?g%h") == "a%26b%3Dc%23d%2Be%2Ff%3Fg%25h");
    CHECK(UrlUtil::encodeQueryValue("one\ntwo") == "one%0Atwo");
    CHECK(UrlUtil::encodeQueryValue("macOS Version 27.0 (Build 25A1), arm64") ==
          "macOS%20Version%2027.0%20%28Build%2025A1%29%2C%20arm64");

    // é is C3 A9 in UTF-8, and the emoji F0 9F 98 80.
    CHECK(UrlUtil::encodeQueryValue(wxString::FromUTF8("caf\xC3\xA9 \xF0\x9F\x98\x80")) == "caf%C3%A9%20%F0%9F%98%80");
}

//----------------------------------------------------------------------------------------------------------------------
