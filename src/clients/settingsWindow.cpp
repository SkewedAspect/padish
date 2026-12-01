//----------------------------------------------------------------------------------------------------------------------
// Settings Window
//----------------------------------------------------------------------------------------------------------------------

#include <memory>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/config.h>
#include <wx/panel.h>
#include <wx/radiobut.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

// Clients
#include "clients/editorFrame.h"
#include "clients/settingsWindow.h"

// Managers
#include "managers/settings.h"

// Utils
#include "utils/font.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
class GeneralSettingsPanel : public wxPanel
{
public:
    explicit GeneralSettingsPanel(wxWindow* parent);

private:
    void _showSettings();

    wxRadioButton* _allDocuments;
    wxRadioButton* _unsavedDocuments;
    wxRadioButton* _noDocuments;
    wxStaticText* _font;
    wxCheckBox* _useWordWrap;
    wxCheckBox* _showLineNumbers;
    wxCheckBox* _showStatusBar;
    wxCheckBox* _hideTabBarWithOneTab;
};

class GeneralSettingsPage : public wxStockPreferencesPage
{
public:
    GeneralSettingsPage() : wxStockPreferencesPage(Kind_General) { }

    wxWindow* CreateWindow(wxWindow* parent) override
    {
        return new GeneralSettingsPanel(parent);
    }
};
}

//----------------------------------------------------------------------------------------------------------------------
// General page
//----------------------------------------------------------------------------------------------------------------------

GeneralSettingsPanel::GeneralSettingsPanel(wxWindow* parent) : wxPanel(parent, wxID_ANY)
{
    _allDocuments = new wxRadioButton(this, wxID_ANY, "All Documents", wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
    _unsavedDocuments = new wxRadioButton(this, wxID_ANY, "Unsaved Documents");
    _noDocuments = new wxRadioButton(this, wxID_ANY, "No Documents");

    // A fixed width, so a longer font name doesn't need the window to grow.
    _font = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(180, -1)),
                             wxST_NO_AUTORESIZE | wxST_ELLIPSIZE_END);
    auto* chooseFont = new wxButton(this, wxID_ANY, L"Choose…");

    _useWordWrap = new wxCheckBox(this, wxID_ANY, "Word Wrap");
    _showLineNumbers = new wxCheckBox(this, wxID_ANY, "Line Numbers");
    _showStatusBar = new wxCheckBox(this, wxID_ANY, "Status Bar");
    _hideTabBarWithOneTab = new wxCheckBox(this, wxID_ANY, "Hide Tab Bar With One Tab");

    const int margin = FromDIP(20);
    const int rowGap = FromDIP(16);
    const int lineGap = FromDIP(6);

    auto* restoreSession = new wxBoxSizer(wxVERTICAL);
    restoreSession->Add(_allDocuments);
    restoreSession->Add(_unsavedDocuments, wxSizerFlags().Border(wxTOP, lineGap));
    restoreSession->Add(_noDocuments, wxSizerFlags().Border(wxTOP, lineGap));

    auto* font = new wxBoxSizer(wxHORIZONTAL);
    font->Add(_font, wxSizerFlags().CentreVertical());
    font->Add(chooseFont, wxSizerFlags().CentreVertical().Border(wxLEFT, lineGap));

    auto* editor = new wxBoxSizer(wxVERTICAL);
    editor->Add(_useWordWrap);
    editor->Add(_showLineNumbers, wxSizerFlags().Border(wxTOP, lineGap));

    auto* windows = new wxBoxSizer(wxVERTICAL);
    windows->Add(_showStatusBar);
    windows->Add(_hideTabBarWithOneTab, wxSizerFlags().Border(wxTOP, lineGap));

    // Labels on the left and controls on the right, as macOS lays out its own settings.
    auto* form = new wxFlexGridSizer(2, wxSize(FromDIP(8), rowGap));
    form->Add(new wxStaticText(this, wxID_ANY, "Restore Session:"), wxSizerFlags().Right());
    form->Add(restoreSession);
    form->Add(new wxStaticText(this, wxID_ANY, "Font:"), wxSizerFlags().Right().CentreVertical());
    form->Add(font);
    form->Add(new wxStaticText(this, wxID_ANY, "Editor:"), wxSizerFlags().Right());
    form->Add(editor);
    form->Add(new wxStaticText(this, wxID_ANY, "Windows:"), wxSizerFlags().Right());
    form->Add(windows);

    auto* layout = new wxBoxSizer(wxVERTICAL);
    layout->Add(form, wxSizerFlags().Border(wxALL, margin));
    SetSizerAndFit(layout);

    _showSettings();

    _allDocuments->Bind(wxEVT_RADIOBUTTON,
                        [this](wxCommandEvent&)
                        {
                            EditorFrame::changeSettings(this, [](SettingsModel& settings)
                                                        { settings.restoreSession = RestoreSession::ALL_DOCUMENTS; });
                        });
    _unsavedDocuments->Bind(wxEVT_RADIOBUTTON,
                            [this](wxCommandEvent&)
                            {
                                EditorFrame::changeSettings(
                                    this, [](SettingsModel& settings)
                                    { settings.restoreSession = RestoreSession::UNSAVED_DOCUMENTS; });
                            });
    _noDocuments->Bind(wxEVT_RADIOBUTTON,
                       [this](wxCommandEvent&)
                       {
                           EditorFrame::changeSettings(this, [](SettingsModel& settings)
                                                       { settings.restoreSession = RestoreSession::NO_DOCUMENTS; });
                       });

    chooseFont->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { EditorFrame::chooseFont(this); });

    _useWordWrap->Bind(wxEVT_CHECKBOX,
                       [this](wxCommandEvent& event)
                       {
                           const bool useWordWrap = event.IsChecked();
                           EditorFrame::changeSettings(this, [useWordWrap](SettingsModel& settings)
                                                       { settings.useWordWrap = useWordWrap; });
                       });
    _showLineNumbers->Bind(wxEVT_CHECKBOX,
                           [this](wxCommandEvent& event)
                           {
                               const bool showLineNumbers = event.IsChecked();
                               EditorFrame::changeSettings(this, [showLineNumbers](SettingsModel& settings)
                                                           { settings.showLineNumbers = showLineNumbers; });
                           });
    _showStatusBar->Bind(wxEVT_CHECKBOX,
                         [this](wxCommandEvent& event)
                         {
                             const bool showStatusBar = event.IsChecked();
                             EditorFrame::changeSettings(this, [showStatusBar](SettingsModel& settings)
                                                         { settings.showStatusBar = showStatusBar; });
                         });
    _hideTabBarWithOneTab->Bind(wxEVT_CHECKBOX,
                                [this](wxCommandEvent& event)
                                {
                                    const bool showTabBarWithOneTab = !event.IsChecked();
                                    EditorFrame::changeSettings(
                                        this, [showTabBarWithOneTab](SettingsModel& settings)
                                        { settings.showTabBarWithOneTab = showTabBarWithOneTab; });
                                });

    // A change can also come from Format > Font... while Settings is open. The panel lasts as long as its window, so
    // the handler can't outlive it.
    wxGetTopLevelParent(this)->Bind(EVT_SETTINGS_CHANGED, [this](wxCommandEvent&) { _showSettings(); });
}

void GeneralSettingsPanel::_showSettings()
{
    const SettingsModel settings = SettingsManager::load(*wxConfig::Get());
    switch(settings.restoreSession)
    {
        case RestoreSession::ALL_DOCUMENTS:
            _allDocuments->SetValue(true);
            break;
        case RestoreSession::UNSAVED_DOCUMENTS:
            _unsavedDocuments->SetValue(true);
            break;
        case RestoreSession::NO_DOCUMENTS:
            _noDocuments->SetValue(true);
            break;
    }

    const wxFont font = FontUtil::buildEditorFont(settings.fontFace, settings.fontSize);
    _font->SetLabelText(wxString::Format("%s %d pt", font.GetFaceName(), settings.fontSize));

    _useWordWrap->SetValue(settings.useWordWrap);
    _showLineNumbers->SetValue(settings.showLineNumbers);
    _showStatusBar->SetValue(settings.showStatusBar);
    _hideTabBarWithOneTab->SetValue(!settings.showTabBarWithOneTab);
}

//----------------------------------------------------------------------------------------------------------------------
// Window
//----------------------------------------------------------------------------------------------------------------------

void SettingsWindow::open(wxWindow& opener)
{
    if(_editor == nullptr)
    {
        // The macOS window takes its title from the page, and the Linux dialog from this.
        _editor = std::make_unique<wxPreferencesEditor>("Settings");

        // The editor owns its pages.
        _editor->AddPage(std::make_unique<GeneralSettingsPage>().release());
    }

    // wxPreferencesEditor needs Dismiss() before the window it was shown from is destroyed, and on Linux the dialog
    // belongs to the first window it was shown from. So it's shown from that window until it's destroyed. On macOS,
    // where the window has no owner, this still hides Settings when that window closes.
    if(_opener == nullptr)
    {
        _opener = &opener;
        opener.Bind(wxEVT_DESTROY,
                    [this](wxWindowDestroyEvent& event)
                    {
                        // A child window's destroy event comes up through its parent too.
                        if(event.GetEventObject() == _opener)
                        {
                            _editor->Dismiss();
                            _opener = nullptr;
                        }
                        event.Skip();
                    });
    }
    _editor->Show(_opener);
}

//----------------------------------------------------------------------------------------------------------------------
