//----------------------------------------------------------------------------------------------------------------------
// Encoding Engine
//----------------------------------------------------------------------------------------------------------------------

#include <array>
#include <string_view>
#include <utility>

// Engines
#include "engines/encoding.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
constexpr std::string_view UTF8_BOM_BYTES = "\xEF\xBB\xBF";
constexpr std::string_view UTF16LE_BOM_BYTES = "\xFF\xFE";
constexpr std::string_view UTF16BE_BOM_BYTES = "\xFE\xFF";

constexpr char32_t REPLACEMENT_CHARACTER = 0xFFFD;

// Windows-1252 matches Latin-1, and so Unicode, everywhere except bytes 0x80 to 0x9F. The five bytes it leaves
// undefined (0x81, 0x8D, 0x8F, 0x90, 0x9D) map to the C1 control of the same value, so every byte has a character
// and converts back.
// clang-format off
constexpr std::array<char32_t, 32> WINDOWS_1252_80_TO_9F = {
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
};
// clang-format on

bool hasPrefix(const std::string& bytes, std::string_view prefix)
{
    return bytes.compare(0, prefix.size(), prefix) == 0;
}

//----------------------------------------------------------------------------------------------------------------------
// UTF-8
//
// UTF-8 splits a code point's bits across a lead byte and up to three continuation bytes, each carrying six bits.
//----------------------------------------------------------------------------------------------------------------------

struct UTF8Lead
{
    std::size_t length = 0;
    unsigned char secondMin = 0;
    unsigned char secondMax = 0;
};

// Unicode's table of well-formed UTF-8 (Table 3-7). The lead byte sets the sequence length, and the narrower ranges
// for the second byte rule out overlong forms (E0, F0), surrogates (ED) and code points past U+10FFFF (F4).
UTF8Lead getUTF8Lead(unsigned char lead)
{
    if(lead >= 0xC2 && lead <= 0xDF)
    {
        return { 2, 0x80, 0xBF };
    }
    if(lead == 0xE0)
    {
        return { 3, 0xA0, 0xBF };
    }
    if(lead >= 0xE1 && lead <= 0xEC)
    {
        return { 3, 0x80, 0xBF };
    }
    if(lead == 0xED)
    {
        return { 3, 0x80, 0x9F };
    }
    if(lead >= 0xEE && lead <= 0xEF)
    {
        return { 3, 0x80, 0xBF };
    }
    if(lead == 0xF0)
    {
        return { 4, 0x90, 0xBF };
    }
    if(lead >= 0xF1 && lead <= 0xF3)
    {
        return { 4, 0x80, 0xBF };
    }
    if(lead == 0xF4)
    {
        return { 4, 0x80, 0x8F };
    }
    return {};
}

struct UTF8Sequence
{
    char32_t codePoint = 0;

    // 0 when the bytes aren't a well-formed sequence.
    std::size_t length = 0;
};

UTF8Sequence readUTF8(const std::string& text, std::size_t offset)
{
    const auto lead = static_cast<unsigned char>(text[offset]);
    if(lead < 0x80)
    {
        return { lead, 1 };
    }

    const UTF8Lead leadInfo = getUTF8Lead(lead);
    if(leadInfo.length == 0 || offset + leadInfo.length > text.size())
    {
        return {};
    }

    const auto second = static_cast<unsigned char>(text[offset + 1]);
    if(second < leadInfo.secondMin || second > leadInfo.secondMax)
    {
        return {};
    }

    // The lead byte of a 2, 3 or 4-byte sequence carries the code point's top 5, 4 or 3 bits.
    char32_t codePoint = lead & (0xFFU >> (leadInfo.length + 1));
    for(std::size_t index = 1; index < leadInfo.length; ++index)
    {
        const auto byte = static_cast<unsigned char>(text[offset + index]);
        if(byte < 0x80 || byte > 0xBF)
        {
            return {};
        }
        codePoint = (codePoint << 6U) | (byte & 0x3FU);
    }
    return { codePoint, leadInfo.length };
}

void appendUTF8(std::string& text, char32_t codePoint)
{
    if(codePoint < 0x80)
    {
        text += static_cast<char>(codePoint);
    }
    else if(codePoint < 0x800)
    {
        text += static_cast<char>(0xC0U | (codePoint >> 6U));
        text += static_cast<char>(0x80U | (codePoint & 0x3FU));
    }
    else if(codePoint < 0x10000)
    {
        text += static_cast<char>(0xE0U | (codePoint >> 12U));
        text += static_cast<char>(0x80U | ((codePoint >> 6U) & 0x3FU));
        text += static_cast<char>(0x80U | (codePoint & 0x3FU));
    }
    else
    {
        text += static_cast<char>(0xF0U | (codePoint >> 18U));
        text += static_cast<char>(0x80U | ((codePoint >> 12U) & 0x3FU));
        text += static_cast<char>(0x80U | ((codePoint >> 6U) & 0x3FU));
        text += static_cast<char>(0x80U | (codePoint & 0x3FU));
    }
}

bool isUTF8(const std::string& bytes, std::size_t start)
{
    std::size_t offset = start;
    while(offset < bytes.size())
    {
        const UTF8Sequence sequence = readUTF8(bytes, offset);
        if(sequence.length == 0)
        {
            return false;
        }
        offset += sequence.length;
    }
    return true;
}

EncodeResult buildUnencodableResult(std::size_t offset, char32_t codePoint)
{
    EncodeResult result;
    result.unencodable = UnencodableCharacter{ offset, codePoint };
    return result;
}

//----------------------------------------------------------------------------------------------------------------------
// UTF-16
//----------------------------------------------------------------------------------------------------------------------

char32_t readUTF16Unit(const std::string& bytes, std::size_t offset, bool bigEndian)
{
    const char32_t first = static_cast<unsigned char>(bytes[offset]);
    const char32_t second = static_cast<unsigned char>(bytes[offset + 1]);
    if(bigEndian)
    {
        return (first << 8U) | second;
    }
    return (second << 8U) | first;
}

void appendUTF16Unit(std::string& bytes, char32_t unit, bool bigEndian)
{
    const auto highByte = static_cast<char>(unit >> 8U);
    const auto lowByte = static_cast<char>(unit & 0xFFU);
    if(bigEndian)
    {
        bytes += highByte;
        bytes += lowByte;
    }
    else
    {
        bytes += lowByte;
        bytes += highByte;
    }
}

// Converts the UTF-16 after a 2-byte BOM to UTF-8. Returns nothing when it isn't well-formed: an odd byte count, or a
// surrogate without its pair.
std::optional<std::string> readUTF16(const std::string& bytes, Encoding encoding)
{
    if(bytes.size() % 2 != 0)
    {
        return std::nullopt;
    }

    const bool bigEndian = encoding == Encoding::UTF16BE_BOM;
    std::string text;
    std::size_t offset = 2;
    while(offset < bytes.size())
    {
        const char32_t unit = readUTF16Unit(bytes, offset, bigEndian);
        offset += 2;

        if(unit >= 0xDC00 && unit <= 0xDFFF)
        {
            return std::nullopt;
        }
        if(unit < 0xD800 || unit > 0xDBFF)
        {
            appendUTF8(text, unit);
            continue;
        }

        if(offset >= bytes.size())
        {
            return std::nullopt;
        }
        const char32_t low = readUTF16Unit(bytes, offset, bigEndian);
        offset += 2;
        if(low < 0xDC00 || low > 0xDFFF)
        {
            return std::nullopt;
        }

        // A surrogate pair holds the code point minus 0x10000, ten bits in each half.
        appendUTF8(text, 0x10000 + ((unit - 0xD800) << 10U) + (low - 0xDC00));
    }
    return text;
}

EncodeResult writeUTF16(const std::string& text, Encoding encoding)
{
    const bool bigEndian = encoding == Encoding::UTF16BE_BOM;
    EncodeResult result;
    result.bytes.reserve(2 + (text.size() * 2));
    appendUTF16Unit(result.bytes, 0xFEFF, bigEndian);

    std::size_t offset = 0;
    while(offset < text.size())
    {
        const UTF8Sequence sequence = readUTF8(text, offset);
        if(sequence.length == 0)
        {
            return buildUnencodableResult(offset, REPLACEMENT_CHARACTER);
        }

        if(sequence.codePoint < 0x10000)
        {
            appendUTF16Unit(result.bytes, sequence.codePoint, bigEndian);
        }
        else
        {
            const char32_t value = sequence.codePoint - 0x10000;
            appendUTF16Unit(result.bytes, 0xD800 + (value >> 10U), bigEndian);
            appendUTF16Unit(result.bytes, 0xDC00 + (value & 0x3FFU), bigEndian);
        }
        offset += sequence.length;
    }
    return result;
}

//----------------------------------------------------------------------------------------------------------------------
// Windows-1252
//----------------------------------------------------------------------------------------------------------------------

std::string readWindows1252(const std::string& bytes)
{
    std::string text;
    text.reserve(bytes.size());
    for(const char byte : bytes)
    {
        const auto value = static_cast<unsigned char>(byte);
        const bool isTableByte = value >= 0x80 && value <= 0x9F;
        appendUTF8(text, isTableByte ? WINDOWS_1252_80_TO_9F[value - 0x80U] : value);
    }
    return text;
}

std::optional<unsigned char> findWindows1252Byte(char32_t codePoint)
{
    if(codePoint < 0x80 || (codePoint >= 0xA0 && codePoint <= 0xFF))
    {
        return static_cast<unsigned char>(codePoint);
    }

    for(std::size_t index = 0; index < WINDOWS_1252_80_TO_9F.size(); ++index)
    {
        if(WINDOWS_1252_80_TO_9F[index] == codePoint)
        {
            return static_cast<unsigned char>(0x80 + index);
        }
    }
    return std::nullopt;
}

EncodeResult writeWindows1252(const std::string& text)
{
    EncodeResult result;
    result.bytes.reserve(text.size());

    std::size_t offset = 0;
    while(offset < text.size())
    {
        const UTF8Sequence sequence = readUTF8(text, offset);
        if(sequence.length == 0)
        {
            return buildUnencodableResult(offset, REPLACEMENT_CHARACTER);
        }

        const std::optional<unsigned char> byte = findWindows1252Byte(sequence.codePoint);
        if(!byte)
        {
            return buildUnencodableResult(offset, sequence.codePoint);
        }

        result.bytes += static_cast<char>(*byte);
        offset += sequence.length;
    }
    return result;
}
}

//----------------------------------------------------------------------------------------------------------------------
// Public API
//----------------------------------------------------------------------------------------------------------------------

DecodedText EncodingEngine::toUTF8(std::string bytes)
{
    if(hasPrefix(bytes, UTF8_BOM_BYTES) && isUTF8(bytes, UTF8_BOM_BYTES.size()))
    {
        bytes.erase(0, UTF8_BOM_BYTES.size());
        return { Encoding::UTF8_BOM, std::move(bytes) };
    }

    if(hasPrefix(bytes, UTF16LE_BOM_BYTES))
    {
        std::optional<std::string> text = readUTF16(bytes, Encoding::UTF16LE_BOM);
        if(text)
        {
            return { Encoding::UTF16LE_BOM, std::move(*text) };
        }
    }

    if(hasPrefix(bytes, UTF16BE_BOM_BYTES))
    {
        std::optional<std::string> text = readUTF16(bytes, Encoding::UTF16BE_BOM);
        if(text)
        {
            return { Encoding::UTF16BE_BOM, std::move(*text) };
        }
    }

    if(isUTF8(bytes, 0))
    {
        return { Encoding::UTF8, std::move(bytes) };
    }

    return { Encoding::WINDOWS_1252, readWindows1252(bytes) };
}

EncodeResult EncodingEngine::fromUTF8(std::string text, Encoding encoding)
{
    switch(encoding)
    {
        case Encoding::UTF8:
            return { std::move(text), std::nullopt };
        case Encoding::UTF8_BOM:
            text.insert(0, UTF8_BOM_BYTES);
            return { std::move(text), std::nullopt };
        case Encoding::UTF16LE_BOM:
        case Encoding::UTF16BE_BOM:
            return writeUTF16(text, encoding);
        case Encoding::WINDOWS_1252:
            break;
    }

    // Windows-1252 returns after the switch, so GCC and MSVC see a return on every control path.
    return writeWindows1252(text);
}

//----------------------------------------------------------------------------------------------------------------------
