//----------------------------------------------------------------------------------------------------------------------
// Editor Settings Resource Access
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <optional>

// Resource Access
#include "resource-access/editorSettings.h"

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

// Empty when the key is missing or holds a width that isn't one of TAB_WIDTHS.
std::optional<int> readTabWidth(const wxConfigBase& config, const wxString& key)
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

// Empty when the key is missing or holds a size the font dialog wouldn't take.
std::optional<int> readFontSize(const wxConfigBase& config, const wxString& key)
{
    if(!config.HasEntry(key))
    {
        return std::nullopt;
    }
    const long size = config.ReadLong(key, 0);
    if(size < MIN_FONT_SIZE || size > MAX_FONT_SIZE)
    {
        return std::nullopt;
    }
    return static_cast<int>(size);
}
}

//----------------------------------------------------------------------------------------------------------------------

EditorSettingsModel EditorSettingsResourceAccess::readDefaults(const wxConfigBase& config)
{
    const EditorSettingsModel defaults;

    EditorSettingsModel settings;
    settings.font.face = config.Read(FONT_FACE_KEY, defaults.font.face);
    settings.font.size = readFontSize(config, FONT_SIZE_KEY).value_or(defaults.font.size);
    settings.useWordWrap = config.ReadBool(USE_WORD_WRAP_KEY, defaults.useWordWrap);
    settings.showLineNumbers = config.ReadBool(SHOW_LINE_NUMBERS_KEY, defaults.showLineNumbers);
    settings.tabWidth = readTabWidth(config, TAB_WIDTH_KEY).value_or(defaults.tabWidth);
    settings.useSpacesForIndent = config.ReadBool(USE_SPACES_FOR_INDENT_KEY, defaults.useSpacesForIndent);
    return settings;
}

void EditorSettingsResourceAccess::writeDefaults(wxConfigBase& config, const EditorSettingsModel& settings)
{
    config.Write(FONT_FACE_KEY, settings.font.face);
    config.Write(FONT_SIZE_KEY, settings.font.size);
    config.Write(USE_WORD_WRAP_KEY, settings.useWordWrap);
    config.Write(SHOW_LINE_NUMBERS_KEY, settings.showLineNumbers);
    config.Write(TAB_WIDTH_KEY, settings.tabWidth);
    config.Write(USE_SPACES_FOR_INDENT_KEY, settings.useSpacesForIndent);
}

EditorOverridesModel EditorSettingsResourceAccess::readOverrides(const wxConfigBase& config, const wxString& group)
{
    EditorOverridesModel overrides;
    overrides.useWordWrap = ConfigUtil::readOptionalBool(config, group + "/" + USE_WORD_WRAP_KEY);
    overrides.showLineNumbers = ConfigUtil::readOptionalBool(config, group + "/" + SHOW_LINE_NUMBERS_KEY);
    overrides.tabWidth = readTabWidth(config, group + "/" + TAB_WIDTH_KEY);
    overrides.useSpacesForIndent = ConfigUtil::readOptionalBool(config, group + "/" + USE_SPACES_FOR_INDENT_KEY);

    const wxString faceKey = group + "/" + FONT_FACE_KEY;
    const std::optional<int> size = readFontSize(config, group + "/" + FONT_SIZE_KEY);
    if(config.HasEntry(faceKey) && size)
    {
        overrides.font = FontModel{ config.Read(faceKey, wxEmptyString), *size };
    }
    return overrides;
}

void EditorSettingsResourceAccess::writeOverrides(wxConfigBase& config, const wxString& group,
                                                  const EditorOverridesModel& overrides)
{
    ConfigUtil::writeOptionalBool(config, group + "/" + USE_WORD_WRAP_KEY, overrides.useWordWrap);
    ConfigUtil::writeOptionalBool(config, group + "/" + SHOW_LINE_NUMBERS_KEY, overrides.showLineNumbers);
    if(overrides.tabWidth)
    {
        config.Write(group + "/" + TAB_WIDTH_KEY, *overrides.tabWidth);
    }
    ConfigUtil::writeOptionalBool(config, group + "/" + USE_SPACES_FOR_INDENT_KEY, overrides.useSpacesForIndent);
    if(overrides.font)
    {
        config.Write(group + "/" + FONT_FACE_KEY, overrides.font->face);
        config.Write(group + "/" + FONT_SIZE_KEY, overrides.font->size);
    }
}

//----------------------------------------------------------------------------------------------------------------------
