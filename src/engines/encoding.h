//----------------------------------------------------------------------------------------------------------------------
// Encoding Engine
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <optional>
#include <string>

// Models
#include "models/document.h"

//----------------------------------------------------------------------------------------------------------------------

struct DecodedText
{
    Encoding encoding = Encoding::UTF8;
    std::string text;
};

struct UnencodableCharacter
{
    std::size_t offset = 0;

    // U+FFFD when the text at offset isn't valid UTF-8.
    char32_t codePoint = 0;
};

struct EncodeResult
{
    std::string bytes;

    // Set, with bytes left empty, when the encoding has no bytes for a character in the text.
    std::optional<UnencodableCharacter> unencodable;
};

//----------------------------------------------------------------------------------------------------------------------

namespace EncodingEngine
{
// Detects the encoding and converts the bytes to UTF-8. Bytes that are neither valid UTF-8 nor valid UTF-16 after a BOM
// are read as Windows-1252, which has a character for every byte, so this never fails and fromUTF8() gives back the
// same bytes. The bytes are taken by value so a UTF-8 file, the common case, becomes the text without a copy.
DecodedText toUTF8(std::string bytes);

// Converts UTF-8 text to the encoding. The UTF-8 encodings pass the bytes through unchanged. UTF-16 and Windows-1252
// fail on text that isn't valid UTF-8, and Windows-1252 also fails on a character it has no byte for. Taken by value
// for the same reason as toUTF8().
EncodeResult fromUTF8(std::string text, Encoding encoding);
}

//----------------------------------------------------------------------------------------------------------------------
