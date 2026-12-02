//----------------------------------------------------------------------------------------------------------------------
// Editor View
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <utility>
#include <wx/brush.h>
#include <wx/dcclient.h>
#include <wx/pen.h>
#include <wx/sizer.h>

// Clients
#include "clients/editorView.h"
#include "clients/syntax.h"

//----------------------------------------------------------------------------------------------------------------------

EditorView::EditorView(wxWindow* parent, ThemeModel theme) : wxPanel(parent, wxID_ANY), _theme(std::move(theme))
{
    // wxWidgets gives controls a theme border by default, which GTK draws as a dark frame around the text.
    _editor = new wxStyledTextCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE);

    // Scintilla starts with a 16-pixel margin for markers such as bookmarks, which padish doesn't use.
    _editor->SetMarginWidth(1, 0);

    // Scintilla's default scroll width is 2000 pixels, so the horizontal scrollbar shows even on an empty document.
    // Starting at 1 pixel and tracking the widest line drawn shows it only once a line is wider than the window.
    _editor->SetScrollWidth(1);
    _editor->SetScrollWidthTracking(true);

    // Scintilla styles the text in idle time, about 20 ms at a time, so a large file can be scrolled and edited while
    // it's lexed. With wxSTC_IDLESTYLING_AFTERVISIBLE it styles everything below the visible text in one go, which
    // takes two seconds for a 100 MB Python file.
    _editor->SetIdleStyling(wxSTC_IDLESTYLING_ALL);

    // Scintilla has no top padding setting, so the panel provides it, painted in the editor's background colour.
    const int padding = FromDIP(6);
    _editor->SetMarginLeft(padding);

    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(_editor, wxSizerFlags(1).Expand().Border(wxTOP, padding));
    SetSizer(sizer);

    // The part of the padding above the line number margin is painted in the margin's colour, so the margin runs to
    // the top of the panel.
    Bind(wxEVT_PAINT,
         [this](wxPaintEvent&)
         {
             wxPaintDC dc(this);
             dc.SetPen(*wxTRANSPARENT_PEN);
             dc.SetBrush(wxBrush(_editor->StyleGetBackground(wxSTC_STYLE_LINENUMBER)));
             dc.DrawRectangle(0, 0, _editor->GetMarginWidth(0), _editor->GetPosition().y);
         });

    // The line count changes as the text does, and zoom resizes the digits. The window needs both events too.
    _editor->Bind(wxEVT_STC_UPDATEUI,
                  [this](wxStyledTextEvent& event)
                  {
                      _updateLineNumberWidth();
                      event.Skip();
                  });
    _editor->Bind(wxEVT_STC_ZOOM,
                  [this](wxStyledTextEvent& event)
                  {
                      _updateLineNumberWidth();
                      event.Skip();
                  });
}

wxStyledTextCtrl* EditorView::getEditor() const
{
    return _editor;
}

void EditorView::applyLanguage(Language language)
{
    if(language != _language)
    {
        _language = language;
        SyntaxStyler::setLanguage(_editor, language);
        _applyTheme();
    }
}

void EditorView::applyFont(const wxFont& font)
{
    if(font.GetFaceName() != _editor->StyleGetFaceName(wxSTC_STYLE_DEFAULT) ||
       font.GetPointSize() != _editor->StyleGetSize(wxSTC_STYLE_DEFAULT))
    {
        _editor->StyleSetFont(wxSTC_STYLE_DEFAULT, font);

        // Its StyleClearAll() copies the default style's font to the other styles.
        _applyTheme();
    }
}

const ThemeModel& EditorView::getTheme() const
{
    return _theme;
}

void EditorView::applyTheme(const ThemeModel& theme)
{
    _theme = theme;
    _applyTheme();
}

void EditorView::applyEditorSettings(const EditorSettingsModel& settings)
{
    const int wrapMode = settings.useWordWrap ? wxSTC_WRAP_WORD : wxSTC_WRAP_NONE;
    if(wrapMode != _editor->GetWrapMode())
    {
        _editor->SetWrapMode(wrapMode);
    }
    _setLineNumberWidth(settings.showLineNumbers ? _getLineNumberWidth() : 0);

    if(settings.tabWidth != _editor->GetTabWidth())
    {
        _editor->SetTabWidth(settings.tabWidth);
    }
    if(settings.indentWidth != _editor->GetIndent())
    {
        _editor->SetIndent(settings.indentWidth);
    }
    if(settings.indentUsingSpaces == _editor->GetUseTabs())
    {
        _editor->SetUseTabs(!settings.indentUsingSpaces);
    }
}

void EditorView::_applyTheme()
{
    SyntaxStyler::applyTheme(_editor, _language.value_or(Language::PLAIN_TEXT), _theme);

    // The panel paints the padding above the editor.
    SetBackgroundColour(_editor->StyleGetBackground(wxSTC_STYLE_DEFAULT));
    Refresh();

    _updateLineNumberWidth();
}

// Room for the last line's number, and at least three digits so the margin doesn't grow while a short file is typed.
int EditorView::_getLineNumberWidth() const
{
    const int lineCount = std::max(_editor->GetLineCount(), 999);
    return _editor->TextWidth(wxSTC_STYLE_LINENUMBER, wxString::Format("_%d", lineCount));
}

void EditorView::_updateLineNumberWidth()
{
    if(_editor->GetMarginWidth(0) > 0)
    {
        _setLineNumberWidth(_getLineNumberWidth());
    }
}

void EditorView::_setLineNumberWidth(int width)
{
    if(width == _editor->GetMarginWidth(0))
    {
        return;
    }
    _editor->SetMarginWidth(0, width);

    // The padding above the editor carries on the margin's colour.
    RefreshRect(wxRect(0, 0, GetClientSize().GetWidth(), _editor->GetPosition().y));
}

//----------------------------------------------------------------------------------------------------------------------
