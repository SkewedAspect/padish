//----------------------------------------------------------------------------------------------------------------------
// Editor View
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <optional>
#include <vector>
#include <wx/font.h>
#include <wx/panel.h>
#include <wx/stc/stc.h>

// Clients
#include "clients/syntax.h"

// Models
#include "models/editorSettings.h"
#include "models/language.h"
#include "models/theme.h"

//----------------------------------------------------------------------------------------------------------------------

// Scintilla as padish shows text: the language's highlighting, the font, the theme and the editor settings, with
// padding above the text. Tabs and the Settings window's previews both show text through it, so a preview looks the
// way a tab would. Each change reaches Scintilla only where it differs: each of Scintilla's style setters wraps the
// whole document again.
class EditorView : public wxPanel
{
public:
    // Scintilla's margins as padish uses them. Scintilla starts with a margin for markers such as bookmarks, which
    // padish doesn't use, so it's hidden.
    static constexpr int LINE_NUMBER_MARGIN = 0;
    static constexpr int MARKER_MARGIN = 1;

    EditorView(wxWindow* parent, ThemeModel theme);

    // The font a font setting names. An empty face, or one that isn't installed, is Hack, which ships with padish, and
    // else the system's fixed-width font. The font returned names the face it got.
    static wxFont buildFont(const FontModel& font);

    wxStyledTextCtrl* getEditor() const;

    // Setting a lexer styles the whole text again, so it only happens when the language changes.
    void applyLanguage(Language language);

    const ThemeModel& getTheme() const;

    // Applies the theme even when it's the one shown, because what it leaves out comes from the system's colours.
    void applyTheme(const ThemeModel& theme);

    // The font first, since the line number margin's width depends on it.
    void applyEditorSettings(const EditorSettingsModel& settings);

private:
    // Text by position, from start up to end.
    struct TextRange
    {
        int start = 0;
        int end = 0;

        // Compared so restyling that leaves every squiggle where it was doesn't draw them all again.
        bool operator==(const TextRange& other) const
        {
            return start == other.start && end == other.end;
        }
    };

    struct SquiggleRun
    {
        int indicator = 0;
        TextRange range;

        // Compared so restyling that leaves every squiggle where it was doesn't draw them all again.
        bool operator==(const SquiggleRun& other) const
        {
            return indicator == other.indicator && range == other.range;
        }
    };

    wxStyledTextCtrl* _editor = nullptr;
    ThemeModel _theme;

    // The language Scintilla's lexer is set for. Empty until the first is set.
    std::optional<Language> _language;

    std::vector<SyntaxStyler::SquiggledStyle> _squiggledStyles;

    // The text _updateSquiggles() last read and the squiggles it drew there. Changing an indicator sends
    // wxEVT_STC_UPDATEUI again, so the squiggles change only when either differs.
    std::vector<TextRange> _squiggleSpans;
    std::vector<SquiggleRun> _squiggleRuns;

    void _applyFont(const wxFont& font);
    void _applyTheme();
    std::vector<TextRange> _findVisibleStyledText() const;
    void _updateSquiggles();
    void _clearSquiggles();
    int _getLineNumberWidth() const;
    void _updateLineNumberWidth();
    void _setLineNumberWidth(int width);
};

//----------------------------------------------------------------------------------------------------------------------
