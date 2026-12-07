//----------------------------------------------------------------------------------------------------------------------
// Text Utility Tests
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>

// Utils
#include "utils/text.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("toLowerASCII lowers A to Z and leaves every other byte")
{
    CHECK(TextUtil::toLowerASCII("") == "");
    CHECK(TextUtil::toLowerASCII("Makefile-GMake C++ @[`{") == "makefile-gmake c++ @[`{");
    CHECK(TextUtil::toLowerASCII("\xC3\x89toile") == "\xC3\x89toile");
}

TEST_CASE("isUTF8ContinuationByte is true from 0x80 to 0xBF")
{
    CHECK_FALSE(TextUtil::isUTF8ContinuationByte('a'));
    CHECK_FALSE(TextUtil::isUTF8ContinuationByte('\x7F'));
    CHECK(TextUtil::isUTF8ContinuationByte('\x80'));
    CHECK(TextUtil::isUTF8ContinuationByte('\xBF'));
    CHECK_FALSE(TextUtil::isUTF8ContinuationByte('\xC0'));
    CHECK_FALSE(TextUtil::isUTF8ContinuationByte('\xFF'));
}

//----------------------------------------------------------------------------------------------------------------------
