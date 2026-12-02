//----------------------------------------------------------------------------------------------------------------------
// Editor View
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <optional>
#include <wx/font.h>
#include <wx/panel.h>
#include <wx/stc/stc.h>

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
    EditorView(wxWindow* parent, ThemeModel theme);

    wxStyledTextCtrl* getEditor() const;

    // Setting a lexer styles the whole text again, so it only happens when the language changes.
    void applyLanguage(Language language);

    void applyFont(const wxFont& font);

    const ThemeModel& getTheme() const;

    // Applies the theme even when it's the one shown, because what it leaves out comes from the system's colours.
    void applyTheme(const ThemeModel& theme);

    void applyEditorSettings(const EditorSettingsModel& settings);

private:
    wxStyledTextCtrl* _editor = nullptr;
    ThemeModel _theme;

    // The language Scintilla's lexer is set for. Empty until the first is set.
    std::optional<Language> _language;

    void _applyTheme();
    int _getLineNumberWidth() const;
    void _updateLineNumberWidth();
    void _setLineNumberWidth(int width);
};

//----------------------------------------------------------------------------------------------------------------------
