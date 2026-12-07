//----------------------------------------------------------------------------------------------------------------------
// Editor Frame Menus
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <vector>
#include <wx/control.h>
#include <wx/filename.h>
#include <wx/menu.h>
#include <wx/utils.h>

// Clients
#include "clients/appInfo.h"
#include "clients/appSettings.h"
#include "clients/documentLabels.h"
#include "clients/editorFrame.h"
#include "clients/editorFrameCommands.h"
#include "clients/fontDialog.h"

// Managers
#include "managers/document.h"
#include "managers/settings.h"
#include "managers/update.h"

// Models
#include "models/editorSettings.h"
#include "models/language.h"

// Utils
#include "utils/dialog.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// Open Recent's files take the IDs from RECENT_FILE, Format > Tab Width's the IDs after those, one per width in
// TAB_WIDTHS, and View > Language's the IDs after those, one per language.
constexpr int RECENT_FILE_LAST = RECENT_FILE + static_cast<int>(SettingsManager::MAX_RECENT_FILES) - 1;
constexpr int TAB_WIDTH_FIRST = RECENT_FILE_LAST + 1;
constexpr int LANGUAGE_FIRST = TAB_WIDTH_FIRST + static_cast<int>(TAB_WIDTHS.size());

// A Format > Line Endings item, with the line ending it converts to.
struct LineEndingCommand
{
    int command;
    LineEnding lineEnding;
    const char* label;
};

constexpr std::array LINE_ENDING_COMMANDS = {
    LineEndingCommand{ LINE_ENDING_LF, LineEnding::LF, "&LF (macOS, Linux)" },
    LineEndingCommand{ LINE_ENDING_CRLF, LineEnding::CRLF, "&CRLF (Windows)" },
    LineEndingCommand{ LINE_ENDING_CR, LineEnding::CR, "C&R (classic Mac OS)" },
};

// A Format > Encoding or File > Reopen with Encoding item, with the encoding it chooses.
struct EncodingCommand
{
    int command;
    Encoding encoding;
};

// Format > Encoding chooses what saving writes, so its items are radio items, checked by the tab's.
constexpr std::array CHANGE_ENCODING_COMMANDS = {
    EncodingCommand{ ENCODING_UTF8, Encoding::UTF8 },
    EncodingCommand{ ENCODING_UTF8_BOM, Encoding::UTF8_BOM },
    EncodingCommand{ ENCODING_UTF16LE, Encoding::UTF16LE_BOM },
    EncodingCommand{ ENCODING_UTF16BE, Encoding::UTF16BE_BOM },
    EncodingCommand{ ENCODING_WINDOWS_1252, Encoding::WINDOWS_1252 },
};

// File > Reopen with Encoding reads the file again in the encoding chosen. UTF-8 reads the same with a BOM or without,
// and the tab keeps what the file has, so it's offered once.
constexpr std::array REOPEN_ENCODING_COMMANDS = {
    EncodingCommand{ REOPEN_UTF8, Encoding::UTF8 },
    EncodingCommand{ REOPEN_UTF16LE, Encoding::UTF16LE_BOM },
    EncodingCommand{ REOPEN_UTF16BE, Encoding::UTF16BE_BOM },
    EncodingCommand{ REOPEN_WINDOWS_1252, Encoding::WINDOWS_1252 },
};

// Each file's name, followed by its folder's name when another file in the list has the same name, as macOS does.
std::vector<wxString> formatRecentFileLabels(const std::vector<wxString>& paths)
{
    std::vector<wxString> names;
    names.reserve(paths.size());
    for(const wxString& path : paths)
    {
        names.push_back(wxFileName(path).GetFullName());
    }

    std::vector<wxString> labels;
    labels.reserve(paths.size());
    for(std::size_t index = 0; index < paths.size(); ++index)
    {
        wxString label = names[index];
        if(std::count(names.begin(), names.end(), label) > 1)
        {
            const wxArrayString folders = wxFileName(paths[index]).GetDirs();
            label += L" — " + (folders.empty() ? wxString("/") : folders.Last());
        }

        // An & in a menu label marks the letter after it as the item's mnemonic.
        labels.push_back(wxControl::EscapeMnemonics(label));
    }
    return labels;
}

// Font, Word Wrap, Tab Width, Indent Using Spaces and Line Numbers set the tab's own value, never a default: only the
// Settings window changes those.
void changeOverrides(EditorPanel& panel, const std::function<void(EditorOverridesModel&)>& change)
{
    EditorOverridesModel overrides = panel.getOverrides();
    change(overrides);
    panel.setOverrides(overrides);
}
}

//----------------------------------------------------------------------------------------------------------------------
// Menus
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::_buildMenuBar()
{
    auto* menuBar = new wxMenuBar();
    menuBar->Append(_buildFileMenu(), "&File");
    menuBar->Append(_buildEditMenu(), "&Edit");
    menuBar->Append(_buildFormatMenu(), "F&ormat");
    menuBar->Append(_buildViewMenu(), "&View");
    menuBar->Append(_buildHelpMenu(), "&Help");
    SetMenuBar(menuBar);

#ifdef __WXOSX__
    // Mac apps put it in the app menu, after About.
    if(UpdateManager::isAvailable())
    {
        menuBar->OSXGetAppleMenu()->Insert(1, CHECK_FOR_UPDATES, "Check for Updates...");
    }
#endif
}

wxMenu* EditorFrame::_buildFileMenu()
{
    auto* menu = new wxMenu();
    menu->Append(NEW_TAB, "New &Tab\tCtrl+T");
    menu->Append(wxID_NEW, "&New Window\tCtrl+N");
    menu->Append(wxID_OPEN);
    _recentFilesMenu = new wxMenu();
    menu->AppendSubMenu(_recentFilesMenu, "Open &Recent");
    _updateRecentFilesMenu();
    menu->AppendSeparator();
    menu->Append(wxID_CLOSE, "&Close Tab\tCtrl+W");
    menu->Append(CLOSE_WINDOW, "Close &Window\tCtrl+Shift+W");
    menu->Append(wxID_SAVE);
    menu->Append(wxID_SAVEAS);
    menu->Append(RELOAD_FROM_DISK, "Reload from &Disk");
    auto* reopenMenu = new wxMenu();
    for(const EncodingCommand& item : REOPEN_ENCODING_COMMANDS)
    {
        reopenMenu->Append(item.command, DocumentLabels::formatEncoding(item.encoding));
    }
    menu->AppendSubMenu(reopenMenu, "Reopen with &Encoding");
    menu->AppendSeparator();
    menu->Append(wxID_PRINT_SETUP, "Page Set&up...\tCtrl+Shift+P");
    menu->Append(wxID_PREVIEW, "Print Pre&view");
    menu->Append(wxID_PRINT, "&Print...\tCtrl+P");
    menu->AppendSeparator();
    menu->Append(wxID_EXIT);

    _bindTabCommand(NEW_TAB, [this](EditorPanel&) { _addPanel(); });

    Bind(wxEVT_MENU, [](wxCommandEvent&) { (new EditorFrame())->Show(); }, wxID_NEW);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _onOpen(); }, wxID_OPEN);

    // Both commands rebuild the Open Recent menu, which would delete the item whose command is still running.
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent& event)
        {
            const std::vector<wxString> paths = AppSettings::loadRecentFiles();
            const auto index = static_cast<std::size_t>(event.GetId() - RECENT_FILE);
            if(index < paths.size())
            {
                CallAfter([this, path = paths[index]] { _openRecentFile(path); });
            }
        },
        RECENT_FILE, RECENT_FILE_LAST);
    Bind(
        wxEVT_MENU, [this](wxCommandEvent&) { CallAfter([] { AppSettings::clearRecentFiles(); }); },
        CLEAR_RECENT_FILES);

    // While another window is in front, Close Tab and Close Window close that window.
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            if(!_closeWindowInFront())
            {
                _closePanel(_getActivePanel());
            }
        },
        wxID_CLOSE);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            if(!_closeWindowInFront())
            {
                Close();
            }
        },
        CLOSE_WINDOW);

    _bindTabCommand(wxID_SAVE, [](EditorPanel& panel) { panel.save(); });
    _bindTabCommand(wxID_SAVEAS, [](EditorPanel& panel) { panel.saveAs(); });
    _bindTabCommand(
        RELOAD_FROM_DISK, [this](EditorPanel& panel) { _reloadFromDisk(&panel); },
        [](wxUpdateUIEvent&, const EditorPanel& panel)
        { return !panel.getDocument().path.empty() && panel.isModified(); });

    // Reopening reads the file again in the encoding chosen, with no question, since Undo brings back the text before.
    for(const EncodingCommand& item : REOPEN_ENCODING_COMMANDS)
    {
        _bindTabCommand(
            item.command, [this, item](EditorPanel& panel) { _reloadFromDisk(&panel, item.encoding); },
            [](wxUpdateUIEvent&, const EditorPanel& panel) { return !panel.getDocument().path.empty(); });
    }

    // PadishApp keeps the page set up for every window, so it answers these.
    for(const int command : { wxID_PRINT_SETUP, wxID_PREVIEW, wxID_PRINT })
    {
        _bindTabCommandUpdate(command);
    }
    return menu;
}

wxMenu* EditorFrame::_buildEditMenu()
{
    auto* menu = new wxMenu();
    menu->Append(wxID_UNDO);
    menu->Append(wxID_REDO);
    menu->AppendSeparator();
    menu->Append(wxID_CUT);
    menu->Append(wxID_COPY);
    menu->Append(wxID_PASTE);
    menu->Append(wxID_SELECTALL);
    menu->AppendSeparator();
    menu->Append(wxID_FIND);
    menu->Append(FIND_NEXT, "Find &Next\tCtrl+G");
    menu->Append(FIND_PREVIOUS, "Find &Previous\tCtrl+Shift+G");

    // The stock shortcut for Replace is Ctrl+H, which on macOS is Cmd+H, Hide.
    menu->Append(wxID_REPLACE, "Rep&lace...\tCtrl+Alt+F");
    menu->AppendSeparator();
    menu->Append(GO_TO_LINE, "&Go To Line...\tCtrl+L");

    // On macOS, wxWidgets moves this to the app menu, along with the separator before it. PadishApp opens the window.
    menu->AppendSeparator();
    menu->Append(wxID_PREFERENCES, "&Settings...\tCtrl+,");

    // Cut, Copy, Paste and Select All go to whichever control has focus, but wxWidgets sends Undo and Redo to the frame
    // even when a text field in the find dialog has focus.
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            wxStyledTextCtrl* editor = _getActivePanel()->getEditor();
            if(FindFocus() == editor)
            {
                editor->Undo();
            }
        },
        wxID_UNDO);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            wxStyledTextCtrl* editor = _getActivePanel()->getEditor();
            if(FindFocus() == editor)
            {
                editor->Redo();
            }
        },
        wxID_REDO);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _getActivePanel()->getEditor()->Cut(); }, wxID_CUT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _getActivePanel()->getEditor()->Copy(); }, wxID_COPY);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _getActivePanel()->getEditor()->Paste(); }, wxID_PASTE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _getActivePanel()->getEditor()->SelectAll(); }, wxID_SELECTALL);

    _bindTabCommand(wxID_FIND, [this](EditorPanel&) { _openFindDialog(false); });
    _bindTabCommand(FIND_NEXT, [this](EditorPanel&) { _findAgain(FindDirection::NEXT); });
    _bindTabCommand(FIND_PREVIOUS, [this](EditorPanel&) { _findAgain(FindDirection::PREVIOUS); });
    _bindTabCommand(wxID_REPLACE, [this](EditorPanel&) { _openFindDialog(true); });
    _bindTabCommand(GO_TO_LINE, [this](EditorPanel&) { _goToLine(); });
    return menu;
}

wxMenu* EditorFrame::_buildFormatMenu()
{
    auto* menu = new wxMenu();
    menu->Append(wxID_SELECT_FONT, "&Font...");
    menu->AppendCheckItem(WORD_WRAP, "&Word Wrap");

    // Check items, not radio items: a width a modeline sets may be none of these, and a radio group always has one
    // checked.
    auto* tabWidthMenu = new wxMenu();
    for(std::size_t index = 0; index < TAB_WIDTHS.size(); ++index)
    {
        tabWidthMenu->AppendCheckItem(TAB_WIDTH_FIRST + static_cast<int>(index),
                                      wxString::Format("&%d", TAB_WIDTHS.at(index)));
    }
    menu->AppendSubMenu(tabWidthMenu, "&Tab Width");
    menu->AppendCheckItem(INDENT_USING_SPACES, "&Indent Using Spaces");
    auto* lineEndingMenu = new wxMenu();
    for(const LineEndingCommand& item : LINE_ENDING_COMMANDS)
    {
        lineEndingMenu->AppendRadioItem(item.command, item.label);
    }
    menu->AppendSubMenu(lineEndingMenu, "&Line Endings");
    auto* encodingMenu = new wxMenu();
    for(const EncodingCommand& item : CHANGE_ENCODING_COMMANDS)
    {
        encodingMenu->AppendRadioItem(item.command, DocumentLabels::formatEncoding(item.encoding));
    }
    menu->AppendSubMenu(encodingMenu, "&Encoding");
    menu->AppendSeparator();
    menu->Append(USE_DEFAULT_SETTINGS, "Use &Default Settings");

    _bindTabCommand(wxID_SELECT_FONT,
                    [this](EditorPanel& panel)
                    {
                        const std::optional<FontModel> font =
                            FontDialog::askForFont(this, panel.getEditorSettings().font);
                        if(font)
                        {
                            changeOverrides(panel, [&font](EditorOverridesModel& overrides) { overrides.font = font; });
                        }
                    });
    _bindOverrideToggle(WORD_WRAP, &EditorSettingsModel::useWordWrap, &EditorOverridesModel::useWordWrap);
    for(std::size_t index = 0; index < TAB_WIDTHS.size(); ++index)
    {
        const int width = TAB_WIDTHS.at(index);
        _bindTabCommand(
            TAB_WIDTH_FIRST + static_cast<int>(index), [width](EditorPanel& panel)
            { changeOverrides(panel, [width](EditorOverridesModel& overrides) { overrides.tabWidth = width; }); },
            [width](wxUpdateUIEvent& event, const EditorPanel& panel)
            {
                event.Check(panel.getEditorSettings().tabWidth == width);
                return true;
            });
    }
    _bindOverrideToggle(INDENT_USING_SPACES, &EditorSettingsModel::useSpacesForIndent,
                        &EditorOverridesModel::useSpacesForIndent);

    // The checked item is the ending new lines get. Choosing one converts every line, even when it's already checked,
    // which is how a file with mixed endings gets one kind.
    for(const LineEndingCommand& item : LINE_ENDING_COMMANDS)
    {
        _bindTabCommand(
            item.command, [item](EditorPanel& panel) { panel.convertLineEndings(item.lineEnding); },
            [item](wxUpdateUIEvent& event, const EditorPanel& panel)
            {
                event.Check(panel.getNewLineEnding() == item.lineEnding);
                return true;
            });
    }

    // The checked encoding is the one saving writes. Choosing another leaves the tab unsaved until the next save.
    for(const EncodingCommand& item : CHANGE_ENCODING_COMMANDS)
    {
        _bindTabCommand(
            item.command,
            [item](EditorPanel& panel)
            {
                if(panel.getDocument().encoding != item.encoding)
                {
                    panel.changeEncoding(item.encoding);
                }
            },
            [item](wxUpdateUIEvent& event, const EditorPanel& panel)
            {
                event.Check(panel.getDocument().encoding == item.encoding);
                return true;
            });
    }

    _bindTabCommand(
        USE_DEFAULT_SETTINGS, [](EditorPanel& panel) { panel.setOverrides(EditorOverridesModel{}); },
        [](wxUpdateUIEvent&, const EditorPanel& panel) { return panel.getOverrides() != EditorOverridesModel{}; });
    return menu;
}

wxMenu* EditorFrame::_buildViewMenu()
{
    auto* menu = new wxMenu();
    menu->Append(wxID_ZOOM_IN, "Zoom &In\tCtrl+=");
    menu->Append(wxID_ZOOM_OUT, "Zoom &Out\tCtrl+-");
    menu->Append(wxID_ZOOM_100, "&Actual Size\tCtrl+0");
    menu->AppendSeparator();
    menu->AppendSubMenu(_buildLanguageMenu(), "Lan&guage");
    menu->AppendCheckItem(LINE_NUMBERS, "&Line Numbers");
    menu->AppendCheckItem(STATUS_BAR, "&Status Bar");
    menu->AppendSeparator();
    menu->Append(NEXT_TAB, "Show &Next Tab\tCtrl+Shift+]");
    menu->Append(PREVIOUS_TAB, "Show &Previous Tab\tCtrl+Shift+[");

    _bindTabCommand(wxID_ZOOM_IN, [](EditorPanel& panel) { panel.getEditor()->ZoomIn(); });
    _bindTabCommand(wxID_ZOOM_OUT, [](EditorPanel& panel) { panel.getEditor()->ZoomOut(); });
    _bindTabCommand(wxID_ZOOM_100, [](EditorPanel& panel) { panel.getEditor()->SetZoom(0); });
    _bindOverrideToggle(LINE_NUMBERS, &EditorSettingsModel::showLineNumbers, &EditorOverridesModel::showLineNumbers);

    // This window's own value, not the default.
    _bindTabCommand(
        STATUS_BAR,
        [this](EditorPanel&)
        {
            _showStatusBar = !GetStatusBar()->IsShown();
            _updateStatusBar(AppSettings::load());
            _sendAppEvent(EVT_SAVE_SESSION_SOON);
        },
        [this](wxUpdateUIEvent& event, const EditorPanel&)
        {
            event.Check(GetStatusBar()->IsShown());
            return true;
        });

    _bindTabCommand(NEXT_TAB, [this](EditorPanel&) { _notebook->AdvanceSelection(true); });
    _bindTabCommand(PREVIOUS_TAB, [this](EditorPanel&) { _notebook->AdvanceSelection(false); });
    return menu;
}

// Check items, not radio items: while Automatic is checked, no language is.
wxMenu* EditorFrame::_buildLanguageMenu()
{
    auto* menu = new wxMenu();
    menu->AppendCheckItem(AUTOMATIC_LANGUAGE, "&Automatic");
    menu->AppendSeparator();
    for(std::size_t index = 0; index < LANGUAGES.size(); ++index)
    {
        menu->AppendCheckItem(LANGUAGE_FIRST + static_cast<int>(index),
                              DocumentLabels::formatLanguage(LANGUAGES[index]));
    }

    // Automatic is checked while the active tab has no language chosen, and names the one it has instead. Choosing a
    // language keeps it for the tab, even when it's the detected one.
    _bindTabCommand(
        AUTOMATIC_LANGUAGE, [](EditorPanel& panel) { panel.setLanguage(std::nullopt); },
        [](wxUpdateUIEvent& event, const EditorPanel& panel)
        {
            event.SetText(
                wxString::Format("&Automatic (%s)", DocumentLabels::formatLanguage(panel.getDetectedLanguage())));
            event.Check(!panel.getChosenLanguage());
            return true;
        });
    for(std::size_t index = 0; index < LANGUAGES.size(); ++index)
    {
        const Language language = LANGUAGES[index];
        _bindTabCommand(
            LANGUAGE_FIRST + static_cast<int>(index), [language](EditorPanel& panel) { panel.setLanguage(language); },
            [language](wxUpdateUIEvent& event, const EditorPanel& panel)
            {
                event.Check(panel.getChosenLanguage() == language);
                return true;
            });
    }
    return menu;
}

// On macOS, wxWidgets moves About to the app menu and hides the separator before it, and macOS gives the menu titled
// Help its search field. PadishApp shows the About box.
wxMenu* EditorFrame::_buildHelpMenu()
{
    auto* menu = new wxMenu();
    menu->Append(PROJECT_PAGE, "Padish on &GitHub");
    menu->Append(REPORT_BUG, "&Report a Bug...");
#ifndef __WXOSX__
    if(UpdateManager::isAvailable())
    {
        menu->Append(CHECK_FOR_UPDATES, "Check for &Updates...");
    }
#endif
    menu->AppendSeparator();
    menu->Append(wxID_ABOUT, "&About Padish");

    const auto openPage = [this](const wxString& url)
    {
        if(!wxLaunchDefaultBrowser(url))
        {
            DialogUtil::showError(this, L"Couldn’t open the page in your web browser.", url);
        }
    };
    Bind(wxEVT_MENU, [openPage](wxCommandEvent&) { openPage(AppInfo::getHomepage()); }, PROJECT_PAGE);
    Bind(wxEVT_MENU, [openPage](wxCommandEvent&) { openPage(AppInfo::getBugReportUrl()); }, REPORT_BUG);

    // On macOS the item is in the app menu, which _buildMenuBar() adds it to.
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _sendAppEvent(EVT_CHECK_FOR_UPDATES); }, CHECK_FOR_UPDATES);
    return menu;
}

//----------------------------------------------------------------------------------------------------------------------
// Binding commands
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::_bindTabCommand(int command, const std::function<void(EditorPanel&)>& run,
                                  const TabCommandUpdate& update)
{
    Bind(wxEVT_MENU, [this, run](wxCommandEvent&) { run(*_getActivePanel()); }, command);
    _bindTabCommandUpdate(command, update);
}

// While another window is in front, such as Settings, which has no menu bar of its own, macOS shows this window's menus
// and sends their commands here. The commands for this window's tabs are greyed out then, which also turns off their
// shortcuts. wxWidgets runs only the last update handler bound for an ID, so this one also runs the command's own.
void EditorFrame::_bindTabCommandUpdate(int command, const TabCommandUpdate& update)
{
    Bind(
        wxEVT_UPDATE_UI,
        [this, update](wxUpdateUIEvent& event)
        {
            const EditorPanel* panel = _getActivePanel();
            const bool applies = panel != nullptr && (!update || update(event, *panel));
            event.Enable(applies && _findWindowInFront() == nullptr);
        },
        command);
}

// The check marks follow the active tab, and the command turns over what the tab has rather than trusting the menu's
// own check state, which is only up to date while the menu is open. Both models name each setting alike, so a pointer
// to each member picks it.
void EditorFrame::_bindOverrideToggle(int command, bool EditorSettingsModel::* setting,
                                      std::optional<bool> EditorOverridesModel::* override)
{
    _bindTabCommand(
        command,
        [setting, override](EditorPanel& panel)
        {
            const bool isOn = panel.getEditorSettings().*setting;
            changeOverrides(panel, [override, isOn](EditorOverridesModel& overrides) { overrides.*override = !isOn; });
        },
        [setting](wxUpdateUIEvent& event, const EditorPanel& panel)
        {
            event.Check(panel.getEditorSettings().*setting);
            return true;
        });
}

//----------------------------------------------------------------------------------------------------------------------
// Recent files
//----------------------------------------------------------------------------------------------------------------------

// A file that's gone stays in the list until it's chosen and padish has said it couldn't open it.
void EditorFrame::_openRecentFile(const wxString& path)
{
    if(!openFile(path) && !DocumentManager::fileExists(path))
    {
        AppSettings::removeRecentFile(path);
    }
}

// The files, then Clear Menu, as macOS apps show them.
void EditorFrame::_updateRecentFilesMenu()
{
    while(_recentFilesMenu->GetMenuItemCount() > 0)
    {
        _recentFilesMenu->Destroy(_recentFilesMenu->FindItemByPosition(0));
    }

    const std::vector<wxString> labels = formatRecentFileLabels(AppSettings::loadRecentFiles());
    for(std::size_t index = 0; index < labels.size(); ++index)
    {
        _recentFilesMenu->Append(RECENT_FILE + static_cast<int>(index), labels[index]);
    }
    if(!labels.empty())
    {
        _recentFilesMenu->AppendSeparator();
    }
    _recentFilesMenu->Append(CLEAR_RECENT_FILES, "Clear Menu")->Enable(!labels.empty());
}

//----------------------------------------------------------------------------------------------------------------------
