//----------------------------------------------------------------------------------------------------------------------
// Find Dialog
//----------------------------------------------------------------------------------------------------------------------

#include <initializer_list>
#include <utility>
#include <wx/artprov.h>
#include <wx/stattext.h>

// Clients
#include "clients/findDialog.h"

//----------------------------------------------------------------------------------------------------------------------

FindDialog::FindDialog(wxWindow* parent, std::function<void(FindAction)> onAction)
    : wxDialog(parent, wxID_ANY, "Find"),
      _onAction(std::move(onAction))
{
    _findText = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(360, -1)));
    _replaceText = new wxTextCtrl(this, wxID_ANY, wxEmptyString);
    _matchCase = new wxCheckBox(this, wxID_ANY, "Match Case");
    _wholeWords = new wxCheckBox(this, wxID_ANY, "Whole Words");
    _regularExpression = new wxCheckBox(this, wxID_ANY, "Regular Expression");

    // On macOS, wxArtProvider's find-and-replace icon is a coloured Tango picture beside the system's monochrome
    // arrows, so Replace and Replace All go without one.
    _replaceAllButton = _buildButton("Replace All", FindAction::REPLACE_ALL);
    _replaceButton = _buildButton("Replace", FindAction::REPLACE);
    _previousButton = _buildButton("Previous", FindAction::PREVIOUS);
    _previousButton->SetBitmap(wxArtProvider::GetBitmapBundle(wxART_GO_BACK, wxART_BUTTON));
    _nextButton = _buildButton("Next", FindAction::NEXT);
    _nextButton->SetBitmap(wxArtProvider::GetBitmapBundle(wxART_GO_FORWARD, wxART_BUTTON));
    _nextButton->SetBitmapPosition(wxRIGHT);

    // Return in either field finds the next match.
    _nextButton->SetDefault();

    const int margin = FromDIP(20);
    const int gap = FromDIP(12);
    const int labelGap = FromDIP(4);
    const int buttonGap = FromDIP(8);

    _replaceRow = new wxBoxSizer(wxVERTICAL);
    _replaceRow->Add(new wxStaticText(this, wxID_ANY, "Replace with:"), wxSizerFlags().Border(wxBOTTOM, labelGap));
    _replaceRow->Add(_replaceText, wxSizerFlags().Expand());

    auto* checkBoxes = new wxBoxSizer(wxHORIZONTAL);
    checkBoxes->Add(_matchCase);
    checkBoxes->Add(_wholeWords, wxSizerFlags().Border(wxLEFT, gap));
    checkBoxes->Add(_regularExpression, wxSizerFlags().Border(wxLEFT, gap));

    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    buttons->Add(_replaceAllButton);
    buttons->Add(_replaceButton, wxSizerFlags().Border(wxLEFT, buttonGap));
    buttons->AddStretchSpacer();
    buttons->Add(_previousButton, wxSizerFlags().Border(wxLEFT, buttonGap));
    buttons->Add(_nextButton, wxSizerFlags().Border(wxLEFT, buttonGap));

    auto* content = new wxBoxSizer(wxVERTICAL);
    content->Add(new wxStaticText(this, wxID_ANY, "Find:"), wxSizerFlags().Border(wxBOTTOM, labelGap));
    content->Add(_findText, wxSizerFlags().Expand());
    content->Add(_replaceRow, wxSizerFlags().Expand().Border(wxTOP, gap));
    content->Add(checkBoxes, wxSizerFlags().Border(wxTOP, gap));
    content->Add(buttons, wxSizerFlags().Expand().Border(wxTOP, margin));

    auto* layout = new wxBoxSizer(wxVERTICAL);
    layout->Add(content, wxSizerFlags(1).Expand().Border(wxALL, margin));
    SetSizerAndFit(layout);
    CentreOnParent();

    _updateButtons();
    _findText->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { _updateButtons(); });

    // wxDialog closes on Escape only through a Cancel button, which this dialog doesn't have.
    Bind(wxEVT_CHAR_HOOK,
         [this](wxKeyEvent& event)
         {
             if(event.GetKeyCode() == WXK_ESCAPE)
             {
                 Hide();
                 return;
             }
             event.Skip();
         });
}

FindOptions FindDialog::getOptions() const
{
    FindOptions options;
    options.text = _findText->GetValue();
    options.replacement = _replaceText->GetValue();
    options.useMatchCase = _matchCase->GetValue();
    options.useWholeWords = _wholeWords->GetValue();
    options.useRegularExpression = _regularExpression->GetValue();
    return options;
}

void FindDialog::open(bool showReplace)
{
    SetTitle(showReplace ? "Replace" : "Find");
    _replaceRow->ShowItems(showReplace);
    _replaceButton->Show(showReplace);
    _replaceAllButton->Show(showReplace);
    GetSizer()->SetSizeHints(this);

    Show();
    Raise();
    _findText->SetFocus();
    _findText->SelectAll();
}

wxButton* FindDialog::_buildButton(const wxString& label, FindAction action)
{
    auto* button = new wxButton(this, wxID_ANY, label);
    button->Bind(wxEVT_BUTTON, [this, action](wxCommandEvent&) { _onAction(action); });
    return button;
}

void FindDialog::_updateButtons()
{
    const bool hasText = !_findText->IsEmpty();
    for(wxButton* button : { _replaceAllButton, _replaceButton, _previousButton, _nextButton })
    {
        button->Enable(hasText);
    }
}

//----------------------------------------------------------------------------------------------------------------------
