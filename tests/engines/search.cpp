//----------------------------------------------------------------------------------------------------------------------
// Search Engine Tests
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>
#include <string>
#include <vector>

// Engines
#include "engines/search.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
FindOptions buildPlainOptions(const char* text)
{
    FindOptions options;
    options.text = wxString::FromUTF8(text);
    return options;
}

FindOptions buildRegexOptions(const char* pattern, const char* replacement = "")
{
    FindOptions options;
    options.text = wxString::FromUTF8(pattern);
    options.replacement = wxString::FromUTF8(replacement);
    options.useRegularExpression = true;
    return options;
}

void checkFound(const SearchResult& result, std::size_t start, std::size_t end)
{
    REQUIRE(result.status == SearchStatus::FOUND);
    CHECK(result.match.start == start);
    CHECK(result.match.end == end);
}

// Applies the replacements from the end back, as the editor does, so earlier offsets stay right.
std::string replaceAll(std::string text, const FindOptions& options)
{
    const ReplaceResult result = SearchEngine::listReplacements(text, options);
    for(auto replacement = result.replacements.rbegin(); replacement != result.replacements.rend(); ++replacement)
    {
        text.replace(replacement->start, replacement->end - replacement->start, replacement->text);
    }
    return text;
}
}

//----------------------------------------------------------------------------------------------------------------------
// Finding
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("findNext moves from match to match and wraps around")
{
    const std::string text = "one two one";
    const FindOptions options = buildPlainOptions("one");

    checkFound(SearchEngine::findNext(text, 0, options), 0, 3);
    checkFound(SearchEngine::findNext(text, 3, options), 8, 11);
    checkFound(SearchEngine::findNext(text, 11, options), 0, 3);
    CHECK(SearchEngine::findNext(text, 0, buildPlainOptions("three")).status == SearchStatus::NOT_FOUND);
}

TEST_CASE("findPrevious moves back from match to match and wraps around")
{
    const std::string text = "one two one";
    const FindOptions options = buildPlainOptions("one");

    checkFound(SearchEngine::findPrevious(text, 11, options), 8, 11);
    checkFound(SearchEngine::findPrevious(text, 8, options), 0, 3);
    checkFound(SearchEngine::findPrevious(text, 0, options), 8, 11);
}

TEST_CASE("plain text is taken literally")
{
    const std::string text = "axb a.b (x) \\d";

    checkFound(SearchEngine::findNext(text, 0, buildPlainOptions("a.b")), 4, 7);
    checkFound(SearchEngine::findNext(text, 0, buildPlainOptions("(x)")), 8, 11);
    checkFound(SearchEngine::findNext(text, 0, buildPlainOptions("\\d")), 12, 14);
}

TEST_CASE("Match Case and Whole Words narrow the search")
{
    FindOptions options = buildPlainOptions("one");
    checkFound(SearchEngine::findNext("One one", 0, options), 0, 3);
    options.useMatchCase = true;
    checkFound(SearchEngine::findNext("One one", 0, options), 4, 7);

    options = buildPlainOptions("cat");
    options.useWholeWords = true;
    checkFound(SearchEngine::findNext("concatenate cat", 0, options), 12, 15);

    // Letters outside ASCII are parts of words.
    options = buildPlainOptions("caf");
    options.useWholeWords = true;
    checkFound(SearchEngine::findNext("caf\xC3\xA9 caf", 0, options), 6, 9);

    options = buildRegexOptions("c\\w+");
    options.useWholeWords = true;
    checkFound(SearchEngine::findNext("concatenate cat", 1, options), 12, 15);
}

TEST_CASE("ignoring case works outside ASCII")
{
    checkFound(SearchEngine::findNext("\xC3\x89TOILE", 0, buildPlainOptions("\xC3\xA9toile")), 0, 7);
}

TEST_CASE("an invalid pattern comes back with PCRE2's description")
{
    const SearchResult result = SearchEngine::findNext("text", 0, buildRegexOptions("(unclosed"));
    CHECK(result.status == SearchStatus::INVALID_PATTERN);
    CHECK_FALSE(result.patternError.empty());
}

TEST_CASE("a pattern that backtracks too much is too complex")
{
    const std::string text = std::string(40, 'a') + "cb";
    CHECK(SearchEngine::findNext(text, 0, buildRegexOptions("(a+)+b")).status == SearchStatus::TOO_COMPLEX);
}

TEST_CASE("text that isn't valid UTF-8 is searched around the bad bytes")
{
    const std::string text = "caf\xE9 cafe";
    checkFound(SearchEngine::findNext(text, 0, buildRegexOptions("caf.")), 5, 9);
}

TEST_CASE("a match can span lines")
{
    checkFound(SearchEngine::findNext("one\ntwo", 0, buildRegexOptions("e\\s+t")), 2, 5);
}

//----------------------------------------------------------------------------------------------------------------------
// Empty matches
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("findNext passes over an empty match where it starts")
{
    const std::string text = "a\nb";
    const FindOptions options = buildRegexOptions("^");

    checkFound(SearchEngine::findNext(text, 0, options), 2, 2);
    checkFound(SearchEngine::findNext(text, 2, options), 0, 0);
}

TEST_CASE("findPrevious steps back through empty matches")
{
    const FindOptions lineStart = buildRegexOptions("^");
    checkFound(SearchEngine::findPrevious("a\nb\nc", 4, lineStart), 2, 2);
    checkFound(SearchEngine::findPrevious("a\nb\nc", 2, lineStart), 0, 0);
    checkFound(SearchEngine::findPrevious("a\nb\nc", 0, lineStart), 4, 4);

    // Wrapping around reaches the empty last line.
    checkFound(SearchEngine::findPrevious("a\n", 0, lineStart), 2, 2);

    const FindOptions lineEnd = buildRegexOptions("$");
    checkFound(SearchEngine::findPrevious("ab\ncd", 5, lineEnd), 2, 2);
    checkFound(SearchEngine::findPrevious("ab\ncd", 2, lineEnd), 5, 5);

    checkFound(SearchEngine::findPrevious("aaxx", 4, buildRegexOptions("x*")), 2, 4);
}

TEST_CASE("no match starts or ends between the CR and LF of a CRLF")
{
    const std::string text = "a\r\nb";

    checkFound(SearchEngine::findNext(text, 1, buildRegexOptions("$")), 4, 4);
    checkFound(SearchEngine::findPrevious(text, 4, buildRegexOptions("^")), 3, 3);
    checkFound(SearchEngine::findNext(text, 0, buildRegexOptions("\\R")), 1, 3);
    CHECK(SearchEngine::findNext(text, 0, buildRegexOptions("\\n")).status == SearchStatus::NOT_FOUND);
}

TEST_CASE("findPrevious finds whole matches, not their ends")
{
    const FindOptions digits = buildRegexOptions("\\d+");
    checkFound(SearchEngine::findPrevious("ab 123 45", 9, digits), 7, 9);
    checkFound(SearchEngine::findPrevious("ab 123 45", 7, digits), 3, 6);

    // The match starts more lines back than the first window reaches.
    std::string text = "z";
    for(int line = 0; line < 3000; ++line)
    {
        text += "y\n";
    }
    text += "y>";
    checkFound(SearchEngine::findPrevious(text, text.size(), buildRegexOptions("[yz\\n]+>")), 0, text.size());
}

//----------------------------------------------------------------------------------------------------------------------
// Replacing
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("findReplacement replaces only a selection that is the match there")
{
    const FindOptions swap = buildRegexOptions("(\\w+)=(\\w+)", "\\2=\\1");

    const ReplaceResult result = SearchEngine::findReplacement("key=value", 0, 9, swap);
    REQUIRE(result.status == SearchStatus::FOUND);
    REQUIRE(result.replacements.size() == 1);
    CHECK(result.replacements[0].text == "value=key");

    CHECK(SearchEngine::findReplacement("key=value", 0, 3, swap).status == SearchStatus::NOT_FOUND);
}

TEST_CASE("findReplacement sees the text around the selection")
{
    CHECK(SearchEngine::findReplacement("foobar", 0, 3, buildRegexOptions("foo(?=bar)")).status == SearchStatus::FOUND);
    CHECK(SearchEngine::findReplacement("a\nb", 2, 2, buildRegexOptions("^")).status == SearchStatus::FOUND);

    // findNext() selects "foo" here, passing over the empty match before it.
    CHECK(SearchEngine::findReplacement("foo", 0, 3, buildRegexOptions("|foo")).status == SearchStatus::FOUND);
}

TEST_CASE("replacements fill in groups and escapes")
{
    struct Case
    {
        const char* replacement;
        std::string expected;
    };

    const std::vector<Case> cases = {
        { "[\\0]", "[ab]" }, { "\\2\\1", "ba" }, { "\\9", "" },        { R"(\n\r\t)", "\n\r\t" },
        { "\\\\1", "\\1" },  { "\\q", "\\q" },   { "end\\", "end\\" },
    };

    for(const Case& testCase : cases)
    {
        INFO(testCase.replacement);
        CHECK(replaceAll("ab", buildRegexOptions("(a)(b)", testCase.replacement)) == testCase.expected);
    }

    FindOptions plain = buildPlainOptions("ab");
    plain.replacement = "\\1\\n";
    CHECK(replaceAll("ab", plain) == "\\1\\n");
}

TEST_CASE("more than nine groups work, and \\1 to \\9 reach the first nine")
{
    CHECK(replaceAll("abcdefghijk", buildRegexOptions("(a)(b)(c)(d)(e)(f)(g)(h)(i)(j)(k)", "\\9\\1")) == "ia");
}

TEST_CASE("Replace All replaces every match")
{
    CHECK(replaceAll("foo=1\nbar=2\n", buildRegexOptions("(\\w+)=(\\d)", "\\2=\\1")) == "1=foo\n2=bar\n");
    CHECK(replaceAll("one two one", buildPlainOptions("one")) == " two ");
    CHECK(SearchEngine::listReplacements("text", buildPlainOptions("none")).status == SearchStatus::NOT_FOUND);
}

TEST_CASE("Replace All handles empty matches on every kind of line ending")
{
    struct Case
    {
        std::string text;
        const char* pattern;
        const char* replacement;
        std::string expected;
    };

    const std::vector<Case> cases = {
        { "a\n\nb\n", "^", "> ", "> a\n> \n> b\n> " },
        { "a\r\n\r\nb", "^", "> ", "> a\r\n> \r\n> b" },
        { "a\rb", "^", "> ", "> a\r> b" },
        { "", "^", "> ", "> " },
        { "a\nb", "$", ";", "a;\nb;" },
        { "a\r\nb", "$", ";", "a;\r\nb;" },
        { "a\n", "$", ";", "a;\n;" },
        { "xx a", "x*", "-", "-- -a-" },
        { "", "x*", "-", "-" },
    };

    for(const Case& testCase : cases)
    {
        INFO(testCase.pattern);
        INFO(testCase.text);
        CHECK(replaceAll(testCase.text, buildRegexOptions(testCase.pattern, testCase.replacement)) ==
              testCase.expected);
    }
}

//----------------------------------------------------------------------------------------------------------------------
