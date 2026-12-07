//----------------------------------------------------------------------------------------------------------------------
// Variant
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <doctest/doctest.h>
#include <variant>

//----------------------------------------------------------------------------------------------------------------------

// The alternative a result holds, failing the test when it holds another. A template so every one-of result's tests
// can use it.
template<class Alternative, class Variant>
Alternative requireAlternative(const Variant& result)
{
    const auto* alternative = std::get_if<Alternative>(&result);
    REQUIRE(alternative != nullptr);
    return *alternative;
}

//----------------------------------------------------------------------------------------------------------------------
