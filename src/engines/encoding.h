//----------------------------------------------------------------------------------------------------------------------
// Encoding Engine
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <optional>
#include <string>
#include <string_view>

// Models
#include "models/document.h"

//----------------------------------------------------------------------------------------------------------------------

struct EncodeResult
{
    std::string bytes;

    // Set, with bytes left empty, when the encoding has no bytes for a character in the text.
    std::optional<UnencodableCharacter> unencodable;
};

struct DecodeResult
{
    // What the bytes were read as, which for UTF-8 says whether they had its BOM.
    Encoding encoding = Encoding::UTF8;
    std::string text;

    // Set when some bytes couldn't be read in an encoding that was chosen. A detected one reads every byte.
    std::optional<UnreadableBytes> unreadable;
};

//----------------------------------------------------------------------------------------------------------------------

namespace EncodingEngine
{
// Converts the bytes to UTF-8, taken by value so a UTF-8 file, the common case, becomes the text without a copy.
//
// Without an encoding, it's detected. Bytes that are neither valid UTF-8 nor valid UTF-16 after a BOM are read as
// Windows-1252, which has a character for every byte, so this never fails and fromUTF8() gives back the same bytes.
//
// With one, the bytes are read as it, whatever detection would say. A BOM of the encoding at the start is dropped.
// Either UTF-8 reads the bytes the same way, and the result is UTF-8 with BOM exactly when they start with one, so
// saving writes what the file has. Bytes the encoding can't read become U+FFFD: each of Unicode's maximal subparts of
// ill-formed UTF-8, a UTF-16 surrogate without its pair, and UTF-16's odd last byte. Windows-1252 reads every byte.
//
// Nothing comes back when the text would be longer than maxSize. Windows-1252 and ill-formed UTF-8 can take three times
// their bytes as UTF-8, so decoding stops as the text passes maxSize, and a file too large to hold costs no more.
std::optional<DecodeResult> toUTF8(std::string bytes, std::optional<Encoding> encoding = std::nullopt,
                                   std::size_t maxSize = MAX_TEXT_SIZE);

// Converts UTF-8 text to the encoding. The UTF-8 encodings pass the bytes through unchanged. UTF-16 and Windows-1252
// fail on text that isn't valid UTF-8, and Windows-1252 also fails on a character it has no byte for. Taken by value
// for the same reason as toUTF8().
EncodeResult fromUTF8(std::string text, Encoding encoding);

// The character fromUTF8() would fail on, found without building the encoded text, which can be twice the size.
std::optional<UnencodableCharacter> findUnencodable(std::string_view text, Encoding encoding);
}

//----------------------------------------------------------------------------------------------------------------------
