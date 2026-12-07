//----------------------------------------------------------------------------------------------------------------------
// Font Dialog
//----------------------------------------------------------------------------------------------------------------------

#include <wx/arrstr.h>
#include <wx/font.h>
#include <wx/fontenum.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/statbox.h>

// Clients
#include "clients/editorView.h"
#include "clients/fontDialog.h"

// Utils
#include "utils/spinCtrl.h"

//----------------------------------------------------------------------------------------------------------------------

FontDialog::FontDialog(wxWindow* parent, const wxString& faceName, int size)
    : wxDialog(parent, wxID_ANY, "Font"),
      _size(size)
{
    // settings.ini can name a proportional font. If the editor's font weren't listed, nothing would be selected, and OK
    // would switch to the system's fixed-width font.
    wxArrayString faceNames = wxFontEnumerator::GetFacenames(wxFONTENCODING_SYSTEM, true);
    if(faceNames.Index(faceName) == wxNOT_FOUND)
    {
        faceNames.Add(faceName);
    }
    faceNames.Sort(wxDictionaryStringSortAscending);

    _faceNames = new wxListBox(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(240, 180)), faceNames);
    _faceNames->SetStringSelection(faceName);
    _faceNames->EnsureVisible(_faceNames->GetSelection());

    auto* sizeControl = new wxSpinCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS,
                                       MIN_FONT_SIZE, MAX_FONT_SIZE, size);
    // Without this, Up and Down do nothing in the size field on macOS: wxWidgets bug 17342, explained in SpinCtrlUtil.
    SpinCtrlUtil::bindArrowKeys(sizeControl);

    // The sample keeps a fixed size, so a large font is cut off instead of resizing the dialog.
    auto* sampleBox = new wxStaticBoxSizer(wxVERTICAL, this, "Sample");
    _sample = new wxStaticText(sampleBox->GetStaticBox(), wxID_ANY, "AaBbYyZz 0123456789", wxDefaultPosition,
                               FromDIP(wxSize(320, 64)), wxST_NO_AUTORESIZE | wxST_ELLIPSIZE_END);
    _updateSample();

    const int margin = FromDIP(20);
    const int gap = FromDIP(12);
    const int labelGap = FromDIP(4);

    auto* faceColumn = new wxBoxSizer(wxVERTICAL);
    faceColumn->Add(new wxStaticText(this, wxID_ANY, "Family:"), wxSizerFlags().Border(wxBOTTOM, labelGap));
    faceColumn->Add(_faceNames, wxSizerFlags(1).Expand());

    auto* sizeColumn = new wxBoxSizer(wxVERTICAL);
    sizeColumn->Add(new wxStaticText(this, wxID_ANY, "Size:"), wxSizerFlags().Border(wxBOTTOM, labelGap));
    sizeColumn->Add(sizeControl);

    auto* columns = new wxBoxSizer(wxHORIZONTAL);
    columns->Add(faceColumn, wxSizerFlags(1).Expand());
    columns->Add(sizeColumn, wxSizerFlags().Border(wxLEFT, gap));

    sampleBox->Add(_sample, wxSizerFlags().Expand().Border(wxALL, labelGap));

    auto* content = new wxBoxSizer(wxVERTICAL);
    content->Add(columns, wxSizerFlags(1).Expand());
    content->Add(sampleBox, wxSizerFlags().Expand().Border(wxTOP, gap));
    content->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL), wxSizerFlags().Expand().Border(wxTOP, margin));

    auto* layout = new wxBoxSizer(wxVERTICAL);
    layout->Add(content, wxSizerFlags(1).Expand().Border(wxALL, margin));
    SetSizerAndFit(layout);
    CentreOnParent();
    _faceNames->SetFocus();

    Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { _updateSample(); });

    // The size field's text changes as the user types, its value changes with the arrow keys and the mouse wheel, and
    // the spin buttons change both. Text that isn't a size in range yet, such as the 1 of 14, is skipped.
    const auto onSizeChange = [this, sizeControl](wxCommandEvent&)
    {
        long newSize = 0;
        if(!sizeControl->GetTextValue().ToLong(&newSize) || newSize < MIN_FONT_SIZE || newSize > MAX_FONT_SIZE ||
           newSize == _size)
        {
            return;
        }
        _size = static_cast<int>(newSize);
        _updateSample();
    };
    Bind(wxEVT_TEXT, onSizeChange);
    Bind(wxEVT_SPINCTRL, onSizeChange);
}

std::optional<FontModel> FontDialog::askForFont(wxWindow* parent, const FontModel& font)
{
    FontDialog dialog(parent, EditorView::buildFont(font).GetFaceName(), font.size);
    if(dialog.ShowModal() != wxID_OK)
    {
        return std::nullopt;
    }
    return FontModel{ dialog.getFaceName(), dialog.getSize() };
}

wxString FontDialog::getFaceName() const
{
    return _faceNames->GetStringSelection();
}

int FontDialog::getSize() const
{
    return _size;
}

void FontDialog::_updateSample()
{
    _sample->SetFont(wxFont(wxFontInfo(_size).FaceName(getFaceName())));
}

//----------------------------------------------------------------------------------------------------------------------
