//----------------------------------------------------------------------------------------------------------------------
// Settings Window
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <wx/artprov.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/config.h>
#include <wx/panel.h>
#include <wx/radiobut.h>
#include <wx/simplebook.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/utils.h>

// Clients
#include "clients/editorFrame.h"
#include "clients/settingsWindow.h"
#include "clients/syntax.h"

// Managers
#include "managers/document.h"
#include "managers/settings.h"
#include "managers/theme.h"

// Models
#include "models/editorSettings.h"
#include "models/language.h"
#include "models/theme.h"

// Utils
#include "utils/app.h"
#include "utils/dialog.h"
#include "utils/font.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
constexpr const char* SAME_AS_ALL_LANGUAGES = "Same as All Languages";

// A language's list for a setting that's on or off: Same as All Languages, On, Off.
wxChoice* buildOptionalBoolChoice(wxWindow* parent)
{
    auto* choice = new wxChoice(parent, wxID_ANY);
    choice->Append(wxString::Format("%s (Off)", SAME_AS_ALL_LANGUAGES));
    choice->Append("On");
    choice->Append("Off");
    return choice;
}

std::optional<bool> getOptionalBool(const wxChoice* choice)
{
    switch(choice->GetSelection())
    {
        case 1:
            return true;
        case 2:
            return false;
        default:
            return std::nullopt;
    }
}

void showOptionalBool(wxChoice* choice, const std::optional<bool>& value, bool defaultValue)
{
    choice->SetString(0, wxString::Format("%s (%s)", SAME_AS_ALL_LANGUAGES, defaultValue ? "On" : "Off"));
    if(!value)
    {
        choice->SetSelection(0);
    }
    else
    {
        choice->SetSelection(*value ? 1 : 2);
    }
}

int findTabWidth(int width)
{
    for(std::size_t index = 0; index < TAB_WIDTHS.size(); ++index)
    {
        if(TAB_WIDTHS.at(index) == width)
        {
            return static_cast<int>(index);
        }
    }
    return wxNOT_FOUND;
}

// A language's tab width list: Same as All Languages, then the widths.
wxChoice* buildOptionalTabWidthChoice(wxWindow* parent)
{
    auto* choice = new wxChoice(parent, wxID_ANY);
    choice->Append(wxString::Format("%s (%d)", SAME_AS_ALL_LANGUAGES, TAB_WIDTHS.back()));
    for(const int width : TAB_WIDTHS)
    {
        choice->Append(wxString::Format("%d", width));
    }
    return choice;
}

std::optional<int> getOptionalTabWidth(const wxChoice* choice)
{
    const int index = choice->GetSelection();
    if(index <= 0)
    {
        return std::nullopt;
    }
    return TAB_WIDTHS.at(static_cast<std::size_t>(index - 1));
}

void showOptionalTabWidth(wxChoice* choice, const std::optional<int>& value, int defaultValue)
{
    choice->SetString(0, wxString::Format("%s (%d)", SAME_AS_ALL_LANGUAGES, defaultValue));
    const int index = value ? findTabWidth(*value) : wxNOT_FOUND;
    choice->SetSelection(index != wxNOT_FOUND ? index + 1 : 0);
}

class GeneralSettingsPanel : public wxPanel
{
public:
    explicit GeneralSettingsPanel(wxWindow* parent);

private:
    void _showSettings();
    void _openThemesFolder();

    // The language whose settings the Editor group shows. Empty for All Languages.
    std::optional<Language> _getShownLanguage() const;
    void _changeLanguageSettings(const std::function<void(EditorOverridesModel&)>& change);

    std::vector<Language> _languages;

    wxRadioButton* _allDocuments;
    wxRadioButton* _unsavedDocuments;
    wxRadioButton* _noDocuments;
    wxStaticText* _font;
    wxChoice* _lightTheme;
    wxChoice* _darkTheme;
    wxCheckBox* _showAllThemes;
    wxChoice* _settingsFor;
    wxSimplebook* _editorPages;
    wxCheckBox* _useWordWrap;
    wxCheckBox* _showLineNumbers;
    wxChoice* _tabWidth;
    wxCheckBox* _indentUsingSpaces;
    wxChoice* _languageWordWrap;
    wxChoice* _languageLineNumbers;
    wxChoice* _languageTabWidth;
    wxChoice* _languageIndentUsingSpaces;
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
    _showAllThemes = new wxCheckBox(this, wxID_ANY, "Show All Themes");
    auto* openThemesFolder = new wxButton(this, wxID_ANY, "Open Themes Folder");
    openThemesFolder->SetBitmap(wxArtProvider::GetBitmapBundle(wxART_FOLDER_OPEN, wxART_BUTTON));

    _languages = DocumentManager::listLanguages();
    _settingsFor = new wxChoice(this, wxID_ANY);
    _settingsFor->Append("All Languages");
    for(const Language language : _languages)
    {
        _settingsFor->Append(SyntaxStyler::getDisplayName(language));
    }
    _settingsFor->SetSelection(0);

    // The book is as tall as its taller page, so the window keeps its size as the language changes.
    _editorPages = new wxSimplebook(this, wxID_ANY);
    auto* allLanguagesPage = new wxPanel(_editorPages, wxID_ANY);
    _useWordWrap = new wxCheckBox(allLanguagesPage, wxID_ANY, "Word Wrap");
    _showLineNumbers = new wxCheckBox(allLanguagesPage, wxID_ANY, "Line Numbers");
    _tabWidth = new wxChoice(allLanguagesPage, wxID_ANY);
    for(const int width : TAB_WIDTHS)
    {
        _tabWidth->Append(wxString::Format("%d", width));
    }
    _indentUsingSpaces = new wxCheckBox(allLanguagesPage, wxID_ANY, "Indent Using Spaces");

    auto* languagePage = new wxPanel(_editorPages, wxID_ANY);
    _languageWordWrap = buildOptionalBoolChoice(languagePage);
    _languageLineNumbers = buildOptionalBoolChoice(languagePage);
    _languageTabWidth = buildOptionalTabWidthChoice(languagePage);
    _languageIndentUsingSpaces = buildOptionalBoolChoice(languagePage);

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

    auto* themeOptions = new wxBoxSizer(wxVERTICAL);
    themeOptions->Add(_showAllThemes);
    themeOptions->Add(openThemesFolder, wxSizerFlags().Border(wxTOP, lineGap));

    auto* settingsFor = new wxBoxSizer(wxHORIZONTAL);
    auto* settingsForLabel = new wxStaticText(this, wxID_ANY, "Settings for:");
    settingsFor->Add(settingsForLabel, wxSizerFlags().CentreVertical());
    settingsFor->Add(_settingsFor, wxSizerFlags().CentreVertical().Border(wxLEFT, lineGap));

    auto* tabWidth = new wxBoxSizer(wxHORIZONTAL);
    tabWidth->Add(new wxStaticText(allLanguagesPage, wxID_ANY, "Tab Width:"), wxSizerFlags().CentreVertical());
    tabWidth->Add(_tabWidth, wxSizerFlags().CentreVertical().Border(wxLEFT, lineGap));

    auto* allLanguages = new wxBoxSizer(wxVERTICAL);
    allLanguages->Add(_useWordWrap);
    allLanguages->Add(_showLineNumbers, wxSizerFlags().Border(wxTOP, lineGap));
    allLanguages->Add(tabWidth, wxSizerFlags().Border(wxTOP, lineGap));
    allLanguages->Add(_indentUsingSpaces, wxSizerFlags().Border(wxTOP, lineGap));
    allLanguagesPage->SetSizer(allLanguages);

    auto* language = new wxFlexGridSizer(2, wxSize(FromDIP(8), lineGap));
    for(const auto& [label, choice] : {
            std::pair{ "Word Wrap:", _languageWordWrap },
            std::pair{ "Line Numbers:", _languageLineNumbers },
            std::pair{ "Tab Width:", _languageTabWidth },
            std::pair{ "Indent Using Spaces:", _languageIndentUsingSpaces },
        })
    {
        language->Add(new wxStaticText(languagePage, wxID_ANY, label), wxSizerFlags().Right().CentreVertical());
        language->Add(choice);
    }
    languagePage->SetSizer(language);

    _editorPages->AddPage(allLanguagesPage, wxEmptyString);
    _editorPages->AddPage(languagePage, wxEmptyString);

    auto* editor = new wxBoxSizer(wxVERTICAL);
    editor->Add(settingsFor);
    editor->Add(_editorPages, wxSizerFlags().Border(wxTOP, rowGap / 2));

    // Level with the Settings for label, which is centred on its list.
    const int editorLabelOffset =
        std::max(0, (_settingsFor->GetBestSize().GetHeight() - settingsForLabel->GetBestSize().GetHeight()) / 2);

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
    form->Add(themeOptions);
    form->Add(new wxStaticText(this, wxID_ANY, "Editor:"), wxSizerFlags().Right().Border(wxTOP, editorLabelOffset));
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
    _showAllThemes->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { _showSettings(); });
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
    _tabWidth->Bind(wxEVT_CHOICE,
                    [this](wxCommandEvent& event)
                    {
                        const int width = TAB_WIDTHS.at(static_cast<std::size_t>(event.GetSelection()));
                        EditorFrame::changeSettings(this,
                                                    [width](SettingsModel& settings) { settings.tabWidth = width; });
                    });
    _indentUsingSpaces->Bind(wxEVT_CHECKBOX,
                             [this](wxCommandEvent& event)
                             {
                                 const bool indentUsingSpaces = event.IsChecked();
                                 EditorFrame::changeSettings(this, [indentUsingSpaces](SettingsModel& settings)
                                                             { settings.indentUsingSpaces = indentUsingSpaces; });
                             });

    _settingsFor->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { _showSettings(); });
    _languageWordWrap->Bind(wxEVT_CHOICE,
                            [this](wxCommandEvent&)
                            {
                                const std::optional<bool> value = getOptionalBool(_languageWordWrap);
                                _changeLanguageSettings([&value](EditorOverridesModel& overrides)
                                                        { overrides.useWordWrap = value; });
                            });
    _languageLineNumbers->Bind(wxEVT_CHOICE,
                               [this](wxCommandEvent&)
                               {
                                   const std::optional<bool> value = getOptionalBool(_languageLineNumbers);
                                   _changeLanguageSettings([&value](EditorOverridesModel& overrides)
                                                           { overrides.showLineNumbers = value; });
                               });
    _languageTabWidth->Bind(wxEVT_CHOICE,
                            [this](wxCommandEvent&)
                            {
                                const std::optional<int> value = getOptionalTabWidth(_languageTabWidth);
                                _changeLanguageSettings([&value](EditorOverridesModel& overrides)
                                                        { overrides.tabWidth = value; });
                            });
    _languageIndentUsingSpaces->Bind(wxEVT_CHOICE,
                                     [this](wxCommandEvent&)
                                     {
                                         const std::optional<bool> value = getOptionalBool(_languageIndentUsingSpaces);
                                         _changeLanguageSettings([&value](EditorOverridesModel& overrides)
                                                                 { overrides.indentUsingSpaces = value; });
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

    const std::vector<ThemeModel> themes =
        ThemeManager::loadAll(ThemeManager::getThemesFolder(AppUtil::getDataFolder()));

    // A saved theme that's gone shows as the default, which the windows use in its place.
    const bool showAllThemes = _showAllThemes->GetValue();
    const auto showTheme = [&themes, showAllThemes](wxChoice* choice, Appearance appearance, const wxString& name,
                                                    const wxString& defaultName)
    {
        wxArrayString themeNames;
        for(const ThemeModel& theme :
            showAllThemes ? themes : ThemeManager::filterForAppearance(themes, appearance, name))
        {
            themeNames.Add(theme.name);
        }
        choice->Set(themeNames);
        const int index = choice->FindString(name, true);
        choice->SetSelection(index != wxNOT_FOUND ? index : choice->FindString(defaultName, true));
    };
    const SettingsModel defaults;
    showTheme(_lightTheme, Appearance::LIGHT, settings.lightTheme, defaults.lightTheme);
    showTheme(_darkTheme, Appearance::DARK, settings.darkTheme, defaults.darkTheme);

    _useWordWrap->SetValue(settings.useWordWrap);
    _showLineNumbers->SetValue(settings.showLineNumbers);
    _tabWidth->SetSelection(findTabWidth(settings.tabWidth));
    _indentUsingSpaces->SetValue(settings.indentUsingSpaces);

    const std::optional<Language> language = _getShownLanguage();
    _editorPages->ChangeSelection(language ? 1 : 0);
    if(language)
    {
        const auto found = settings.languageOverrides.find(*language);
        const EditorOverridesModel overrides =
            found != settings.languageOverrides.end() ? found->second : EditorOverridesModel{};
        showOptionalBool(_languageWordWrap, overrides.useWordWrap, settings.useWordWrap);
        showOptionalBool(_languageLineNumbers, overrides.showLineNumbers, settings.showLineNumbers);
        showOptionalTabWidth(_languageTabWidth, overrides.tabWidth, settings.tabWidth);
        showOptionalBool(_languageIndentUsingSpaces, overrides.indentUsingSpaces, settings.indentUsingSpaces);
    }

    _showStatusBar->SetValue(settings.showStatusBar);
    _hideTabBarWithOneTab->SetValue(!settings.showTabBarWithOneTab);
}

std::optional<Language> GeneralSettingsPanel::_getShownLanguage() const
{
    const int index = _settingsFor->GetSelection();
    if(index <= 0)
    {
        return std::nullopt;
    }
    return _languages.at(static_cast<std::size_t>(index - 1));
}

void GeneralSettingsPanel::_changeLanguageSettings(const std::function<void(EditorOverridesModel&)>& change)
{
    const std::optional<Language> language = _getShownLanguage();
    if(!language)
    {
        return;
    }
    EditorFrame::changeSettings(this, [&change, language](SettingsModel& settings)
                                { change(settings.languageOverrides[*language]); });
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
