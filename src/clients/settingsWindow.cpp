//----------------------------------------------------------------------------------------------------------------------
// Settings Window
//----------------------------------------------------------------------------------------------------------------------

#include <memory>
#include <wx/artprov.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/config.h>
#include <wx/panel.h>
#include <wx/radiobut.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/utils.h>

// Clients
#include "clients/editorFrame.h"
#include "clients/settingsWindow.h"

// Managers
#include "managers/settings.h"
#include "managers/theme.h"

// Models
#include "models/theme.h"

// Utils
#include "utils/app.h"
#include "utils/dialog.h"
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
    void _openThemesFolder();

    wxRadioButton* _allDocuments;
    wxRadioButton* _unsavedDocuments;
    wxRadioButton* _noDocuments;
    wxStaticText* _font;
    wxChoice* _lightTheme;
    wxChoice* _darkTheme;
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

    // A fixed width, as for the font, since a theme added to the folder while Settings is open joins the lists.
    _lightTheme = new wxChoice(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(180, -1)));
    _darkTheme = new wxChoice(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(180, -1)));
    auto* openThemesFolder = new wxButton(this, wxID_ANY, "Open Themes Folder");
    openThemesFolder->SetBitmap(wxArtProvider::GetBitmapBundle(wxART_FOLDER_OPEN, wxART_BUTTON));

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
    form->Add(new wxStaticText(this, wxID_ANY, "Light Mode Theme:"), wxSizerFlags().Right().CentreVertical());
    form->Add(_lightTheme);
    form->Add(new wxStaticText(this, wxID_ANY, "Dark Mode Theme:"), wxSizerFlags().Right().CentreVertical());
    form->Add(_darkTheme);
    form->AddSpacer(0);
    form->Add(openThemesFolder);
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

    _lightTheme->Bind(wxEVT_CHOICE,
                      [this](wxCommandEvent& event)
                      {
                          const wxString name = event.GetString();
                          EditorFrame::changeSettings(this,
                                                      [&name](SettingsModel& settings) { settings.lightTheme = name; });
                      });
    _darkTheme->Bind(wxEVT_CHOICE,
                     [this](wxCommandEvent& event)
                     {
                         const wxString name = event.GetString();
                         EditorFrame::changeSettings(this,
                                                     [&name](SettingsModel& settings) { settings.darkTheme = name; });
                     });
    openThemesFolder->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { _openThemesFolder(); });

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

    // A change can also come from Format > Font... while Settings is open, and themes from the themes folder while
    // another app is in front. The panel lasts as long as its window, so the handlers can't outlive it.
    wxWindow* window = wxGetTopLevelParent(this);
    window->Bind(EVT_SETTINGS_CHANGED, [this](wxCommandEvent&) { _showSettings(); });
    window->Bind(wxEVT_ACTIVATE,
                 [this](wxActivateEvent& event)
                 {
                     if(event.GetActive())
                     {
                         _showSettings();
                     }
                     event.Skip();
                 });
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

    wxArrayString themeNames;
    for(const ThemeModel& theme : ThemeManager::loadAll(ThemeManager::getThemesFolder(AppUtil::getDataFolder())))
    {
        themeNames.Add(theme.name);
    }

    // A saved theme that's gone shows as the default, which the windows use in its place.
    const auto showTheme = [&themeNames](wxChoice* choice, const wxString& name, const wxString& defaultName)
    {
        choice->Set(themeNames);
        const int index = choice->FindString(name, true);
        choice->SetSelection(index != wxNOT_FOUND ? index : choice->FindString(defaultName, true));
    };
    const SettingsModel defaults;
    showTheme(_lightTheme, settings.lightTheme, defaults.lightTheme);
    showTheme(_darkTheme, settings.darkTheme, defaults.darkTheme);

    _useWordWrap->SetValue(settings.useWordWrap);
    _showLineNumbers->SetValue(settings.showLineNumbers);
    _showStatusBar->SetValue(settings.showStatusBar);
    _hideTabBarWithOneTab->SetValue(!settings.showTabBarWithOneTab);
}

void GeneralSettingsPanel::_openThemesFolder()
{
    const wxString themesFolder = ThemeManager::getThemesFolder(AppUtil::getDataFolder());
    if(!ThemeManager::createThemesFolder(themesFolder))
    {
        DialogUtil::showError(this, L"Couldn’t create the themes folder.", themesFolder);
        return;
    }
    if(!wxLaunchDefaultApplication(themesFolder))
    {
        DialogUtil::showError(this, L"Couldn’t open the themes folder.", themesFolder);
    }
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
