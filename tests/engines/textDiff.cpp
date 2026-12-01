//----------------------------------------------------------------------------------------------------------------------
// Text Diff Engine Tests
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>
#include <string>
#include <vector>

// Engines
#include "engines/textDiff.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("findChange finds the range between the common start and end")
{
    struct Case
    {
        std::string before;
        std::string after;
        TextChange change;
    };

    const std::vector<Case> cases = {
        { "", "", { 0, 0, 0 } },
        { "same", "same", { 4, 4, 4 } },
        { "", "added", { 0, 0, 5 } },
        { "removed", "", { 0, 7, 0 } },
        { "one two", "xne two", { 0, 1, 1 } },
        { "one two three", "one 2 three", { 4, 7, 5 } },
        { "one two", "one twelve", { 6, 7, 10 } },
        { "one", "one two", { 3, 3, 7 } },
        { "one two", "two", { 0, 4, 0 } },

        // The common start and end can't overlap: "aa" is both of "aaa", but only one "a" was removed.
        { "aaa", "aa", { 2, 3, 2 } },
        { "abab", "ab", { 2, 4, 2 } },

        // é is C3 A9 and è is C3 A8, so the first differing byte is inside the character.
        { "café", "cafè", { 3, 5, 5 } },

        // é is C3 A9 and © is C2 A9, so the common end starts inside the character.
        { "é!", "©!", { 0, 2, 2 } },
    };

    for(const Case& testCase : cases)
    {
        INFO(testCase.before, " -> ", testCase.after);
        const TextChange change = TextDiffEngine::findChange(testCase.before, testCase.after);
        CHECK(change.start == testCase.change.start);
        CHECK(change.beforeEnd == testCase.change.beforeEnd);
        CHECK(change.afterEnd == testCase.change.afterEnd);

        const std::string rebuilt = testCase.before.substr(0, change.start) +
                                    testCase.after.substr(change.start, change.afterEnd - change.start) +
                                    testCase.before.substr(change.beforeEnd);
        CHECK(rebuilt == testCase.after);
    }
}

//----------------------------------------------------------------------------------------------------------------------
