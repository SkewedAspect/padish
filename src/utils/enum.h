//----------------------------------------------------------------------------------------------------------------------
// Enum
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <array>
#include <cstddef>

//----------------------------------------------------------------------------------------------------------------------

namespace EnumUtil
{
// Whether a list holds an enum's values in the enum's order, each once and from the first, so a value's place in the
// list is its number. A static_assert beside each list calls it. It's a template so one check serves every enum, and
// each list stays a std::array of its own size.
template<class Enum, std::size_t Size>
constexpr bool isInEnumOrder(const std::array<Enum, Size>& values)
{
    for(std::size_t index = 0; index < Size; ++index)
    {
        if(values[index] != static_cast<Enum>(index))
        {
            return false;
        }
    }
    return true;
}
}

//----------------------------------------------------------------------------------------------------------------------
