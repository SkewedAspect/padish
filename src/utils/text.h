//----------------------------------------------------------------------------------------------------------------------
// Text Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <string>
#include <string_view>

//----------------------------------------------------------------------------------------------------------------------

// Inline, since decoding a text tests every byte of it.
namespace TextUtil
{
// Changes only A to Z, so a name compares the same whatever the locale.
inline std::string toLowerASCII(std::string_view text)
{
    std::string lower(text);
    for(char& character : lower)
    {
        if(character >= 'A' && character <= 'Z')
        {
            character = static_cast<char>(character - 'A' + 'a');
        }
    }
    return lower;
}

// A UTF-8 byte from 0x80 to 0xBF continues a character that started before it.
inline bool isUTF8ContinuationByte(char byte)
{
    const auto value = static_cast<unsigned char>(byte);
    return value >= 0x80 && value <= 0xBF;
}
}

//----------------------------------------------------------------------------------------------------------------------
