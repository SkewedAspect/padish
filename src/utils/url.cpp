//----------------------------------------------------------------------------------------------------------------------
// URL Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <string>
#include <string_view>

// Utils
#include "utils/url.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
constexpr std::string_view HEX_DIGITS = "0123456789ABCDEF";
}

wxString UrlUtil::encodeQueryValue(const wxString& value)
{
    std::string encoded;
    for(const char character : value.utf8_string())
    {
        const unsigned int byte = static_cast<unsigned char>(character);
        const bool isUnreserved = (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') ||
                                  (byte >= '0' && byte <= '9') || byte == '-' || byte == '.' || byte == '_' ||
                                  byte == '~';
        if(isUnreserved)
        {
            encoded += character;
        }
        else
        {
            // RFC 3986 writes such a byte as % and two hex digits: its top four bits, then its bottom four.
            encoded += '%';
            encoded += HEX_DIGITS[byte >> 4U];
            encoded += HEX_DIGITS[byte & 0x0FU];
        }
    }
    return wxString::FromUTF8(encoded);
}

//----------------------------------------------------------------------------------------------------------------------
