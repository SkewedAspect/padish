//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#include <wx/settings.h>
#include <wx/sizer.h>

// Clients
#include "clients/editorFrame.h"

//----------------------------------------------------------------------------------------------------------------------

EditorFrame::EditorFrame() : wxFrame(nullptr, wxID_ANY, "padish", wxDefaultPosition, wxSize(800, 600))
{
    _editor = new wxStyledTextCtrl(this, wxID_ANY);

    wxFont font = wxSystemSettings::GetFont(wxSYS_ANSI_FIXED_FONT);
    font.SetPointSize(12);
    _editor->StyleSetFont(wxSTC_STYLE_DEFAULT, font);
    _editor->StyleClearAll();

    // Scintilla starts with a 16-pixel margin for markers such as bookmarks, which padish doesn't use.
    _editor->SetMarginWidth(1, 0);

    // Scintilla's default scroll width is 2000 pixels, so the horizontal scrollbar shows even on an empty document.
    // Starting at 1 pixel and tracking the widest line drawn shows it only once a line is wider than the window.
    _editor->SetScrollWidth(1);
    _editor->SetScrollWidthTracking(true);

    // Scintilla has no top padding setting, so the frame provides it, painted in the editor's background colour.
    const int padding = FromDIP(6);
    _editor->SetMarginLeft(padding);
    SetBackgroundColour(_editor->StyleGetBackground(wxSTC_STYLE_DEFAULT));

    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(_editor, wxSizerFlags(1).Expand().Border(wxTOP, padding));
    SetSizer(sizer);
}

//----------------------------------------------------------------------------------------------------------------------
