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
constexpr const char* USE_SPACES_FOR_INDENT_KEY = "useSpacesForIndent";
constexpr const char* FONT_FACE_KEY = "fontFace";
constexpr const char* FONT_SIZE_KEY = "fontSize";

// Both keys, with a size the font dialog would take.
std::optional<FontModel> readFont(const wxConfigBase& config, const wxString& group)
{
    const wxString faceKey = group + "/" + FONT_FACE_KEY;
    const wxString sizeKey = group + "/" + FONT_SIZE_KEY;
    if(!config.HasEntry(faceKey) || !config.HasEntry(sizeKey))
    {
        return std::nullopt;
    }
    const long size = config.ReadLong(sizeKey, 0);
    if(size < MIN_FONT_SIZE || size > MAX_FONT_SIZE)
    {
        return std::nullopt;
    }
    return FontModel{ config.Read(faceKey, wxEmptyString), static_cast<int>(size) };
}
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
    overrides.useSpacesForIndent = readOptionalBool(config, group + "/" + USE_SPACES_FOR_INDENT_KEY);
    overrides.font = readFont(config, group);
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
    writeOptionalBool(config, group + "/" + USE_SPACES_FOR_INDENT_KEY, overrides.useSpacesForIndent);
    if(overrides.font)
    {
        config.Write(group + "/" + FONT_FACE_KEY, overrides.font->face);
        config.Write(group + "/" + FONT_SIZE_KEY, overrides.font->size);
    }
}

//----------------------------------------------------------------------------------------------------------------------
