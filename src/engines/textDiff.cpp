//----------------------------------------------------------------------------------------------------------------------
// Text Diff Engine
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <cstddef>
#include <iterator>

// Engines
#include "engines/textDiff.h"

// Utils
#include "utils/text.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
bool isContinuationByte(std::string_view text, std::size_t offset)
{
    return offset < text.size() && TextUtil::isUTF8ContinuationByte(text[offset]);
}
}

//----------------------------------------------------------------------------------------------------------------------

TextChange TextDiffEngine::findChange(std::string_view before, std::string_view after)
{
    const auto prefixEnd = std::mismatch(before.begin(), before.end(), after.begin(), after.end());
    auto prefix = static_cast<std::size_t>(std::distance(before.begin(), prefixEnd.first));

    // The common end is looked for only after the common start, so the two never overlap.
    const std::string_view beforeRest = before.substr(prefix);
    const std::string_view afterRest = after.substr(prefix);
    const auto suffixStart =
        std::mismatch(beforeRest.rbegin(), beforeRest.rend(), afterRest.rbegin(), afterRest.rend());
    auto suffix = static_cast<std::size_t>(std::distance(beforeRest.rbegin(), suffixStart.first));

    while(prefix > 0 && (isContinuationByte(before, prefix) || isContinuationByte(after, prefix)))
    {
        --prefix;
    }

    // The common end is the same bytes in both texts, so checking one is enough.
    while(suffix > 0 && isContinuationByte(before, before.size() - suffix))
    {
        --suffix;
    }

    return { prefix, before.size() - suffix, after.size() - suffix };
}

//----------------------------------------------------------------------------------------------------------------------
