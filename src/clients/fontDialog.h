//----------------------------------------------------------------------------------------------------------------------
// Font Dialog
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/dialog.h>
#include <wx/listbox.h>
#include <wx/stattext.h>

//----------------------------------------------------------------------------------------------------------------------

// Picks a fixed-width font family and a size, and shows them in a sample line.
class FontDialog : public wxDialog
{
public:
    FontDialog(wxWindow* parent, const wxString& faceName, int size);

    wxString getFaceName() const;
    int getSize() const;

private:
    void _updateSample();

    wxListBox* _faceNames;
    wxStaticText* _sample;
    int _size;
};

//----------------------------------------------------------------------------------------------------------------------
