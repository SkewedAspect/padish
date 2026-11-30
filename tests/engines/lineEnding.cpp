//----------------------------------------------------------------------------------------------------------------------
// Line Ending Engine Tests
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>
#include <string>
#include <vector>

// Engines
#include "engines/lineEnding.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("detect names the line endings in the text")
{
    struct Case
    {
        std::string text;
        LineEnding lineEnding;
    };

    const std::vector<Case> cases = {
        { "", LineEnding::NONE },
        { "one", LineEnding::NONE },
        { "one\ntwo", LineEnding::LF },
        { "one\n", LineEnding::LF },
        { "one\r\ntwo", LineEnding::CRLF },
        { "one\r\n", LineEnding::CRLF },
        { "one\rtwo", LineEnding::CR },
        { "one\r", LineEnding::CR },
        { "one\r\ntwo\nthree", LineEnding::MIXED },
        { "one\rtwo\nthree", LineEnding::MIXED },
        { "one\r\r\n", LineEnding::MIXED },
        { "\n\r", LineEnding::MIXED },
    };

    for(const Case& testCase : cases)
    {
        INFO(testCase.text);
        CHECK(LineEndingEngine::detect(testCase.text) == testCase.lineEnding);
    }
}

//----------------------------------------------------------------------------------------------------------------------
