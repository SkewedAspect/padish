//----------------------------------------------------------------------------------------------------------------------
// Print Preview Frame
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/cmndata.h>
#include <wx/print.h>
#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

// wxWidgets' preview prints through a printer of its own and forgets the printer chosen, so this one prints as File >
// Print... does. The page setup must outlive it.
class EditorPrintPreview : public wxPrintPreview
{
public:
    EditorPrintPreview(wxPrintout* previewPrintout, wxPrintout* printPrintout, wxPrintDialogData* printDialogData,
                       wxPageSetupDialogData& pageSetup, wxString name);

    bool Print(bool interactive) override;

private:
    wxPageSetupDialogData& _pageSetup;
    wxString _name;
};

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
