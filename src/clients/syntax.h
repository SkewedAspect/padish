//----------------------------------------------------------------------------------------------------------------------
// Syntax Styler
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/stc/stc.h>
#include <wx/string.h>

// Models
#include "models/language.h"
#include "models/theme.h"

//----------------------------------------------------------------------------------------------------------------------

// Each language's Lexilla lexer, its keywords and settings, and which of the lexer's styles take which theme role.
namespace SyntaxStyler
{
wxString getDisplayName(Language language);

// Sets the lexer, its keywords and settings, and styles the text again from the start as it's shown. applyTheme()
// gives the new lexer's styles their colours.
void setLanguage(wxStyledTextCtrl* editor, Language language);

// Sets the language's styles, and the margin, caret and selection colours. What the theme leaves out comes from the
// system's colours. StyleClearAll() copies the default style's font to every style first.
void applyTheme(wxStyledTextCtrl* editor, Language language, const ThemeModel& theme);
}

//----------------------------------------------------------------------------------------------------------------------
