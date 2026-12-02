//----------------------------------------------------------------------------------------------------------------------
// Config Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>

// Utils
#include "utils/config.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
constexpr const char* USE_WORD_WRAP_KEY = "useWordWrap";
constexpr const char* SHOW_LINE_NUMBERS_KEY = "showLineNumbers";
constexpr const char* TAB_WIDTH_KEY = "tabWidth";
constexpr const char* INDENT_USING_SPACES_KEY = "indentUsingSpaces";
}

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

std::optional<int> ConfigUtil::readTabWidth(const wxConfigBase& config, const wxString& key)
{
    if(!config.HasEntry(key))
    {
        return std::nullopt;
    }
    const long width = config.ReadLong(key, 0);
    if(std::find(TAB_WIDTHS.begin(), TAB_WIDTHS.end(), width) == TAB_WIDTHS.end())
    {
        return std::nullopt;
    }
    return static_cast<int>(width);
}

EditorOverridesModel ConfigUtil::readEditorOverrides(const wxConfigBase& config, const wxString& group)
{
    EditorOverridesModel overrides;
    overrides.useWordWrap = readOptionalBool(config, group + "/" + USE_WORD_WRAP_KEY);
    overrides.showLineNumbers = readOptionalBool(config, group + "/" + SHOW_LINE_NUMBERS_KEY);
    overrides.tabWidth = readTabWidth(config, group + "/" + TAB_WIDTH_KEY);
    overrides.indentUsingSpaces = readOptionalBool(config, group + "/" + INDENT_USING_SPACES_KEY);
    return overrides;
}

void ConfigUtil::writeEditorOverrides(wxConfigBase& config, const wxString& group,
                                      const EditorOverridesModel& overrides)
{
    writeOptionalBool(config, group + "/" + USE_WORD_WRAP_KEY, overrides.useWordWrap);
    writeOptionalBool(config, group + "/" + SHOW_LINE_NUMBERS_KEY, overrides.showLineNumbers);
    if(overrides.tabWidth)
    {
        config.Write(group + "/" + TAB_WIDTH_KEY, *overrides.tabWidth);
    }
    writeOptionalBool(config, group + "/" + INDENT_USING_SPACES_KEY, overrides.indentUsingSpaces);
}

//----------------------------------------------------------------------------------------------------------------------
