//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#include <wx/font.h>

// Clients
#include "clients/editorFrame.h"

//----------------------------------------------------------------------------------------------------------------------

EditorFrame::EditorFrame() : wxFrame(nullptr, wxID_ANY, "padish", wxDefaultPosition, wxSize(800, 600))
{
    _editor = new wxStyledTextCtrl(this, wxID_ANY);

    const wxFont font(wxFontInfo(12).Family(wxFONTFAMILY_TELETYPE));
    _editor->StyleSetFont(wxSTC_STYLE_DEFAULT, font);
    _editor->StyleClearAll();
}

//----------------------------------------------------------------------------------------------------------------------
