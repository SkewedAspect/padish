//----------------------------------------------------------------------------------------------------------------------
// Font Dialog
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <optional>
#include <wx/dialog.h>
#include <wx/listbox.h>
#include <wx/stattext.h>

// Models
#include "models/editorSettings.h"

//----------------------------------------------------------------------------------------------------------------------

// Picks a fixed-width font family and a size, and shows them in a sample line.
class FontDialog : public wxDialog
{
public:
    FontDialog(wxWindow* parent, const wxString& faceName, int size);

    // Asks for a font, starting on the one given, whose empty face the dialog shows by its name. Empty when cancelled.
    static std::optional<FontModel> askForFont(wxWindow* parent, const FontModel& font);

    wxString getFaceName() const;
    int getSize() const;

private:
    void _updateSample();

    wxListBox* _faceNames;
    wxStaticText* _sample;
    int _size;
};

//----------------------------------------------------------------------------------------------------------------------
