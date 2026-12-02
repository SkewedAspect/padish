//----------------------------------------------------------------------------------------------------------------------
// Syntax Styler
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <vector>
#include <wx/stc/stc.h>
#include <wx/string.h>

// Models
#include "models/language.h"
#include "models/theme.h"

//----------------------------------------------------------------------------------------------------------------------

// Each language's Lexilla lexer, its keywords and settings, and which of the lexer's styles take which theme role.
namespace SyntaxStyler
{
// A lexer style whose role the theme squiggles, and the Scintilla indicator that draws the squiggle.
struct SquiggledStyle
{
    int style;
    int indicator;
};

wxString getDisplayName(Language language);

// Sets the lexer, its keywords and settings, and styles the text again from the start as it's shown. applyTheme()
// gives the new lexer's styles their colours.
void setLanguage(wxStyledTextCtrl* editor, Language language);

// Sets the language's styles, and the margin, caret and selection colours. What the theme leaves out comes from the
// system's colours. StyleClearAll() copies the default style's font to every style first.
void applyTheme(wxStyledTextCtrl* editor, Language language, const ThemeModel& theme);

// The language's styles whose roles the theme squiggles. A style can't draw a squiggle, so whoever shows the text puts
// the indicator on the text in those styles; applyTheme() sets the indicators up.
std::vector<SquiggledStyle> listSquiggledStyles(Language language, const ThemeModel& theme);

// Every indicator a squiggle can be drawn with.
std::vector<int> listSquiggleIndicators();
}

//----------------------------------------------------------------------------------------------------------------------
