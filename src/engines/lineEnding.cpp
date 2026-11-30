//----------------------------------------------------------------------------------------------------------------------
// Line Ending Engine
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>

// Engines
#include "engines/lineEnding.h"

//----------------------------------------------------------------------------------------------------------------------

LineEnding LineEndingEngine::detect(const std::string& text)
{
    bool hasLF = false;
    bool hasCRLF = false;
    bool hasCR = false;

    std::size_t offset = 0;
    while(offset < text.size())
    {
        const bool isCRLF = text[offset] == '\r' && offset + 1 < text.size() && text[offset + 1] == '\n';
        if(isCRLF)
        {
            hasCRLF = true;
            offset += 2;
            continue;
        }

        if(text[offset] == '\n')
        {
            hasLF = true;
        }
        if(text[offset] == '\r')
        {
            hasCR = true;
        }
        offset += 1;
    }

    const bool isMixed = (hasLF && hasCRLF) || (hasLF && hasCR) || (hasCRLF && hasCR);
    if(isMixed)
    {
        return LineEnding::MIXED;
    }
    if(hasLF)
    {
        return LineEnding::LF;
    }
    if(hasCRLF)
    {
        return LineEnding::CRLF;
    }
    if(hasCR)
    {
        return LineEnding::CR;
    }
    return LineEnding::NONE;
}

//----------------------------------------------------------------------------------------------------------------------
