//----------------------------------------------------------------------------------------------------------------------
// Print Preview Frame
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/print.h>

//----------------------------------------------------------------------------------------------------------------------

// wxWidgets' print preview window with padish's icons on its buttons. It keeps the other windows from use until it
// closes, and deletes the preview when it does, which deletes its printouts.
class PrintPreviewFrame : public wxPreviewFrame
{
public:
    PrintPreviewFrame(wxPrintPreviewBase* preview, wxWindow* parent, const wxString& title);

    // Sizes it to show a whole page, but no taller than the screen, and centres it on its parent.
    void Initialize() override;

    void CreateControlBar() override;

private:
    // An icon keeps the colours of the mode it was drawn in, so they're drawn again when the mode changes.
    void _showIcons();
};

//----------------------------------------------------------------------------------------------------------------------
