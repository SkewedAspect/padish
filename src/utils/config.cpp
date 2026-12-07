//----------------------------------------------------------------------------------------------------------------------
// Config Utilities
//----------------------------------------------------------------------------------------------------------------------

// Utils
#include "utils/config.h"

//----------------------------------------------------------------------------------------------------------------------

std::optional<bool> ConfigUtil::readOptionalBool(const wxConfigBase& config, const wxString& key)
{
    if(!config.HasEntry(key))
    {
        return std::nullopt;
    }
    return config.ReadBool(key, false);
}

void ConfigUtil::writeOptionalBool(wxConfigBase& config, const wxString& key, const std::optional<bool>& value)
{
    if(value)
    {
        config.Write(key, *value);
    }
}

//----------------------------------------------------------------------------------------------------------------------
