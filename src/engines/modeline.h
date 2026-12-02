//----------------------------------------------------------------------------------------------------------------------
// Modeline Engine
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <string_view>

// Models
#include "models/modeline.h"

//----------------------------------------------------------------------------------------------------------------------

namespace ModelineEngine
{
// Reads an Emacs -*- line from the first line that isn't blank, or the one after it when that starts with #!, then
// vim modelines from the first and last five lines, as vim does by default. Each later setting wins over an earlier
// one, so vim's win over Emacs's.
ModelineModel parse(std::string_view text);
}

//----------------------------------------------------------------------------------------------------------------------
