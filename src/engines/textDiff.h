//----------------------------------------------------------------------------------------------------------------------
// Text Diff Engine
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <string_view>

// Models
#include "models/document.h"

//----------------------------------------------------------------------------------------------------------------------

namespace TextDiffEngine
{
// The range between the longest common start and the longest common end of two UTF-8 texts, widened to whole
// characters.
TextChange findChange(std::string_view before, std::string_view after);
}

//----------------------------------------------------------------------------------------------------------------------
