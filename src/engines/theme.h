//----------------------------------------------------------------------------------------------------------------------
// Theme Engine
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <vector>
#include <wx/string.h>

// Models
#include "models/theme.h"

//----------------------------------------------------------------------------------------------------------------------

namespace ThemeEngine
{
// Reads a theme file's INI text. Keys it doesn't know and values it can't read are left out.
ThemeModel parse(const wxString& name, const wxString& text);

// The themes for the appearance and the ones for both, in their given order. The theme named keepName stays wherever
// it is, so a list in Settings can show the theme chosen in it.
std::vector<ThemeModel> filterForAppearance(std::vector<ThemeModel> themes, Appearance appearance,
                                            const wxString& keepName);
}

//----------------------------------------------------------------------------------------------------------------------
