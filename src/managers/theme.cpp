//----------------------------------------------------------------------------------------------------------------------
// Theme Manager
//----------------------------------------------------------------------------------------------------------------------

#include <builtInThemes.h>
#include <wx/string.h>

// Managers
#include "managers/theme.h"

// Engines
#include "engines/theme.h"

//----------------------------------------------------------------------------------------------------------------------

std::vector<ThemeModel> ThemeManager::listBuiltInThemes()
{
    std::vector<ThemeModel> themes;
    themes.reserve(BUILT_IN_THEMES.size());
    for(const BuiltInTheme& theme : BUILT_IN_THEMES)
    {
        themes.push_back(ThemeEngine::parse(wxString::FromUTF8(theme.name), wxString::FromUTF8(theme.text)));
    }
    return themes;
}

ThemeModel ThemeManager::loadDefaultTheme(bool hasDarkBackground)
{
    const wxString name = hasDarkBackground ? "Padish Dark" : "Padish Light";
    for(const BuiltInTheme& theme : BUILT_IN_THEMES)
    {
        if(name == wxString::FromUTF8(theme.name))
        {
            return ThemeEngine::parse(name, wxString::FromUTF8(theme.text));
        }
    }

    // Unreachable while both themes are built in, and plain text in the system's colours otherwise.
    ThemeModel fallback;
    fallback.name = name;
    return fallback;
}

//----------------------------------------------------------------------------------------------------------------------
