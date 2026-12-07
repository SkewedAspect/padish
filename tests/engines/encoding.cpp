//----------------------------------------------------------------------------------------------------------------------
// Encoding Engine Tests
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <doctest/doctest.h>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Engines
#include "engines/encoding.h"
#include "engines/lineEnding.h"

//----------------------------------------------------------------------------------------------------------------------

// The s suffix makes a std::string that keeps embedded NUL bytes, which UTF-16 is full of; a plain literal stops at the
// first one. Literals are also split after a \x escape ("\xE9" "abc") because \x takes every hex digit that follows it.
using namespace std::string_literals;

namespace
{
struct FileCase
{
    std::string name;
    std::string bytes;
    Encoding encoding;
};

// What toUTF8() gives with its usual limit, which these bytes never reach.
DecodeResult decode(const std::string& bytes, std::optional<Encoding> encoding = std::nullopt)
{
    std::optional<DecodeResult> decoded = EncodingEngine::toUTF8(bytes, encoding);
    REQUIRE(decoded.has_value());
    return std::move(*decoded);
}

std::string roundTrip(const std::string& bytes)
{
    DecodeResult decoded = decode(bytes);
    return EncodingEngine::fromUTF8(std::move(decoded.text), decoded.encoding).bytes;
}

void checkRoundTrips(const std::vector<FileCase>& files)
{
    for(const FileCase& file : files)
    {
        INFO(file.name);
        CHECK(decode(file.bytes).encoding == file.encoding);
        CHECK(roundTrip(file.bytes) == file.bytes);
    }
}

// Every Latin-1 character is below U+0100, so in UTF-16 it is its own byte next to a zero byte.
std::string widenLatin1(const std::string& latin1, Encoding encoding)
{
    const bool bigEndian = encoding == Encoding::UTF16BE_BOM;
    std::string bytes = bigEndian ? "\xFE\xFF"s : "\xFF\xFE"s;
    for(const char character : latin1)
    {
        bytes += bigEndian ? "\0"s + character : character + "\0"s;
    }
    return bytes;
}

// The pattern with each ? as U+FFFD, which UTF-8 writes as EF BF BD.
std::string withReplacements(std::string_view pattern)
{
    std::string text;
    for(const char character : pattern)
    {
        if(character == '?')
        {
            text += "\xEF\xBF\xBD";
        }
        else
        {
            text += character;
        }
    }
    return text;
}
}

//----------------------------------------------------------------------------------------------------------------------
// Detection and conversion
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("toUTF8 detects each encoding and converts it to UTF-8, and fromUTF8 converts it back")
{
    struct Case
    {
        std::string name;
        std::string bytes;
        Encoding encoding;
        std::string text;
    };

    const std::vector<Case> cases = {
        { "UTF-8", "caf\xC3\xA9"s, Encoding::UTF8, "caf\xC3\xA9"s },
        { "UTF-8 with BOM", "\xEF\xBB\xBF" "caf\xC3\xA9"s, Encoding::UTF8_BOM, "caf\xC3\xA9"s },
        { "UTF-16 LE", "\xFF\xFE" "c\0a\0f\0\xE9\0"s, Encoding::UTF16LE_BOM, "caf\xC3\xA9"s },
        { "UTF-16 BE", "\xFE\xFF" "\0c\0a\0f\0\xE9"s, Encoding::UTF16BE_BOM, "caf\xC3\xA9"s },
        { "UTF-16 LE surrogate pair", "\xFF\xFE" "\x3D\xD8\x00\xDE"s, Encoding::UTF16LE_BOM, "\xF0\x9F\x98\x80"s },
        { "UTF-16 BE surrogate pair", "\xFE\xFF" "\xD8\x3D\xDE\x00"s, Encoding::UTF16BE_BOM, "\xF0\x9F\x98\x80"s },
        { "Windows-1252", "caf\xE9"s, Encoding::WINDOWS_1252, "caf\xC3\xA9"s },
        { "Windows-1252 quotes", "\x93quoted\x94"s, Encoding::WINDOWS_1252, "\xE2\x80\x9Cquoted\xE2\x80\x9D"s },
    };

    for(const Case& testCase : cases)
    {
        INFO(testCase.name);
        const DecodeResult decoded = decode(testCase.bytes);
        CHECK(decoded.encoding == testCase.encoding);
        CHECK(decoded.text == testCase.text);
        CHECK(roundTrip(testCase.bytes) == testCase.bytes);
    }
}

TEST_CASE("every encoding round-trips with every kind of line ending")
{
    struct LineEndingCase
    {
        std::string name;
        std::string first;
        std::string second;
        LineEnding lineEnding;
    };

    const std::vector<LineEndingCase> lineEndingCases = {
        { "LF", "\n", "\n", LineEnding::LF }, { "CRLF", "\r\n", "\r\n", LineEnding::CRLF },
        { "CR", "\r", "\r", LineEnding::CR }, { "mixed", "\r\n", "\n", LineEnding::MIXED },
        { "none", "", "", LineEnding::NONE },
    };

    for(const LineEndingCase& lineEndingCase : lineEndingCases)
    {
        const std::string latin1 = "one" + lineEndingCase.first + "caf\xE9" + lineEndingCase.second + "three";
        const std::string utf8 = "one" + lineEndingCase.first + "caf\xC3\xA9" + lineEndingCase.second + "three";
        const std::vector<FileCase> files = {
            { "UTF-8", utf8, Encoding::UTF8 },
            { "UTF-8 with BOM", "\xEF\xBB\xBF" + utf8, Encoding::UTF8_BOM },
            { "UTF-16 LE", widenLatin1(latin1, Encoding::UTF16LE_BOM), Encoding::UTF16LE_BOM },
            { "UTF-16 BE", widenLatin1(latin1, Encoding::UTF16BE_BOM), Encoding::UTF16BE_BOM },
            { "Windows-1252", latin1, Encoding::WINDOWS_1252 },
        };

        for(const FileCase& file : files)
        {
            INFO(file.name, " with ", lineEndingCase.name, " line endings");
            const DecodeResult decoded = decode(file.bytes);
            CHECK(decoded.encoding == file.encoding);
            CHECK(decoded.text == utf8);
            CHECK(LineEndingEngine::detect(decoded.text) == lineEndingCase.lineEnding);
            CHECK(roundTrip(file.bytes) == file.bytes);
        }
    }
}

TEST_CASE("an empty file is UTF-8 and round-trips")
{
    const DecodeResult decoded = decode("");
    CHECK(decoded.encoding == Encoding::UTF8);
    CHECK(decoded.text.empty());
    CHECK(roundTrip("").empty());
}

TEST_CASE("a file holding only a BOM keeps its encoding and round-trips")
{
    const std::vector<FileCase> files = {
        { "UTF-8 BOM", "\xEF\xBB\xBF"s, Encoding::UTF8_BOM },
        { "UTF-16 LE BOM", "\xFF\xFE"s, Encoding::UTF16LE_BOM },
        { "UTF-16 BE BOM", "\xFE\xFF"s, Encoding::UTF16BE_BOM },
    };

    checkRoundTrips(files);
    for(const FileCase& file : files)
    {
        INFO(file.name);
        CHECK(decode(file.bytes).text.empty());
    }
}

TEST_CASE("UTF-8 at the edges of its valid ranges is UTF-8")
{
    checkRoundTrips({
        { "U+0080", "\xC2\x80"s, Encoding::UTF8 },
        { "U+0800", "\xE0\xA0\x80"s, Encoding::UTF8 },
        { "U+D7FF", "\xED\x9F\xBF"s, Encoding::UTF8 },
        { "U+E000", "\xEE\x80\x80"s, Encoding::UTF8 },
        { "U+10000", "\xF0\x90\x80\x80"s, Encoding::UTF8 },
        { "U+10FFFF", "\xF4\x8F\xBF\xBF"s, Encoding::UTF8 },
    });
}

TEST_CASE("UTF-16 without a BOM is read as UTF-8 when it can be, and round-trips either way")
{
    checkRoundTrips({
        { "ASCII text", "c\0a\0f\0"s, Encoding::UTF8 },
        { "non-ASCII text", "c\0a\0f\0\xE9\0"s, Encoding::WINDOWS_1252 },
    });
}

TEST_CASE("NUL bytes survive the conversion")
{
    CHECK(decode("one\0two"s).text == "one\0two"s);
    CHECK(decode("\xFF\xFE" "a\0\0\0b\0"s).text == "a\0b"s);
    checkRoundTrips({
        { "UTF-8", "one\0two"s, Encoding::UTF8 },
        { "UTF-16 LE", "\xFF\xFE" "a\0\0\0b\0"s, Encoding::UTF16LE_BOM },
    });
}

//----------------------------------------------------------------------------------------------------------------------
// Fallback to Windows-1252
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("invalid UTF-8 falls back to Windows-1252 and round-trips")
{
    checkRoundTrips({
        { "lone continuation byte", "a\x80" "b"s, Encoding::WINDOWS_1252 },
        { "overlong two-byte form", "\xC0\xAF"s, Encoding::WINDOWS_1252 },
        { "overlong three-byte form", "\xE0\x80\xAF"s, Encoding::WINDOWS_1252 },
        { "surrogate written as UTF-8", "\xED\xA0\x80"s, Encoding::WINDOWS_1252 },
        { "past U+10FFFF", "\xF4\x90\x80\x80"s, Encoding::WINDOWS_1252 },
        { "invalid lead byte", "\xF5\x80\x80\x80"s, Encoding::WINDOWS_1252 },
        { "truncated sequence", "\xE2\x82"s, Encoding::WINDOWS_1252 },
        { "UTF-8 BOM followed by invalid UTF-8", "\xEF\xBB\xBF" "\xC0\xAF"s, Encoding::WINDOWS_1252 },
    });

    // The BOM's three bytes stay in the text as the Windows-1252 characters they are.
    CHECK(decode("\xEF\xBB\xBF" "\xC0\xAF"s).text == "\xC3\xAF\xC2\xBB\xC2\xBF\xC3\x80\xC2\xAF"s);
}

TEST_CASE("malformed UTF-16 falls back to Windows-1252 and round-trips")
{
    checkRoundTrips({
        { "odd byte count", "\xFF\xFE" "c\0a"s, Encoding::WINDOWS_1252 },
        { "odd byte count, big-endian", "\xFE\xFF" "\0c\0"s, Encoding::WINDOWS_1252 },
        { "high surrogate without its pair", "\xFF\xFE" "\x3D\xD8" "c\0"s, Encoding::WINDOWS_1252 },
        { "low surrogate on its own", "\xFF\xFE" "\x00\xDE" "c\0"s, Encoding::WINDOWS_1252 },
        { "high surrogate at the end", "\xFF\xFE" "c\0\x3D\xD8"s, Encoding::WINDOWS_1252 },
    });
}

TEST_CASE("every byte converts through Windows-1252 and back")
{
    std::string allBytes;
    for(int value = 0; value < 256; ++value)
    {
        allBytes += static_cast<char>(value);
    }
    CHECK(decode(allBytes).encoding == Encoding::WINDOWS_1252);
    CHECK(roundTrip(allBytes) == allBytes);

    struct ByteCase
    {
        std::string byte;
        std::string text;
    };

    // 0x81, 0x8D, 0x8F, 0x90 and 0x9D have no Windows-1252 character, so they read as the C1 control of the same value.
    const std::vector<ByteCase> cases = {
        { "\x80"s, "\xE2\x82\xAC"s }, { "\x81"s, "\xC2\x81"s }, { "\x8D"s, "\xC2\x8D"s },
        { "\x8F"s, "\xC2\x8F"s },     { "\x90"s, "\xC2\x90"s }, { "\x9D"s, "\xC2\x9D"s },
        { "\x9F"s, "\xC5\xB8"s },     { "\xA0"s, "\xC2\xA0"s }, { "\xFF"s, "\xC3\xBF"s },
    };

    for(const ByteCase& testCase : cases)
    {
        INFO(testCase.text);
        CHECK(decode(testCase.byte).text == testCase.text);
    }
}

//----------------------------------------------------------------------------------------------------------------------
// Conversion failures
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("fromUTF8 reports the first character Windows-1252 has no byte for")
{
    const EncodeResult arrow = EncodingEngine::fromUTF8("a\xE2\x86\x92" "b"s, Encoding::WINDOWS_1252);
    REQUIRE(arrow.unencodable.has_value());
    CHECK(arrow.unencodable->offset == 1);
    CHECK(arrow.unencodable->codePoint == U'→');
    CHECK(arrow.bytes.empty());

    // U+0080 is a C1 control, but Windows-1252 puts the euro sign at byte 0x80.
    const EncodeResult control = EncodingEngine::fromUTF8("\xC2\x80"s, Encoding::WINDOWS_1252);
    REQUIRE(control.unencodable.has_value());
    CHECK(control.unencodable->codePoint == U'\u0080');

    const EncodeResult undefinedByte = EncodingEngine::fromUTF8("\xC2\x81"s, Encoding::WINDOWS_1252);
    CHECK_FALSE(undefinedByte.unencodable.has_value());
    CHECK(undefinedByte.bytes == "\x81"s);

    const EncodeResult utf16 = EncodingEngine::fromUTF8("a\xE2\x86\x92" "b"s, Encoding::UTF16LE_BOM);
    CHECK_FALSE(utf16.unencodable.has_value());
    CHECK(utf16.bytes == "\xFF\xFE" "a\0\x92\x21" "b\0"s);
}

TEST_CASE("findUnencodable finds what fromUTF8 would fail on, for every encoding")
{
    const std::vector<std::string> texts = {
        "plain ASCII"s,
        "a\xE2\x86\x92" "b"s,
        "\xC2\x80"s,
        "\xC2\x81"s,
        "ab\xC0\xAF"s,
        "caf\xC3\xA9 \xF0\x9F\x98\x80"s,
        ""s,
    };
    for(const std::string& text : texts)
    {
        for(const Encoding encoding : {
                Encoding::UTF8,
                Encoding::UTF8_BOM,
                Encoding::UTF16LE_BOM,
                Encoding::UTF16BE_BOM,
                Encoding::WINDOWS_1252,
            })
        {
            INFO(text, " as ", static_cast<int>(encoding));
            const std::optional<UnencodableCharacter> expected = EncodingEngine::fromUTF8(text, encoding).unencodable;
            const std::optional<UnencodableCharacter> found = EncodingEngine::findUnencodable(text, encoding);
            REQUIRE(found.has_value() == expected.has_value());
            if(found)
            {
                CHECK(found->offset == expected->offset);
                CHECK(found->codePoint == expected->codePoint);
            }
        }
    }
}

TEST_CASE("fromUTF8 passes invalid UTF-8 through to UTF-8 and rejects it for the other encodings")
{
    CHECK(EncodingEngine::fromUTF8("ab\xC0\xAF"s, Encoding::UTF8).bytes == "ab\xC0\xAF"s);

    for(const Encoding encoding : {
            Encoding::UTF16LE_BOM,
            Encoding::UTF16BE_BOM,
            Encoding::WINDOWS_1252,
        })
    {
        const EncodeResult result = EncodingEngine::fromUTF8("ab\xC0\xAF"s, encoding);
        REQUIRE(result.unencodable.has_value());
        CHECK(result.unencodable->offset == 2);
        CHECK(result.unencodable->codePoint == U'�');
        CHECK(result.bytes.empty());
    }
}

//----------------------------------------------------------------------------------------------------------------------
// Reading as a chosen encoding
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("toUTF8 with an encoding reads well-formed bytes in the chosen encoding, and fromUTF8 gives them back")
{
    const std::string text = "caf\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x98\x80\r\nend";
    for(const Encoding encoding : { Encoding::UTF8, Encoding::UTF8_BOM, Encoding::UTF16LE_BOM, Encoding::UTF16BE_BOM })
    {
        INFO(static_cast<int>(encoding));
        const std::string bytes = EncodingEngine::fromUTF8(text, encoding).bytes;
        const DecodeResult decoded = decode(bytes, encoding);
        CHECK(decoded.text == text);
        CHECK_FALSE(decoded.unreadable);
        CHECK(EncodingEngine::fromUTF8(decoded.text, encoding).bytes == bytes);
    }
}

TEST_CASE("toUTF8 with an encoding reads nothing as nothing in every encoding")
{
    for(const Encoding encoding : {
            Encoding::UTF8,
            Encoding::UTF8_BOM,
            Encoding::UTF16LE_BOM,
            Encoding::UTF16BE_BOM,
            Encoding::WINDOWS_1252,
        })
    {
        INFO(static_cast<int>(encoding));
        const DecodeResult decoded = decode("", encoding);
        CHECK(decoded.text.empty());
        CHECK_FALSE(decoded.unreadable);
    }
}

TEST_CASE("toUTF8 with an encoding drops the chosen encoding's BOM, and reads the bytes without one")
{
    CHECK(decode("\xEF\xBB\xBF" "abc", Encoding::UTF8).text == "abc");
    CHECK(decode("\xEF\xBB\xBF" "abc", Encoding::UTF8_BOM).text == "abc");
    CHECK(decode("abc", Encoding::UTF8_BOM).text == "abc");
    CHECK(decode("\xFF\xFE" "a\0b\0"s, Encoding::UTF16LE_BOM).text == "ab");
    CHECK(decode("a\0b\0"s, Encoding::UTF16LE_BOM).text == "ab");
    CHECK(decode("\xFE\xFF" "\0a\0b"s, Encoding::UTF16BE_BOM).text == "ab");
    CHECK(decode("\0a\0b"s, Encoding::UTF16BE_BOM).text == "ab");

    // Another encoding's BOM is text: FF FE read big-endian is U+FFFE, which UTF-8 can hold.
    CHECK(decode("\xFF\xFE" "\0a"s, Encoding::UTF16BE_BOM).text == "\xEF\xBF\xBE" "a");
}

TEST_CASE("toUTF8 with an encoding reads either UTF-8 the same, and says whether the bytes had UTF-8's BOM")
{
    for(const Encoding encoding : { Encoding::UTF8, Encoding::UTF8_BOM })
    {
        INFO(static_cast<int>(encoding));
        CHECK(decode("\xEF\xBB\xBF" "abc", encoding).encoding == Encoding::UTF8_BOM);
        CHECK(decode("abc", encoding).encoding == Encoding::UTF8);
        CHECK(decode("\xEF\xBB\xBF" "a\x80", encoding).encoding == Encoding::UTF8_BOM);
        CHECK(decode("", encoding).encoding == Encoding::UTF8);
    }
}

TEST_CASE("toUTF8 with an encoding gives UTF-16 and Windows-1252 as they were chosen, with a BOM or without")
{
    for(const Encoding encoding : {
            Encoding::UTF16LE_BOM,
            Encoding::UTF16BE_BOM,
            Encoding::WINDOWS_1252,
        })
    {
        INFO(static_cast<int>(encoding));
        CHECK(decode("ab", encoding).encoding == encoding);
        CHECK(decode("\xEF\xBB\xBF" "ab", encoding).encoding == encoding);
    }
}

TEST_CASE("toUTF8 with an encoding reads every byte as Windows-1252, even UTF-8 and a BOM")
{
    const DecodeResult decoded = decode("\xEF\xBB\xBF" "caf\xC3\xA9 \x80", Encoding::WINDOWS_1252);
    CHECK(decoded.text == "\xC3\xAF\xC2\xBB\xC2\xBF" "caf\xC3\x83\xC2\xA9 \xE2\x82\xAC");
    CHECK_FALSE(decoded.unreadable);

    std::string everyByte;
    for(int value = 0; value < 256; ++value)
    {
        everyByte += static_cast<char>(value);
    }
    const DecodeResult all = decode(everyByte, Encoding::WINDOWS_1252);
    CHECK_FALSE(all.unreadable);
    CHECK(EncodingEngine::fromUTF8(all.text, Encoding::WINDOWS_1252).bytes == everyByte);
}

TEST_CASE("toUTF8 with an encoding replaces a stray byte in UTF-8 and says where it is")
{
    for(const Encoding encoding : { Encoding::UTF8, Encoding::UTF8_BOM })
    {
        INFO(static_cast<int>(encoding));
        const DecodeResult decoded = decode("caf\xE9 au lait \xC3\xA9", encoding);
        CHECK(decoded.text == "caf\xEF\xBF\xBD au lait \xC3\xA9");
        REQUIRE(decoded.unreadable);
        CHECK(decoded.unreadable->count == 1);
        CHECK(decoded.unreadable->firstOffset == 3);
    }
}

TEST_CASE("toUTF8 with an encoding replaces each of Unicode's maximal subparts of bad UTF-8 with one U+FFFD")
{
    // E2 82 starts the euro sign but stops short: one. C0 AF is an overlong slash, and C0 never starts a sequence:
    // two. ED A0 80 is a surrogate, which ED's second byte can't reach: three. F4 90 is past U+10FFFF: two. A
    // sequence cut short by the end: one.
    const DecodeResult decoded =
        decode("a\xE2\x82z\xC0\xAF" "b\xED\xA0\x80" "c\xF4\x90" "d\xF0\x9F\x98", Encoding::UTF8);
    CHECK(decoded.text == withReplacements("a?z??b???c??d?"));
    REQUIRE(decoded.unreadable);
    CHECK(decoded.unreadable->count == 9);
    CHECK(decoded.unreadable->firstOffset == 1);
}

TEST_CASE("toUTF8 with an encoding replaces a lone surrogate and an odd last byte in UTF-16")
{
    // A high surrogate followed by a letter, a low surrogate alone, then a pair that makes U+1F600.
    const DecodeResult little =
        decode("\xFF\xFE" "a\0\x3D\xD8" "b\0\x00\xDE" "c\0\x3D\xD8\x00\xDE"s, Encoding::UTF16LE_BOM);
    CHECK(little.text == withReplacements("a?b?c\xF0\x9F\x98\x80"));
    REQUIRE(little.unreadable);
    CHECK(little.unreadable->count == 2);
    CHECK(little.unreadable->firstOffset == 1);

    // A high surrogate at the very end, then a byte left over.
    const DecodeResult big = decode("\xFE\xFF" "\0a\xD8\x3D" "b"s, Encoding::UTF16BE_BOM);
    CHECK(big.text == withReplacements("a??"));
    REQUIRE(big.unreadable);
    CHECK(big.unreadable->count == 2);
    CHECK(big.unreadable->firstOffset == 1);
}

TEST_CASE("toUTF8 with an encoding gives the first replacement's place in the UTF-8 text, not in the file's bytes")
{
    // é is 2 bytes of UTF-16 and 2 of UTF-8; the euro sign 2 and 3.
    const DecodeResult decoded = decode("\xFF\xFE" "\xE9\0\xAC\x20\x00\xDC"s, Encoding::UTF16LE_BOM);
    REQUIRE(decoded.unreadable);
    CHECK(decoded.unreadable->firstOffset == 5);
}

TEST_CASE("toUTF8 gives nothing for text longer than its limit, however much the bytes grow")
{
    struct Case
    {
        std::string name;
        std::string bytes;
        std::optional<Encoding> encoding;

        // The text's length, and so the smallest limit it fits.
        std::size_t length;
    };
    const std::vector<Case> cases = {
        { "UTF-8", "abc", std::nullopt, 3 },
        { "UTF-8 with a BOM", "\xEF\xBB\xBF" "abc", std::nullopt, 3 },
        { "detected Windows-1252, three bytes for each", std::string(10, '\x80'), std::nullopt, 30 },
        { "chosen Windows-1252", std::string(10, '\x80'), Encoding::WINDOWS_1252, 30 },
        { "UTF-16's euro signs, three bytes for two", "\xFF\xFE" "\xAC\x20\xAC\x20\xAC\x20"s, std::nullopt, 9 },
        { "chosen UTF-16", "\xAC\x20\xAC\x20\xAC\x20"s, Encoding::UTF16LE_BOM, 9 },
        { "bad UTF-8 before good", "\x80" "abcd", Encoding::UTF8, 7 },
        { "good UTF-8 before bad", "abcd" "\x80", Encoding::UTF8, 7 },
        { "only bad UTF-8", std::string(10, '\x80'), Encoding::UTF8, 30 },
    };
    for(const Case& testCase : cases)
    {
        INFO(testCase.name);
        CHECK_FALSE(EncodingEngine::toUTF8(testCase.bytes, testCase.encoding, testCase.length - 1).has_value());
        const std::optional<DecodeResult> decoded =
            EncodingEngine::toUTF8(testCase.bytes, testCase.encoding, testCase.length);
        REQUIRE(decoded.has_value());
        CHECK(decoded->text.size() == testCase.length);
    }
}

//----------------------------------------------------------------------------------------------------------------------
