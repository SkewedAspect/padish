//----------------------------------------------------------------------------------------------------------------------
// Settings Window
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>
#include <wx/arrstr.h>
#include <wx/artprov.h>
#include <wx/bmpbndl.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/config.h>
#include <wx/frame.h>
#include <wx/listbox.h>
#include <wx/panel.h>
#include <wx/radiobut.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/stc/stc.h>
#include <wx/toolbar.h>
#include <wx/utils.h>

// Clients
#include "clients/editorFrame.h"
#include "clients/editorView.h"
#include "clients/settingsWindow.h"
#include "clients/syntax.h"

// Managers
#include "managers/document.h"
#include "managers/settings.h"
#include "managers/theme.h"
#include "managers/update.h"

// Models
#include "models/editorSettings.h"
#include "models/language.h"
#include "models/settings.h"
#include "models/theme.h"

// Utils
#include "utils/app.h"
#include "utils/colour.h"
#include "utils/dialog.h"
#include "utils/font.h"
#include "utils/icon.h"

// Generated
#include "builtInIcons.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
constexpr const char* SAME_AS_EDITOR = "Same as Editor";

// Spacing in DIPs, as macOS lays out its own settings.
constexpr int MARGIN = 20;
constexpr int ROW_GAP = 16;
constexpr int LINE_GAP = 6;
constexpr int LABEL_GAP = 8;

// The macOS toolbar's icons are 32 points square, and macOS draws its own outline pictures in them about 21 points
// across. Font Awesome's solid pictures look heavier at the same size, so they're drawn smaller.
constexpr int PAGE_ICON_SIZE = 32;
constexpr double PAGE_PICTURE_SHARE = 17.0 / PAGE_ICON_SIZE;

// macOS draws the icons of pages that aren't selected in its secondary text colour, a grey that the text colour at 60%
// opacity matches.
constexpr unsigned char PAGE_ICON_ALPHA = 153;

wxBitmapBundle buildPageIcon(const char* iconSVG)
{
    const wxColour text = ColourUtil::toOpaqueRGB(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT),
                                                  wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
    const wxColour colour(text.Red(), text.Green(), text.Blue(), PAGE_ICON_ALPHA);
    return IconUtil::fromSVG(iconSVG, colour, PAGE_ICON_SIZE, PAGE_PICTURE_SHARE);
}

// On macOS, Settings is a frame with a toolbar tool per page, labelled with the page's name. An icon keeps the colour
// of the mode it was drawn in, so each page draws its tool's icon again when the system's colours change, whether
// Settings is shown or hidden. Elsewhere pages are tabs without icons, and there's no toolbar.
void followAppearance(wxWindow* panel, const wxString& pageName, const char* iconSVG)
{
    panel->Bind(wxEVT_SYS_COLOUR_CHANGED,
                [panel, pageName, iconSVG](wxSysColourChangedEvent& event)
                {
                    event.Skip();
                    const auto* frame = dynamic_cast<wxFrame*>(wxGetTopLevelParent(panel));
                    wxToolBar* toolBar = frame != nullptr ? frame->GetToolBar() : nullptr;
                    if(toolBar == nullptr)
                    {
                        return;
                    }
                    for(std::size_t position = 0; position < toolBar->GetToolsCount(); ++position)
                    {
                        const wxToolBarToolBase* tool = toolBar->GetToolByPos(static_cast<int>(position));
                        if(tool->GetLabel() == pageName)
                        {
                            toolBar->SetToolNormalBitmap(tool->GetId(), buildPageIcon(iconSVG));
                        }
                    }
                });
}

// Shows the saved settings now, then again after every change, whenever Settings comes to the front, and when light or
// dark mode changes. A change can also come from Format > Font... while Settings is open, themes from the themes folder
// while another app is in front, and the previews show the theme for the mode padish is in.
void followSettings(wxWindow* panel, const std::function<void()>& showSettings)
{
    showSettings();

    panel->Bind(wxEVT_SYS_COLOUR_CHANGED,
                [showSettings](wxSysColourChangedEvent& event)
                {
                    showSettings();
                    event.Skip();
                });

    // A panel lasts as long as its window, so the handlers can't outlive it. Every page has handlers on the same
    // window, so each passes the event on.
    wxWindow* window = wxGetTopLevelParent(panel);
    window->Bind(EVT_SETTINGS_CHANGED,
                 [showSettings](wxCommandEvent& event)
                 {
                     showSettings();
                     event.Skip();
                 });
    window->Bind(wxEVT_ACTIVATE,
                 [showSettings](wxActivateEvent& event)
                 {
                     if(event.GetActive())
                     {
                         showSettings();
                     }
                     event.Skip();
                 });
}

// A language's list for a setting that's on or off: Same as Editor, On, Off.
wxChoice* buildOptionalBoolChoice(wxWindow* parent)
{
    auto* choice = new wxChoice(parent, wxID_ANY);
    choice->Append(wxString::Format("%s (Off)", SAME_AS_EDITOR));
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
    choice->SetString(0, wxString::Format("%s (%s)", SAME_AS_EDITOR, defaultValue ? "On" : "Off"));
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

// A language's tab width list: Same as Editor, then the widths.
wxChoice* buildOptionalTabWidthChoice(wxWindow* parent)
{
    auto* choice = new wxChoice(parent, wxID_ANY);
    choice->Append(wxString::Format("%s (%d)", SAME_AS_EDITOR, TAB_WIDTHS.back()));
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
    choice->SetString(0, wxString::Format("%s (%d)", SAME_AS_EDITOR, defaultValue));
    const int index = value ? findTabWidth(*value) : wxNOT_FOUND;
    choice->SetSelection(index != wxNOT_FOUND ? index + 1 : 0);
}

// Such as "Hack 12 pt". An empty face is the default font, shown by its name.
wxString describeFont(const FontModel& font)
{
    return wxString::Format("%s %d pt", FontUtil::buildEditorFont(font.face, font.size).GetFaceName(), font.size);
}

// A short sample in a language, shown the way a tab would show it, with the theme for the mode padish is in. A
// theme takes the colours it leaves out from the system, so another mode's theme can't be shown as it would look. The
// sample can't be edited.
class SettingsPreview : public EditorView
{
public:
    explicit SettingsPreview(wxWindow* parent);

    void show(Language language, const SettingsModel& settings, const EditorSettingsModel& editorSettings);

private:
    std::optional<Language> _sampleLanguage;
};

wxString describePreview()
{
    return wxSystemSettings::GetAppearance().IsUsingDarkBackground() ? "Preview in dark mode:"
                                                                     : "Preview in light mode:";
}

// The label above a preview and the preview, below a page's other controls and as wide as the page.
void addPreview(wxSizer* layout, wxStaticText* label, SettingsPreview* preview)
{
    auto* column = new wxBoxSizer(wxVERTICAL);
    column->Add(label);
    column->AddSpacer(label->FromDIP(LINE_GAP));
    column->Add(preview, wxSizerFlags().Expand());

    const int margin = label->FromDIP(MARGIN);
    layout->Add(column, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT, margin));
    layout->AddSpacer(margin);
}

class GeneralSettingsPanel : public wxPanel
{
public:
    // onAccepted runs when the Windows dialog's OK button closes it.
    GeneralSettingsPanel(wxWindow* parent, bool canChooseAppearance, std::function<void()> onAccepted);

    // wxWidgets calls this on every page as OK closes the Windows dialog, and never on macOS or Linux.
    bool TransferDataFromWindow() override;

private:
    void _showSettings();

    std::function<void()> _onAccepted;

    wxRadioButton* _matchSystem;
    wxRadioButton* _light;
    wxRadioButton* _dark;
    wxRadioButton* _allDocuments;
    wxRadioButton* _unsavedDocuments;
    wxRadioButton* _noDocuments;
    wxCheckBox* _showStatusBar;
    wxCheckBox* _hideTabBarWithOneTab;

    // Only in copies that can update.
    wxCheckBox* _useAutomaticUpdates = nullptr;
};

// The defaults for every language.
class EditorSettingsPanel : public wxPanel
{
public:
    explicit EditorSettingsPanel(wxWindow* parent);

private:
    void _showSettings();
    void _openThemesFolder();

    wxStaticText* _font;
    wxChoice* _lightTheme;
    wxChoice* _darkTheme;
    wxCheckBox* _showAllThemes;
    wxCheckBox* _useWordWrap;
    wxCheckBox* _showLineNumbers;
    wxChoice* _tabWidth;
    wxCheckBox* _useSpacesForIndent;
    wxStaticText* _previewLabel;
    SettingsPreview* _preview;
};

// Each language's own settings, which replace the Editor page's for that language.
class LanguageSettingsPanel : public wxPanel
{
public:
    explicit LanguageSettingsPanel(wxWindow* parent);

private:
    void _showSettings();
    std::optional<Language> _getSelectedLanguage() const;
    void _changeLanguageSettings(const std::function<void(EditorOverridesModel&)>& change);

    std::vector<Language> _languages;

    wxListBox* _languageList;
    wxStaticText* _font;
    wxButton* _chooseFont;
    wxButton* _useEditorFont;
    wxChoice* _useWordWrap;
    wxChoice* _showLineNumbers;
    wxChoice* _tabWidth;
    wxChoice* _useSpacesForIndent;
    wxStaticText* _previewLabel;
    SettingsPreview* _preview;
};

// macOS shows each page's icon in the window's toolbar, and tints only its own images, so padish draws the icons in the
// colour of label text.
class SettingsPage : public wxPreferencesPage
{
public:
    using CreatePanel = std::function<wxWindow*(wxWindow* parent)>;

    SettingsPage(const char* name, const char* iconSVG, CreatePanel createPanel)
        : _name(name),
          _iconSVG(iconSVG),
          _createPanel(std::move(createPanel))
    {
    }

    wxString GetName() const override
    {
        return _name;
    }

    wxBitmapBundle GetIcon() const override
    {
        return buildPageIcon(_iconSVG);
    }

    wxWindow* CreateWindow(wxWindow* parent) override
    {
        wxWindow* panel = _createPanel(parent);
        followAppearance(panel, _name, _iconSVG);
        return panel;
    }

private:
    wxString _name;
    const char* _iconSVG;
    CreatePanel _createPanel;
};
}

//----------------------------------------------------------------------------------------------------------------------
// Preview
//----------------------------------------------------------------------------------------------------------------------

SettingsPreview::SettingsPreview(wxWindow* parent) : EditorView(parent, ThemeModel{})
{
    getEditor()->SetReadOnly(true);

    // A caret would suggest the sample can be edited.
    getEditor()->SetCaretStyle(wxSTC_CARETSTYLE_INVISIBLE);

    // Every sample fits, at the default font even with its long line wrapped. Without Word Wrap that line is meant to
    // run past the edge.
    getEditor()->SetUseHorizontalScrollBar(false);
    getEditor()->SetUseVerticalScrollBar(false);

    // Eleven lines at the default font. The page's controls set its width.
    SetMinSize(FromDIP(wxSize(300, 160)));
}

void SettingsPreview::show(Language language, const SettingsModel& settings, const EditorSettingsModel& editorSettings)
{
    if(language != _sampleLanguage)
    {
        _sampleLanguage = language;

        // The sample ends in a line break, which would show as an empty last line.
        std::string_view sample = SettingsManager::getPreviewSample(language);
        if(!sample.empty() && sample.back() == '\n')
        {
            sample.remove_suffix(1);
        }

        wxStyledTextCtrl* editor = getEditor();
        editor->SetReadOnly(false);
        editor->ClearAll();
        editor->AddTextRaw(sample.data(), static_cast<int>(sample.size()));
        editor->SetReadOnly(true);
        applyLanguage(language);
    }
    applyTheme(EditorFrame::loadTheme(settings));
    applyEditorSettings(editorSettings);
}

//----------------------------------------------------------------------------------------------------------------------
// General page
//----------------------------------------------------------------------------------------------------------------------

GeneralSettingsPanel::GeneralSettingsPanel(wxWindow* parent, bool canChooseAppearance, std::function<void()> onAccepted)
    : wxPanel(parent, wxID_ANY),
      _onAccepted(std::move(onAccepted))
{
    _matchSystem = new wxRadioButton(this, wxID_ANY, "Match System", wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
    _light = new wxRadioButton(this, wxID_ANY, "Light");
    _dark = new wxRadioButton(this, wxID_ANY, "Dark");
    _allDocuments = new wxRadioButton(this, wxID_ANY, "All Documents", wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
    _unsavedDocuments = new wxRadioButton(this, wxID_ANY, "Unsaved Documents");
    _noDocuments = new wxRadioButton(this, wxID_ANY, "No Documents");
    _showStatusBar = new wxCheckBox(this, wxID_ANY, "Status Bar");
    _hideTabBarWithOneTab = new wxCheckBox(this, wxID_ANY, "Hide Tab Bar With One Tab");

    const int lineGap = FromDIP(LINE_GAP);

    auto* appearance = new wxBoxSizer(wxVERTICAL);
    appearance->Add(_matchSystem);
    appearance->Add(_light, wxSizerFlags().Border(wxTOP, lineGap));
    appearance->Add(_dark, wxSizerFlags().Border(wxTOP, lineGap));
    if(!canChooseAppearance)
    {
        for(wxRadioButton* choice : { _matchSystem, _light, _dark })
        {
            choice->Disable();
        }
        auto* note = new wxStaticText(this, wxID_ANY, L"This system doesn’t let Padish choose.");
        note->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        appearance->Add(note, wxSizerFlags().Border(wxTOP, lineGap));
    }

    auto* restoreSession = new wxBoxSizer(wxVERTICAL);
    restoreSession->Add(_allDocuments);
    restoreSession->Add(_unsavedDocuments, wxSizerFlags().Border(wxTOP, lineGap));
    restoreSession->Add(_noDocuments, wxSizerFlags().Border(wxTOP, lineGap));

    auto* windows = new wxBoxSizer(wxVERTICAL);
    windows->Add(_showStatusBar);
    windows->Add(_hideTabBarWithOneTab, wxSizerFlags().Border(wxTOP, lineGap));

    // Labels on the left and controls on the right, as macOS lays out its own settings.
    auto* form = new wxFlexGridSizer(2, FromDIP(wxSize(LABEL_GAP, ROW_GAP)));
    form->Add(new wxStaticText(this, wxID_ANY, "Appearance:"), wxSizerFlags().Right());
    form->Add(appearance);
    form->Add(new wxStaticText(this, wxID_ANY, "Restore Session:"), wxSizerFlags().Right());
    form->Add(restoreSession);
    form->Add(new wxStaticText(this, wxID_ANY, "Windows:"), wxSizerFlags().Right());
    form->Add(windows);
    if(UpdateManager::isAvailable())
    {
        _useAutomaticUpdates = new wxCheckBox(this, wxID_ANY, "Check Automatically");
        form->Add(new wxStaticText(this, wxID_ANY, "Updates:"), wxSizerFlags().Right());
        form->Add(_useAutomaticUpdates);
        _useAutomaticUpdates->Bind(wxEVT_CHECKBOX,
                                   [this](wxCommandEvent& event)
                                   {
                                       const bool useAutomaticUpdates = event.IsChecked();
                                       EditorFrame::changeSettings(
                                           this, [useAutomaticUpdates](SettingsModel& settings)
                                           { settings.useAutomaticUpdates = useAutomaticUpdates; });
                                   });
    }

    // On macOS every page is as wide as the widest, so the narrower ones centre their controls.
    auto* layout = new wxBoxSizer(wxVERTICAL);
    layout->Add(form, wxSizerFlags().Border(wxALL, FromDIP(MARGIN)).CentreHorizontal());
    SetSizerAndFit(layout);

    for(const auto& [button, value] : {
            std::pair{ _matchSystem, AppAppearance::SYSTEM },
            std::pair{ _light, AppAppearance::LIGHT },
            std::pair{ _dark, AppAppearance::DARK },
        })
    {
        const AppAppearance choice = value;
        button->Bind(wxEVT_RADIOBUTTON,
                     [this, choice](wxCommandEvent&)
                     {
                         EditorFrame::changeSettings(this, [choice](SettingsModel& settings)
                                                     { settings.appearance = choice; });
                     });
    }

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

    followSettings(this, [this] { _showSettings(); });
}

void GeneralSettingsPanel::_showSettings()
{
    const SettingsModel settings = SettingsManager::load(*wxConfig::Get());
    switch(settings.appearance)
    {
        case AppAppearance::SYSTEM:
            _matchSystem->SetValue(true);
            break;
        case AppAppearance::LIGHT:
            _light->SetValue(true);
            break;
        case AppAppearance::DARK:
            _dark->SetValue(true);
            break;
    }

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

    _showStatusBar->SetValue(settings.showStatusBar);
    _hideTabBarWithOneTab->SetValue(!settings.showTabBarWithOneTab);
    if(_useAutomaticUpdates != nullptr)
    {
        _useAutomaticUpdates->SetValue(settings.useAutomaticUpdates);
    }
}

bool GeneralSettingsPanel::TransferDataFromWindow()
{
    _onAccepted();
    return true;
}

//----------------------------------------------------------------------------------------------------------------------
// Editor page
//----------------------------------------------------------------------------------------------------------------------

EditorSettingsPanel::EditorSettingsPanel(wxWindow* parent) : wxPanel(parent, wxID_ANY)
{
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

    _useWordWrap = new wxCheckBox(this, wxID_ANY, "Word Wrap");
    _showLineNumbers = new wxCheckBox(this, wxID_ANY, "Line Numbers");
    _tabWidth = new wxChoice(this, wxID_ANY);
    for(const int width : TAB_WIDTHS)
    {
        _tabWidth->Append(wxString::Format("%d", width));
    }
    _useSpacesForIndent = new wxCheckBox(this, wxID_ANY, "Indent Using Spaces");

    const int lineGap = FromDIP(LINE_GAP);

    auto* font = new wxBoxSizer(wxHORIZONTAL);
    font->Add(_font, wxSizerFlags().CentreVertical());
    font->Add(chooseFont, wxSizerFlags().CentreVertical().Border(wxLEFT, lineGap));

    auto* themeOptions = new wxBoxSizer(wxVERTICAL);
    themeOptions->Add(_showAllThemes);
    themeOptions->Add(openThemesFolder, wxSizerFlags().Border(wxTOP, lineGap));

    auto* tabWidth = new wxBoxSizer(wxHORIZONTAL);
    tabWidth->Add(new wxStaticText(this, wxID_ANY, "Tab Width:"), wxSizerFlags().CentreVertical());
    tabWidth->Add(_tabWidth, wxSizerFlags().CentreVertical().Border(wxLEFT, lineGap));

    auto* editing = new wxBoxSizer(wxVERTICAL);
    editing->Add(_useWordWrap);
    editing->Add(_showLineNumbers, wxSizerFlags().Border(wxTOP, lineGap));
    editing->Add(tabWidth, wxSizerFlags().Border(wxTOP, lineGap));
    editing->Add(_useSpacesForIndent, wxSizerFlags().Border(wxTOP, lineGap));

    auto* form = new wxFlexGridSizer(2, FromDIP(wxSize(LABEL_GAP, ROW_GAP)));
    form->Add(new wxStaticText(this, wxID_ANY, "Font:"), wxSizerFlags().Right().CentreVertical());
    form->Add(font);
    form->Add(new wxStaticText(this, wxID_ANY, "Light Mode Theme:"), wxSizerFlags().Right().CentreVertical());
    form->Add(_lightTheme);
    form->Add(new wxStaticText(this, wxID_ANY, "Dark Mode Theme:"), wxSizerFlags().Right().CentreVertical());
    form->Add(_darkTheme);
    form->AddSpacer(0);
    form->Add(themeOptions);
    form->Add(new wxStaticText(this, wxID_ANY, "Editing:"), wxSizerFlags().Right());
    form->Add(editing);

    _previewLabel = new wxStaticText(this, wxID_ANY, describePreview());
    _preview = new SettingsPreview(this);

    auto* layout = new wxBoxSizer(wxVERTICAL);
    layout->Add(form, wxSizerFlags().Border(wxALL, FromDIP(MARGIN)).CentreHorizontal());
    addPreview(layout, _previewLabel, _preview);
    SetSizerAndFit(layout);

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
    _useSpacesForIndent->Bind(wxEVT_CHECKBOX,
                              [this](wxCommandEvent& event)
                              {
                                  const bool useSpacesForIndent = event.IsChecked();
                                  EditorFrame::changeSettings(this, [useSpacesForIndent](SettingsModel& settings)
                                                              { settings.useSpacesForIndent = useSpacesForIndent; });
                              });

    followSettings(this, [this] { _showSettings(); });
}

void EditorSettingsPanel::_showSettings()
{
    const SettingsModel settings = SettingsManager::load(*wxConfig::Get());

    _font->SetLabelText(describeFont(FontModel{ settings.fontFace, settings.fontSize }));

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
    _useSpacesForIndent->SetValue(settings.useSpacesForIndent);

    _previewLabel->SetLabel(describePreview());
    _preview->show(Language::CPP, settings, SettingsManager::resolveDefaultEditorSettings(settings));
}

void EditorSettingsPanel::_openThemesFolder()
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
// Languages page
//----------------------------------------------------------------------------------------------------------------------

LanguageSettingsPanel::LanguageSettingsPanel(wxWindow* parent) : wxPanel(parent, wxID_ANY)
{
    _languages = DocumentManager::listLanguages();
    wxArrayString languageNames;
    for(const Language language : _languages)
    {
        languageNames.Add(SyntaxStyler::getDisplayName(language));
    }
    _languageList =
        new wxListBox(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(160, 240)), languageNames, wxLB_SINGLE);
    _languageList->SetSelection(0);

    // The buttons go under the font's name, so the lists below stay their own width.
    _font = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                             wxST_NO_AUTORESIZE | wxST_ELLIPSIZE_END);
    _chooseFont = new wxButton(this, wxID_ANY, L"Choose…");
    _useEditorFont = new wxButton(this, wxID_ANY, SAME_AS_EDITOR);
    _useEditorFont->SetBitmap(wxArtProvider::GetBitmapBundle(wxART_UNDO, wxART_BUTTON));

    _useWordWrap = buildOptionalBoolChoice(this);
    _showLineNumbers = buildOptionalBoolChoice(this);
    _tabWidth = buildOptionalTabWidthChoice(this);
    _useSpacesForIndent = buildOptionalBoolChoice(this);

    auto* fontButtons = new wxBoxSizer(wxHORIZONTAL);
    fontButtons->Add(_chooseFont);
    fontButtons->Add(_useEditorFont, wxSizerFlags().Border(wxLEFT, FromDIP(LINE_GAP)));

    auto* form = new wxFlexGridSizer(2, FromDIP(wxSize(LABEL_GAP, LINE_GAP)));
    form->Add(new wxStaticText(this, wxID_ANY, "Font:"), wxSizerFlags().Right().CentreVertical());
    form->Add(_font, wxSizerFlags().Expand().CentreVertical());
    form->AddSpacer(0);
    form->Add(fontButtons, wxSizerFlags().Border(wxBOTTOM, FromDIP(ROW_GAP - LINE_GAP)));
    for(const auto& [label, choice] : {
            std::pair{ "Word Wrap:", _useWordWrap },
            std::pair{ "Line Numbers:", _showLineNumbers },
            std::pair{ "Tab Width:", _tabWidth },
            std::pair{ "Indent Using Spaces:", _useSpacesForIndent },
        })
    {
        form->Add(new wxStaticText(this, wxID_ANY, label), wxSizerFlags().Right().CentreVertical());
        form->Add(choice, wxSizerFlags().Expand());
    }

    auto* columns = new wxBoxSizer(wxHORIZONTAL);
    columns->Add(_languageList);
    columns->Add(form, wxSizerFlags().Border(wxLEFT, FromDIP(MARGIN)));

    _previewLabel = new wxStaticText(this, wxID_ANY, describePreview());
    _preview = new SettingsPreview(this);

    auto* layout = new wxBoxSizer(wxVERTICAL);
    layout->Add(columns, wxSizerFlags().Border(wxALL, FromDIP(MARGIN)).CentreHorizontal());
    addPreview(layout, _previewLabel, _preview);
    SetSizerAndFit(layout);

    _languageList->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { _showSettings(); });
    _chooseFont->Bind(
        wxEVT_BUTTON,
        [this](wxCommandEvent&)
        {
            const std::optional<Language> language = _getSelectedLanguage();
            if(!language)
            {
                return;
            }
            const SettingsModel settings = SettingsManager::load(*wxConfig::Get());
            const std::optional<FontModel> font =
                EditorFrame::askForFont(this, SettingsManager::resolveEditorSettings(settings, *language, {}, {}).font);
            if(font)
            {
                _changeLanguageSettings([&font](EditorOverridesModel& overrides) { overrides.font = font; });
            }
        });
    _useEditorFont->Bind(wxEVT_BUTTON, [this](wxCommandEvent&)
                         { _changeLanguageSettings([](EditorOverridesModel& overrides) { overrides.font.reset(); }); });
    _useWordWrap->Bind(wxEVT_CHOICE,
                       [this](wxCommandEvent&)
                       {
                           const std::optional<bool> value = getOptionalBool(_useWordWrap);
                           _changeLanguageSettings([&value](EditorOverridesModel& overrides)
                                                   { overrides.useWordWrap = value; });
                       });
    _showLineNumbers->Bind(wxEVT_CHOICE,
                           [this](wxCommandEvent&)
                           {
                               const std::optional<bool> value = getOptionalBool(_showLineNumbers);
                               _changeLanguageSettings([&value](EditorOverridesModel& overrides)
                                                       { overrides.showLineNumbers = value; });
                           });
    _tabWidth->Bind(wxEVT_CHOICE,
                    [this](wxCommandEvent&)
                    {
                        const std::optional<int> value = getOptionalTabWidth(_tabWidth);
                        _changeLanguageSettings([&value](EditorOverridesModel& overrides)
                                                { overrides.tabWidth = value; });
                    });
    _useSpacesForIndent->Bind(wxEVT_CHOICE,
                              [this](wxCommandEvent&)
                              {
                                  const std::optional<bool> value = getOptionalBool(_useSpacesForIndent);
                                  _changeLanguageSettings([&value](EditorOverridesModel& overrides)
                                                          { overrides.useSpacesForIndent = value; });
                              });

    followSettings(this, [this] { _showSettings(); });
}

void LanguageSettingsPanel::_showSettings()
{
    // The list can lose its selection, such as to a click below the last language.
    const std::optional<Language> language = _getSelectedLanguage();
    for(wxChoice* choice : { _useWordWrap, _showLineNumbers, _tabWidth, _useSpacesForIndent })
    {
        choice->Enable(language.has_value());
    }

    const SettingsModel settings = SettingsManager::load(*wxConfig::Get());
    EditorOverridesModel overrides;
    if(language)
    {
        const auto found = settings.languageOverrides.find(*language);
        if(found != settings.languageOverrides.end())
        {
            overrides = found->second;
        }
    }
    showOptionalBool(_useWordWrap, overrides.useWordWrap, settings.useWordWrap);
    showOptionalBool(_showLineNumbers, overrides.showLineNumbers, settings.showLineNumbers);
    showOptionalTabWidth(_tabWidth, overrides.tabWidth, settings.tabWidth);
    showOptionalBool(_useSpacesForIndent, overrides.useSpacesForIndent, settings.useSpacesForIndent);
    _font->SetLabelText(overrides.font
                            ? describeFont(*overrides.font)
                            : wxString::Format("%s (%s)", SAME_AS_EDITOR,
                                               describeFont(FontModel{ settings.fontFace, settings.fontSize })));
    _chooseFont->Enable(language.has_value());
    _useEditorFont->Enable(overrides.font.has_value());

    _previewLabel->SetLabel(describePreview());
    if(language)
    {
        _preview->show(*language, settings, SettingsManager::resolveEditorSettings(settings, *language, {}, {}));
    }
}

std::optional<Language> LanguageSettingsPanel::_getSelectedLanguage() const
{
    const int index = _languageList->GetSelection();
    if(index == wxNOT_FOUND)
    {
        return std::nullopt;
    }
    return _languages.at(static_cast<std::size_t>(index));
}

void LanguageSettingsPanel::_changeLanguageSettings(const std::function<void(EditorOverridesModel&)>& change)
{
    const std::optional<Language> language = _getSelectedLanguage();
    if(!language)
    {
        _showSettings();
        return;
    }
    EditorFrame::changeSettings(this, [&change, language](SettingsModel& settings)
                                { change(settings.languageOverrides[*language]); });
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
        _editor->AddPage(
            std::make_unique<SettingsPage>(
                "General", GEAR_ICON_SVG, [this](wxWindow* parent)
                { return new GeneralSettingsPanel(parent, _canChooseAppearance, [this] { _isAccepted = true; }); })
                .release());
        _editor->AddPage(std::make_unique<SettingsPage>("Editor", PEN_TO_SQUARE_ICON_SVG, [](wxWindow* parent)
                                                        { return new EditorSettingsPanel(parent); })
                             .release());
        _editor->AddPage(std::make_unique<SettingsPage>("Languages", CODE_ICON_SVG, [](wxWindow* parent)
                                                        { return new LanguageSettingsPanel(parent); })
                             .release());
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
    // On Windows, wxPreferencesEditor is a modal dialog with OK and Cancel, though each change still takes effect as
    // it's made, and Show() returns once it closes. Cancel puts back the settings it opened with.
    if(!wxPreferencesEditor::ShouldApplyChangesImmediately())
    {
        const SettingsModel opened = SettingsManager::load(*wxConfig::Get());
        _isAccepted = false;
        _editor->Show(_opener);
        if(!_isAccepted)
        {
            EditorFrame::changeSettings(_opener, [&opened](SettingsModel& settings) { settings = opened; });
        }
        return;
    }
    _editor->Show(_opener);
}

//----------------------------------------------------------------------------------------------------------------------
