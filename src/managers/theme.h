//----------------------------------------------------------------------------------------------------------------------
// Theme Manager
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <vector>
#include <wx/string.h>

// Models
#include "models/theme.h"

//----------------------------------------------------------------------------------------------------------------------

// Themes are named by their files: the built-in ones compiled into padish, and the user's *.ini files in the themes
// folder. A user's theme replaces a built-in one with the same name.
namespace ThemeManager
{
wxString getThemesFolder(const wxString& dataFolder);

// True when the folder exists afterwards.
bool createThemesFolder(const wxString& themesFolder);

// Every theme, sorted by name.
std::vector<ThemeModel> loadAll(const wxString& themesFolder);

// The themes for the appearance and the ones for both, and the theme named keepName whatever it's for.
std::vector<ThemeModel> filterForAppearance(std::vector<ThemeModel> themes, Appearance appearance,
                                            const wxString& keepName);

// Padish Dark or Padish Light, for a dark background or a light one, when there's no theme with the name.
ThemeModel loadTheme(const wxString& themesFolder, const wxString& name, bool hasDarkBackground);
}

//----------------------------------------------------------------------------------------------------------------------
