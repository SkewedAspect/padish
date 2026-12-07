//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include <wx/app.h>
#include <wx/config.h>
#include <wx/control.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/numdlg.h>
#include <wx/print.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/statusbr.h>
#include <wx/stc/stc.h>
#include <wx/utils.h>
#include <wx/weakref.h>

// Clients
#include "clients/appIcon.h"
#include "clients/editorFrame.h"
#include "clients/editorPrintout.h"
#include "clients/fontDialog.h"
#include "clients/nativeTabArt.h"
#include "clients/printPreviewFrame.h"
#include "clients/syntax.h"

// Managers
#include "managers/document.h"
#include "managers/settings.h"
#include "managers/theme.h"
#include "managers/update.h"

// Resource Access
#include "resource-access/settings.h"

// Utils
#include "utils/app.h"
#include "utils/dialog.h"
#include "utils/font.h"
#include "utils/print.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
constexpr const wchar_t* OUT_OF_MEMORY_DETAILS = L"There isn’t enough memory to hold it.";

enum StatusField
{
    POSITION_FIELD,
    INDENTATION_FIELD,
    ENCODING_FIELD,
    LINE_ENDING_FIELD,
    LANGUAGE_FIELD,
    STATUS_FIELD_COUNT,
};

// Menu commands without a wxWidgets stock ID.
enum MenuCommand
{
    FIND_NEXT = wxID_HIGHEST + 1,
    FIND_PREVIOUS,
    GO_TO_LINE,
    WORD_WRAP,
    LINE_NUMBERS,
    STATUS_BAR,
    NEW_TAB,
    CLOSE_WINDOW,
    RELOAD_FROM_DISK,
    NEXT_TAB,
    PREVIOUS_TAB,
    CLEAR_RECENT_FILES,
    LINE_ENDING_LF,
    LINE_ENDING_CRLF,
    LINE_ENDING_CR,
    ENCODING_UTF8,
    ENCODING_UTF8_BOM,
    ENCODING_UTF16LE,
    ENCODING_UTF16BE,
    ENCODING_WINDOWS_1252,
    REOPEN_UTF8,
    REOPEN_UTF16LE,
    REOPEN_UTF16BE,
    REOPEN_WINDOWS_1252,
    INDENT_USING_SPACES,
    USE_DEFAULT_SETTINGS,
    AUTOMATIC_LANGUAGE,
    PROJECT_PAGE,
    REPORT_BUG,
    CHECK_FOR_UPDATES,
    RESTART_TO_UPDATE,
    HIDE_UPDATE_BAR,

    // Open Recent's files take the IDs from here up to RECENT_FILE_LAST, so this stays the last command.
    RECENT_FILE,
};

constexpr int RECENT_FILE_LAST = RECENT_FILE + static_cast<int>(SettingsManager::MAX_RECENT_FILES) - 1;

// Format > Tab Width's items take the IDs after Open Recent's, one per width in TAB_WIDTHS, and View > Language's the
// IDs after those, one per language.
constexpr int TAB_WIDTH_FIRST = RECENT_FILE_LAST + 1;
constexpr int TAB_WIDTH_LAST = TAB_WIDTH_FIRST + static_cast<int>(TAB_WIDTHS.size()) - 1;
constexpr int LANGUAGE_FIRST = TAB_WIDTH_LAST + 1;

// Format > Line Endings' items, with the line ending each converts to and Scintilla's mode for giving it to new lines.
struct LineEndingCommand
{
    int command;
    LineEnding lineEnding;
    int eolMode;
};

constexpr std::array LINE_ENDING_COMMANDS = {
    LineEndingCommand{ LINE_ENDING_LF, LineEnding::LF, wxSTC_EOL_LF },
    LineEndingCommand{ LINE_ENDING_CRLF, LineEnding::CRLF, wxSTC_EOL_CRLF },
    LineEndingCommand{ LINE_ENDING_CR, LineEnding::CR, wxSTC_EOL_CR },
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

// The windows that have been active, the most recent first: wxTopLevelWindows keeps the order they were made in.
std::vector<wxWeakRef<EditorFrame>> activationOrder;

// PadishApp::OnInit() makes the config one before any window opens.
SettingsResourceAccess& getSettingsConfig()
{
    return static_cast<SettingsResourceAccess&>(*wxConfig::Get());
}

wxMenu* buildChangeEncodingMenu()
{
    auto* menu = new wxMenu();
    for(const EncodingCommand& item : CHANGE_ENCODING_COMMANDS)
    {
        menu->AppendRadioItem(item.command, EditorPanel::formatEncoding(item.encoding));
    }
    return menu;
}

wxMenu* buildReopenMenu()
{
    auto* menu = new wxMenu();
    for(const EncodingCommand& item : REOPEN_ENCODING_COMMANDS)
    {
        menu->Append(item.command, EditorPanel::formatEncoding(item.encoding));
    }
    return menu;
}

wxString formatLineEnding(LineEnding lineEnding)
{
    switch(lineEnding)
    {
        case LineEnding::CRLF:
            return "CRLF";
        case LineEnding::CR:
            return "CR";
        case LineEnding::MIXED:
            return "Mixed";
        case LineEnding::LF:
        case LineEnding::NONE:
            break;
    }
    return "LF";
}

// What the Tab key inserts and the width that matters for it, then the other width when a modeline sets the two apart,
// as vim's ts=8 sw=4 does.
wxString formatIndentation(const EditorSettingsModel& settings)
{
    if(settings.useSpacesForIndent)
    {
        wxString text = wxString::Format("Spaces: %d", settings.indentWidth);
        if(settings.tabWidth != settings.indentWidth)
        {
            text += wxString::Format(", Tab Width: %d", settings.tabWidth);
        }
        return text;
    }

    wxString text = wxString::Format("Tabs: %d", settings.tabWidth);
    if(settings.indentWidth != settings.tabWidth)
    {
        text += wxString::Format(", Indent: %d", settings.indentWidth);
    }
    return text;
}

// The tab's name as its label and the window's title show it, after a bullet while it has unsaved changes.
wxString formatTabName(const EditorPanel& panel)
{
    const wxString name = panel.getDisplayName();
    return panel.getEditor()->GetModify() ? L"• " + name : name;
}

// Paper is white, so a printout takes the light mode theme whatever mode the window is in.
ThemeModel loadPaperTheme()
{
    const SettingsModel settings = SettingsManager::load(*wxConfig::Get());
    return ThemeManager::loadTheme(ThemeManager::getThemesFolder(AppUtil::getDataFolder()), settings.lightTheme, false);
}

// wxWidgets shows macOS's print panel with the highest page as the last of a range to print, 9999 when nothing set it,
// which chooses "Range from 1 to 9999" over All Pages. The largest int is what macOS keeps for all pages, so the panel
// chooses All Pages; wxWidgets replaces it with the real page count after the panel closes.
wxPrintDialogData buildPrintDialogData(const wxPageSetupDialogData& pageSetup)
{
    wxPrintDialogData printDialogData(pageSetup.GetPrintData());
#ifdef __WXOSX__
    printDialogData.SetMaxPage(std::numeric_limits<int>::max());
#endif
    return printDialogData;
}

// Prints after the printer's dialog, or without it when not asked to. On success the page setup keeps the printer and
// paper chosen; a failure is reported and a cancel isn't.
bool printPages(wxWindow* parent, wxPrinter& printer, wxPrintout& printout, wxPageSetupDialogData& pageSetup,
                const wxString& name, bool showDialog)
{
    if(printer.Print(parent, &printout, showDialog))
    {
        pageSetup.SetPrintData(printer.GetPrintDialogData().GetPrintData());
        return true;
    }
    if(PrintUtil::hasFailed(printout))
    {
        DialogUtil::showError(parent, wxString::Format(L"Couldn’t print “%s”.", name),
                              L"The system couldn’t start printing.");
    }
    return false;
}

// wxWidgets' preview prints through a printer of its own and forgets the printer chosen, so this one prints as File >
// Print... does.
class EditorPrintPreview : public wxPrintPreview
{
public:
    EditorPrintPreview(wxPrintout* previewPrintout, wxPrintout* printPrintout, wxPrintDialogData* printDialogData,
                       wxPageSetupDialogData& pageSetup, wxString name)
        : wxPrintPreview(previewPrintout, printPrintout, printDialogData),
          _pageSetup(pageSetup),
          _name(std::move(name))
    {
    }

    bool Print(bool interactive) override
    {
        wxPrintout* printout = GetPrintoutForPrinting();
        if(printout == nullptr)
        {
            return false;
        }
        wxPrinter printer(&GetPrintDialogData());
        return printPages(GetFrame(), printer, *printout, _pageSetup, _name, interactive);
    }

private:
    wxPageSetupDialogData& _pageSetup;
    wxString _name;
};

// PCRE2 describes a problem in lowercase, without a full stop.
wxString formatPatternError(const std::string& error)
{
    wxString description = wxString::FromUTF8(error);
    if(description.empty())
    {
        return description;
    }
    return description.Left(1).Upper() + description.Mid(1) + ".";
}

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

// wxWidgets 3.3 renamed GeometrySerializer to GeometryStore, deprecating the old name, and padish also builds with 3.2.
#if wxCHECK_VERSION(3, 3, 0)
using GeometryStoreBase = wxTopLevelWindow::GeometryStore;
#else
using GeometryStoreBase = wxTopLevelWindow::GeometrySerializer;
#endif

// A window's size, position and state, as the fields wxWidgets saves on this platform.
class GeometryRecord : public GeometryStoreBase
{
public:
    explicit GeometryRecord(std::map<wxString, int>* fields) : _fields(fields) { }

#if wxCHECK_VERSION(3, 3, 0)
    bool SaveValue(const wxString& name, int value) override
    {
        return _save(name, value);
    }

    bool RestoreValue(const wxString& name, int* value) const override
    {
        return _restore(name, value);
    }
#else
    bool SaveField(const wxString& name, int value) const override
    {
        return _save(name, value);
    }

    bool RestoreField(const wxString& name, int* value) override
    {
        return _restore(name, value);
    }
#endif

private:
    std::map<wxString, int>* _fields;

    bool _save(const wxString& name, int value) const
    {
        (*_fields)[name] = value;
        return true;
    }

    bool _restore(const wxString& name, int* value) const
    {
        const auto field = _fields->find(name);
        if(field == _fields->end())
        {
            return false;
        }
        *value = field->second;
        return true;
    }
};
}

// The event type's initializer, wxNewEventType(), only increments a counter.
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_SETTINGS_CHANGED, wxCommandEvent);
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_SAVE_SESSION, wxCommandEvent);
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_SAVE_SESSION_SOON, wxCommandEvent);
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_SAVE_SESSION_FOR_QUIT, wxCommandEvent);
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_CHECK_FOR_UPDATES, wxCommandEvent);
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_RESTART_TO_UPDATE, wxCommandEvent);

//----------------------------------------------------------------------------------------------------------------------
// Construction
//----------------------------------------------------------------------------------------------------------------------

EditorFrame::EditorFrame(EditorPanel* movedPanel)
    : wxFrame(nullptr, wxID_ANY, "Padish", wxDefaultPosition, wxSize(800, 600))
{
    _buildWindow();
    if(movedPanel == nullptr)
    {
        _addPanel();
        return;
    }
    _addMovedPanel(movedPanel);
}

EditorFrame::EditorFrame(const SessionWindowModel& window)
    : wxFrame(nullptr, wxID_ANY, "Padish", wxDefaultPosition, wxSize(800, 600)),
      _showStatusBar(window.showStatusBar)
{
    _buildWindow();

    // wxWidgets leaves a window where it is when the saved position is on no display.
    std::map<wxString, int> geometry = window.geometry;

    // wxWidgets 3.2 takes the record by non-const reference.
    // NOLINTNEXTLINE(misc-const-correctness)
    GeometryRecord record(&geometry);
    RestoreToGeometry(record);
}

void EditorFrame::_buildWindow()
{
    SetIcons(AppIcon::load());

    _buildStatusBar(SettingsManager::load(*wxConfig::Get()));
    _buildNotebook();
    _buildUpdateBar();
    _buildMenuBar();

    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& event) { _onClose(event); });
    Bind(EVT_SETTINGS_CHANGED, [this](wxCommandEvent&) { _applySettings(SettingsManager::load(*wxConfig::Get())); });

    // The editor keeps keyboard focus while its window is in the background, so Scintilla would keep blinking the
    // caret, waking padish twice a second. Without focus it stops the timer and hides the caret, as macOS editors do
    // in inactive windows. There's no watching files in the background either: a window's shown tab looks at its file
    // as the window comes to the front.
    Bind(wxEVT_ACTIVATE,
         [this](wxActivateEvent& event)
         {
             const EditorPanel* panel = _getActivePanel();
             if(panel != nullptr)
             {
                 panel->getEditor()->SetSTCFocus(event.GetActive());
             }
             if(event.GetActive())
             {
                 _checkDiskSoon();

                 // Gone windows leave empty references, which go too.
                 const auto isThisOrGone = [this](const wxWeakRef<EditorFrame>& frame)
                 {
                     return frame.get() == nullptr || frame.get() == this;
                 };
                 activationOrder.erase(std::remove_if(activationOrder.begin(), activationOrder.end(), isThisOrGone),
                                       activationOrder.end());
                 activationOrder.insert(activationOrder.begin(), wxWeakRef<EditorFrame>(this));
             }
             event.Skip();
         });

    // wxStyledTextCtrl picks its colours once, when it's created, so a switch between light and dark mode would leave
    // it in the old ones, and in the other mode's theme.
    Bind(wxEVT_SYS_COLOUR_CHANGED,
         [this](wxSysColourChangedEvent& event)
         {
             const ThemeModel theme = loadTheme(SettingsManager::load(*wxConfig::Get()));
             for(EditorPanel* panel : listPanels())
             {
                 panel->applyTheme(theme);
             }
             event.Skip();
         });

    // macOS menu items take one shortcut each, so Control-Tab, the other usual shortcut for switching tabs, is
    // handled here.
    Bind(wxEVT_CHAR_HOOK,
         [this](wxKeyEvent& event)
         {
             if(event.GetKeyCode() == WXK_TAB && event.RawControlDown() && !event.CmdDown() && !event.AltDown())
             {
                 _notebook->AdvanceSelection(!event.ShiftDown());
                 return;
             }
             event.Skip();
         });

    // The editors' events come up through their tabs.
    //
    // Scintilla reports leaving the save point in the middle of an insert or a delete, before it has finished the
    // change, so everything here waits until it's done. On GTK a new tab label draws the whole window at once, and an
    // editor drawn mid-change can put the error squiggle on a run of width 0, which wxWidgets asserts on.
    const auto onSavePoint = [this](wxStyledTextEvent& event)
    {
        const wxWeakRef<EditorPanel> panel = _findPanel(event.GetEventObject());
        CallAfter(
            [this, panel]
            {
                if(panel)
                {
                    _updateTabLabel(panel);
                }
                _updateTitle();

                // Saving, or changing a saved document, decides whether the session needs its text.
                _sendAppEvent(EVT_SAVE_SESSION);
            });
    };
    Bind(wxEVT_STC_SAVEPOINTREACHED, onSavePoint);
    Bind(wxEVT_STC_SAVEPOINTLEFT, onSavePoint);
    Bind(wxEVT_STC_UPDATEUI,
         [this](wxStyledTextEvent& event)
         {
             _updatePosition();

             // The event's flags say what changed, and Scintilla also sets this one when it restyles the text. They're
             // signed ints, so they're compared as unsigned bits.
             const auto updated = static_cast<unsigned int>(event.GetUpdated());
             if((updated & static_cast<unsigned int>(wxSTC_UPDATE_CONTENT)) != 0)
             {
                 _sendAppEvent(EVT_SAVE_SESSION_SOON);
             }
         });
    Bind(EVT_DOCUMENT_SAVED_AS, [](wxCommandEvent& event) { _addRecentFile(event.GetString()); });
    Bind(EVT_LANGUAGE_DETECTED, [this](wxCommandEvent&) { _updateDocumentStatus(); });
    Bind(EVT_EDITOR_SETTINGS_APPLIED, [this](wxCommandEvent&) { _updateDocumentStatus(); });

    // Sent once for each undo and redo, after the tab has looked at its line endings again, and for an encoding's undo
    // and redo after the tab has taken the encoding.
    Bind(wxEVT_STC_MODIFIED,
         [this](wxStyledTextEvent& event)
         {
             _updateDocumentStatus();
             event.Skip();
         });
}

void EditorFrame::_buildNotebook()
{
    // The notebook's styles are constants of a plain enum, which is signed, so they're combined as unsigned bits.
    unsigned int style = 0;
    for(const wxAuiNotebookOption option : {
            wxAUI_NB_TOP,
            wxAUI_NB_TAB_MOVE,
            wxAUI_NB_TAB_EXTERNAL_MOVE,
            wxAUI_NB_SCROLL_BUTTONS,
            wxAUI_NB_WINDOWLIST_BUTTON,
            wxAUI_NB_CLOSE_ON_ALL_TABS,
            wxAUI_NB_MIDDLE_CLICK_CLOSE,
        })
    {
        style |= static_cast<unsigned int>(option);
    }
    _notebook = new wxAuiNotebook(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, static_cast<long>(style));

#if !wxCHECK_VERSION(3, 3, 0)
    _notebook->SetArtProvider(new NativeTabArt);
#endif

    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(_notebook, wxSizerFlags(1).Expand());
    SetSizer(sizer);

    _notebook->Bind(wxEVT_AUINOTEBOOK_PAGE_CHANGED, [this](wxAuiNotebookEvent&) { _onActivePanelChanged(); });
    _notebook->Bind(wxEVT_AUINOTEBOOK_BG_DCLICK, [this](wxAuiNotebookEvent&) { _addPanel(); });

    // The notebook only moves a tab dropped on another window's tab bar when the receiving notebook agrees. On macOS
    // and GTK it finds that tab bar by the order windows were made in, not by which is in front, so a drop on a window
    // covering this tab bar would land here. This window agrees only when it's the one in front at the drop.
    _notebook->Bind(wxEVT_AUINOTEBOOK_ALLOW_DND,
                    [this](wxAuiNotebookEvent& event)
                    {
                        auto* source = dynamic_cast<EditorFrame*>(wxGetTopLevelParent(event.GetDragSource()));
                        if(_findFrameAt(wxGetMousePosition(), source) == this)
                        {
                            event.Allow();
                        }
                    });
    _notebook->Bind(wxEVT_AUINOTEBOOK_BEGIN_DRAG,
                    [this](wxAuiNotebookEvent& event) { _onTabDragStarted(event.GetSelection()); });
    _notebook->Bind(wxEVT_AUINOTEBOOK_DRAG_MOTION,
                    [this](wxAuiNotebookEvent&)
                    {
                        if(_tabGhost != nullptr)
                        {
                            _tabGhost->follow(wxGetMousePosition());
                        }
                    });
    _notebook->Bind(wxEVT_AUINOTEBOOK_DRAG_DONE, [this](wxAuiNotebookEvent&) { _onTabDragDone(); });

    // The notebook would delete the tab as soon as this handler returns. Closing it from here instead asks about
    // unsaved changes first, and closes the window when it's the last tab. The question waits until the close button
    // has finished with the mouse.
    _notebook->Bind(wxEVT_AUINOTEBOOK_PAGE_CLOSE,
                    [this](wxAuiNotebookEvent& event)
                    {
                        event.Veto();
                        auto* panel =
                            dynamic_cast<EditorPanel*>(_notebook->GetPage(static_cast<size_t>(event.GetSelection())));
                        CallAfter([this, panel] { _closePanel(panel); });
                    });
}

void EditorFrame::_buildMenuBar()
{
    auto* fileMenu = new wxMenu();
    fileMenu->Append(NEW_TAB, "New &Tab\tCtrl+T");
    fileMenu->Append(wxID_NEW, "&New Window\tCtrl+N");
    fileMenu->Append(wxID_OPEN);
    _recentFilesMenu = new wxMenu();
    fileMenu->AppendSubMenu(_recentFilesMenu, "Open &Recent");
    _updateRecentFilesMenu();
    fileMenu->AppendSeparator();
    fileMenu->Append(wxID_CLOSE, "&Close Tab\tCtrl+W");
    fileMenu->Append(CLOSE_WINDOW, "Close &Window\tCtrl+Shift+W");
    fileMenu->Append(wxID_SAVE);
    fileMenu->Append(wxID_SAVEAS);
    fileMenu->Append(RELOAD_FROM_DISK, "Reload from &Disk");
    fileMenu->AppendSubMenu(buildReopenMenu(), "Reopen with &Encoding");
    fileMenu->AppendSeparator();

    // PadishApp keeps the page set up for every window, so it answers these.
    fileMenu->Append(wxID_PRINT_SETUP, "Page Set&up...\tCtrl+Shift+P");
    fileMenu->Append(wxID_PREVIEW, "Print Pre&view");
    fileMenu->Append(wxID_PRINT, "&Print...\tCtrl+P");
    fileMenu->AppendSeparator();
    fileMenu->Append(wxID_EXIT);

    auto* editMenu = new wxMenu();
    editMenu->Append(wxID_UNDO);
    editMenu->Append(wxID_REDO);
    editMenu->AppendSeparator();
    editMenu->Append(wxID_CUT);
    editMenu->Append(wxID_COPY);
    editMenu->Append(wxID_PASTE);
    editMenu->Append(wxID_SELECTALL);
    editMenu->AppendSeparator();
    editMenu->Append(wxID_FIND);
    editMenu->Append(FIND_NEXT, "Find &Next\tCtrl+G");
    editMenu->Append(FIND_PREVIOUS, "Find &Previous\tCtrl+Shift+G");
    // The stock shortcut for Replace is Ctrl+H, which on macOS is Cmd+H, Hide.
    editMenu->Append(wxID_REPLACE, "Rep&lace...\tCtrl+Alt+F");
    editMenu->AppendSeparator();
    editMenu->Append(GO_TO_LINE, "&Go To Line...\tCtrl+L");

    // On macOS, wxWidgets moves this to the app menu, along with the separator before it. PadishApp opens the window.
    editMenu->AppendSeparator();
    editMenu->Append(wxID_PREFERENCES, "&Settings...\tCtrl+,");

    auto* formatMenu = new wxMenu();
    formatMenu->Append(wxID_SELECT_FONT, "&Font...");
    formatMenu->AppendCheckItem(WORD_WRAP, "&Word Wrap");

    // Check items, not radio items: a width a modeline sets may be none of these, and a radio group always has one
    // checked.
    auto* tabWidthMenu = new wxMenu();
    for(std::size_t index = 0; index < TAB_WIDTHS.size(); ++index)
    {
        tabWidthMenu->AppendCheckItem(TAB_WIDTH_FIRST + static_cast<int>(index),
                                      wxString::Format("&%d", TAB_WIDTHS.at(index)));
    }
    formatMenu->AppendSubMenu(tabWidthMenu, "&Tab Width");
    formatMenu->AppendCheckItem(INDENT_USING_SPACES, "&Indent Using Spaces");
    auto* lineEndingMenu = new wxMenu();
    lineEndingMenu->AppendRadioItem(LINE_ENDING_LF, "&LF (macOS, Linux)");
    lineEndingMenu->AppendRadioItem(LINE_ENDING_CRLF, "&CRLF (Windows)");
    lineEndingMenu->AppendRadioItem(LINE_ENDING_CR, "C&R (classic Mac OS)");
    formatMenu->AppendSubMenu(lineEndingMenu, "&Line Endings");
    formatMenu->AppendSubMenu(buildChangeEncodingMenu(), "&Encoding");
    formatMenu->AppendSeparator();
    formatMenu->Append(USE_DEFAULT_SETTINGS, "Use &Default Settings");

    auto* viewMenu = new wxMenu();
    viewMenu->Append(wxID_ZOOM_IN, "Zoom &In\tCtrl+=");
    viewMenu->Append(wxID_ZOOM_OUT, "Zoom &Out\tCtrl+-");
    viewMenu->Append(wxID_ZOOM_100, "&Actual Size\tCtrl+0");
    viewMenu->AppendSeparator();
    viewMenu->AppendSubMenu(_buildLanguageMenu(), "Lan&guage");
    viewMenu->AppendCheckItem(LINE_NUMBERS, "&Line Numbers");
    viewMenu->AppendCheckItem(STATUS_BAR, "&Status Bar");
    viewMenu->AppendSeparator();
    viewMenu->Append(NEXT_TAB, "Show &Next Tab\tCtrl+Shift+]");
    viewMenu->Append(PREVIOUS_TAB, "Show &Previous Tab\tCtrl+Shift+[");

    // On macOS, wxWidgets moves About to the app menu and hides the separator before it, and macOS gives the menu
    // titled Help its search field. PadishApp shows the About box.
    auto* helpMenu = new wxMenu();
    helpMenu->Append(PROJECT_PAGE, "Padish on &GitHub");
    helpMenu->Append(REPORT_BUG, "&Report a Bug...");
#ifndef __WXOSX__
    if(UpdateManager::isAvailable())
    {
        helpMenu->Append(CHECK_FOR_UPDATES, "Check for &Updates...");
    }
#endif
    helpMenu->AppendSeparator();
    helpMenu->Append(wxID_ABOUT, "&About Padish");

    // The menu bar owns its menus and the frame owns the menu bar.
    auto* menuBar = new wxMenuBar();
    menuBar->Append(fileMenu, "&File");
    menuBar->Append(editMenu, "&Edit");
    menuBar->Append(formatMenu, "F&ormat");
    menuBar->Append(viewMenu, "&View");
    menuBar->Append(helpMenu, "&Help");
    SetMenuBar(menuBar);

#ifdef __WXOSX__
    // Mac apps put it in the app menu, after About.
    if(UpdateManager::isAvailable())
    {
        menuBar->OSXGetAppleMenu()->Insert(1, CHECK_FOR_UPDATES, "Check for Updates...");
    }
#endif
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _sendAppEvent(EVT_CHECK_FOR_UPDATES); }, CHECK_FOR_UPDATES);

    // wxWidgets reports a browser that fails to open.
    Bind(wxEVT_MENU, [](wxCommandEvent&) { wxLaunchDefaultBrowser(AppUtil::getHomepage()); }, PROJECT_PAGE);
    Bind(wxEVT_MENU, [](wxCommandEvent&) { wxLaunchDefaultBrowser(AppUtil::getBugReportUrl()); }, REPORT_BUG);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _addPanel(); }, NEW_TAB);
    // Top-level windows have no parent to delete them; wxWidgets deletes them itself after they close.
    Bind(wxEVT_MENU, [](wxCommandEvent&) { (new EditorFrame())->Show(); }, wxID_NEW);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _onOpen(); }, wxID_OPEN);

    // Both commands rebuild the Open Recent menu, which would delete the item whose command is still running.
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent& event)
        {
            const std::vector<wxString> paths = SettingsManager::loadRecentFiles(*wxConfig::Get());
            const auto index = static_cast<std::size_t>(event.GetId() - RECENT_FILE);
            if(index < paths.size())
            {
                CallAfter([this, path = paths[index]] { _openRecentFile(path); });
            }
        },
        RECENT_FILE, RECENT_FILE_LAST);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            CallAfter(
                []
                {
                    SettingsManager::clearRecentFiles(getSettingsConfig());
                    _updateAllRecentFilesMenus();
                });
        },
        CLEAR_RECENT_FILES);

    // While another window is in front, such as Settings, which has no menu bar of its own, macOS shows this window's
    // menus and sends their commands here. Close Tab and Close Window then close the window in front, and the commands
    // for this window's tabs are greyed out, which also turns off their shortcuts.
    for(const int command : std::initializer_list<int>{
            NEW_TAB,
            wxID_SAVE,
            wxID_SELECT_FONT,
            wxID_SAVEAS,
            wxID_FIND,
            FIND_NEXT,
            FIND_PREVIOUS,
            wxID_REPLACE,
            GO_TO_LINE,
            wxID_ZOOM_IN,
            wxID_ZOOM_OUT,
            wxID_ZOOM_100,
            NEXT_TAB,
            PREVIOUS_TAB,
        })
    {
        Bind(
            wxEVT_UPDATE_UI, [this](wxUpdateUIEvent& event) { event.Enable(_findWindowInFront() == nullptr); },
            command);
    }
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
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            EditorPanel* panel = _getActivePanel();
            panel->save();
            _updateTabLabel(panel);
            _updateTitle();
            _updateDocumentStatus();
        },
        wxID_SAVE);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            EditorPanel* panel = _getActivePanel();
            panel->saveAs();
            _updateTabLabel(panel);
            _updateTitle();
            _updateDocumentStatus();
        },
        wxID_SAVEAS);
    Bind(
        wxEVT_UPDATE_UI,
        [this](wxUpdateUIEvent& event)
        {
            const EditorPanel* panel = _getActivePanel();
            event.Enable(panel != nullptr && !panel->getDocument().path.empty() && panel->getEditor()->GetModify() &&
                         _findWindowInFront() == nullptr);
        },
        RELOAD_FROM_DISK);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _reloadFromDisk(_getActivePanel()); }, RELOAD_FROM_DISK);

    _bindEncodingCommands();
    _bindPrintCommands();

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
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _openFindDialog(false); }, wxID_FIND);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _findAgain(FindDirection::NEXT); }, FIND_NEXT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _findAgain(FindDirection::PREVIOUS); }, FIND_PREVIOUS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _openFindDialog(true); }, wxID_REPLACE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _goToLine(); }, GO_TO_LINE);

    // Font, Word Wrap, Tab Width, Indent Using Spaces and Line Numbers set the active tab's own value and Status Bar
    // this window's, none of them a default. Only the Settings window changes the default font. Use Default Settings
    // clears the tab's own values.
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            EditorPanel* panel = _getActivePanel();
            const std::optional<FontModel> font = askForFont(this, panel->getEditorSettings().font);
            if(font)
            {
                EditorOverridesModel overrides = panel->getOverrides();
                overrides.font = font;
                panel->setOverrides(overrides, SettingsManager::load(*wxConfig::Get()));
            }
        },
        wxID_SELECT_FONT);

    // The check marks follow the active tab and window, and the commands toggle what they have rather than trusting
    // the menu's own check state, which is only up to date while the menu is open.
    Bind(
        wxEVT_UPDATE_UI,
        [this](wxUpdateUIEvent& event)
        {
            const EditorPanel* panel = _getActivePanel();
            event.Check(panel != nullptr && panel->getEditor()->GetWrapMode() != wxSTC_WRAP_NONE);
            event.Enable(_findWindowInFront() == nullptr);
        },
        WORD_WRAP);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            EditorPanel* panel = _getActivePanel();
            EditorOverridesModel overrides = panel->getOverrides();
            overrides.useWordWrap = panel->getEditor()->GetWrapMode() == wxSTC_WRAP_NONE;
            panel->setOverrides(overrides, SettingsManager::load(*wxConfig::Get()));
        },
        WORD_WRAP);

    Bind(
        wxEVT_UPDATE_UI,
        [this](wxUpdateUIEvent& event)
        {
            const EditorPanel* panel = _getActivePanel();
            const auto index = static_cast<std::size_t>(event.GetId() - TAB_WIDTH_FIRST);
            event.Check(panel != nullptr && panel->getEditor()->GetTabWidth() == TAB_WIDTHS.at(index));
            event.Enable(_findWindowInFront() == nullptr);
        },
        TAB_WIDTH_FIRST, TAB_WIDTH_LAST);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent& event)
        {
            EditorPanel* panel = _getActivePanel();
            EditorOverridesModel overrides = panel->getOverrides();
            overrides.tabWidth = TAB_WIDTHS.at(static_cast<std::size_t>(event.GetId() - TAB_WIDTH_FIRST));
            panel->setOverrides(overrides, SettingsManager::load(*wxConfig::Get()));
        },
        TAB_WIDTH_FIRST, TAB_WIDTH_LAST);
    Bind(
        wxEVT_UPDATE_UI,
        [this](wxUpdateUIEvent& event)
        {
            const EditorPanel* panel = _getActivePanel();
            event.Check(panel != nullptr && !panel->getEditor()->GetUseTabs());
            event.Enable(_findWindowInFront() == nullptr);
        },
        INDENT_USING_SPACES);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            EditorPanel* panel = _getActivePanel();
            EditorOverridesModel overrides = panel->getOverrides();
            overrides.useSpacesForIndent = panel->getEditor()->GetUseTabs();
            panel->setOverrides(overrides, SettingsManager::load(*wxConfig::Get()));
        },
        INDENT_USING_SPACES);

    // The checked item is the ending new lines get. Choosing one converts every line, even when it's already checked,
    // which is how a file with mixed endings gets one kind.
    for(const LineEndingCommand& item : LINE_ENDING_COMMANDS)
    {
        Bind(
            wxEVT_UPDATE_UI,
            [this, item](wxUpdateUIEvent& event)
            {
                const EditorPanel* panel = _getActivePanel();
                event.Check(panel != nullptr && panel->getEditor()->GetEOLMode() == item.eolMode);
                event.Enable(_findWindowInFront() == nullptr);
            },
            item.command);
        Bind(
            wxEVT_MENU,
            [this, item](wxCommandEvent&)
            {
                _getActivePanel()->convertLineEndings(item.lineEnding);
                _updateDocumentStatus();
            },
            item.command);
    }

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _getActivePanel()->getEditor()->ZoomIn(); }, wxID_ZOOM_IN);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _getActivePanel()->getEditor()->ZoomOut(); }, wxID_ZOOM_OUT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _getActivePanel()->getEditor()->SetZoom(0); }, wxID_ZOOM_100);

    Bind(
        wxEVT_UPDATE_UI,
        [this](wxUpdateUIEvent& event)
        {
            const EditorPanel* panel = _getActivePanel();
            event.Check(panel != nullptr && panel->getEditor()->GetMarginWidth(0) > 0);
            event.Enable(_findWindowInFront() == nullptr);
        },
        LINE_NUMBERS);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            EditorPanel* panel = _getActivePanel();
            EditorOverridesModel overrides = panel->getOverrides();
            overrides.showLineNumbers = panel->getEditor()->GetMarginWidth(0) == 0;
            panel->setOverrides(overrides, SettingsManager::load(*wxConfig::Get()));
        },
        LINE_NUMBERS);
    Bind(
        wxEVT_UPDATE_UI,
        [this](wxUpdateUIEvent& event)
        {
            event.Check(GetStatusBar()->IsShown());
            event.Enable(_findWindowInFront() == nullptr);
        },
        STATUS_BAR);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            _showStatusBar = !GetStatusBar()->IsShown();
            _updateStatusBar(SettingsManager::load(*wxConfig::Get()));
        },
        STATUS_BAR);

    Bind(
        wxEVT_UPDATE_UI,
        [this](wxUpdateUIEvent& event)
        {
            const EditorPanel* panel = _getActivePanel();
            event.Enable(panel != nullptr && panel->getOverrides() != EditorOverridesModel{} &&
                         _findWindowInFront() == nullptr);
        },
        USE_DEFAULT_SETTINGS);
    Bind(
        wxEVT_MENU, [this](wxCommandEvent&)
        { _getActivePanel()->setOverrides(EditorOverridesModel{}, SettingsManager::load(*wxConfig::Get())); },
        USE_DEFAULT_SETTINGS);

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _notebook->AdvanceSelection(true); }, NEXT_TAB);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _notebook->AdvanceSelection(false); }, PREVIOUS_TAB);
}

void EditorFrame::_bindEncodingCommands()
{
    // The checked encoding is the one saving writes. Choosing another leaves the tab unsaved until the next save.
    for(const EncodingCommand& item : CHANGE_ENCODING_COMMANDS)
    {
        Bind(
            wxEVT_UPDATE_UI,
            [this, item](wxUpdateUIEvent& event)
            {
                const EditorPanel* panel = _getActivePanel();
                event.Check(panel != nullptr && panel->getDocument().encoding == item.encoding);
                event.Enable(_findWindowInFront() == nullptr);
            },
            item.command);
        Bind(
            wxEVT_MENU,
            [this, item](wxCommandEvent&)
            {
                EditorPanel* panel = _getActivePanel();
                if(panel->getDocument().encoding == item.encoding || !panel->changeEncoding(item.encoding))
                {
                    return;
                }

                // Scintilla doesn't report leaving the save point for this, as it does for an edit.
                _updateTabLabel(panel);
                _updateTitle();
                _updateDocumentStatus();
                _sendAppEvent(EVT_SAVE_SESSION);
            },
            item.command);
    }

    // Reopening reads the file again in the encoding chosen, with no question, since Undo brings back the text before.
    for(const EncodingCommand& item : REOPEN_ENCODING_COMMANDS)
    {
        Bind(
            wxEVT_UPDATE_UI,
            [this](wxUpdateUIEvent& event)
            {
                const EditorPanel* panel = _getActivePanel();
                event.Enable(panel != nullptr && !panel->getDocument().path.empty() && _findWindowInFront() == nullptr);
            },
            item.command);
        Bind(
            wxEVT_MENU, [this, item](wxCommandEvent&) { _reloadFromDisk(_getActivePanel(), item.encoding); },
            item.command);
    }
}

void EditorFrame::_bindPrintCommands()
{
    for(const int command : { wxID_PRINT_SETUP, wxID_PREVIEW, wxID_PRINT })
    {
        Bind(
            wxEVT_UPDATE_UI, [this](wxUpdateUIEvent& event)
            { event.Enable(_getActivePanel() != nullptr && _findWindowInFront() == nullptr); }, command);
    }
}

// Check items, not radio items: while Automatic is checked, no language is.
wxMenu* EditorFrame::_buildLanguageMenu()
{
    // The menu bar owns its menus, submenus included.
    auto* languageMenu = new wxMenu();
    languageMenu->AppendCheckItem(AUTOMATIC_LANGUAGE, "&Automatic");
    languageMenu->AppendSeparator();
    const std::vector<Language> languages = DocumentManager::listLanguages();
    for(std::size_t index = 0; index < languages.size(); ++index)
    {
        languageMenu->AppendCheckItem(LANGUAGE_FIRST + static_cast<int>(index),
                                      SyntaxStyler::getDisplayName(languages[index]));
    }

    // Automatic is checked while the active tab has no language chosen, and names the one it has instead. Choosing a
    // language keeps it for the tab, even when it's the detected one.
    Bind(
        wxEVT_UPDATE_UI,
        [this](wxUpdateUIEvent& event)
        {
            const EditorPanel* panel = _getActivePanel();
            if(panel != nullptr)
            {
                event.SetText(
                    wxString::Format("&Automatic (%s)", SyntaxStyler::getDisplayName(panel->getDetectedLanguage())));
            }
            event.Check(panel != nullptr && !panel->getChosenLanguage());
            event.Enable(_findWindowInFront() == nullptr);
        },
        AUTOMATIC_LANGUAGE);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            _getActivePanel()->setLanguage(std::nullopt);
            _updateDocumentStatus();
        },
        AUTOMATIC_LANGUAGE);
    const int languageLast = LANGUAGE_FIRST + static_cast<int>(languages.size()) - 1;
    Bind(
        wxEVT_UPDATE_UI,
        [this, languages](wxUpdateUIEvent& event)
        {
            const EditorPanel* panel = _getActivePanel();
            const auto index = static_cast<std::size_t>(event.GetId() - LANGUAGE_FIRST);
            event.Check(panel != nullptr && index < languages.size() && panel->getChosenLanguage() == languages[index]);
            event.Enable(_findWindowInFront() == nullptr);
        },
        LANGUAGE_FIRST, languageLast);
    Bind(
        wxEVT_MENU,
        [this, languages](wxCommandEvent& event)
        {
            const auto index = static_cast<std::size_t>(event.GetId() - LANGUAGE_FIRST);
            if(index < languages.size())
            {
                _getActivePanel()->setLanguage(languages[index]);
                _updateDocumentStatus();
            }
        },
        LANGUAGE_FIRST, languageLast);
    return languageMenu;
}

void EditorFrame::_buildStatusBar(const SettingsModel& settings)
{
    CreateStatusBar(STATUS_FIELD_COUNT);
    const std::array<int, STATUS_FIELD_COUNT> widths = { -1, FromDIP(170), FromDIP(140), FromDIP(80), FromDIP(110) };
    SetStatusWidths(STATUS_FIELD_COUNT, widths.data());

    // wxWidgets writes a highlighted menu item's help text over the first field and puts the field back when the menu
    // closes. On macOS a shortcut highlights its menu and never closes it, so the caret position would stay blank until
    // the caret moved. padish's menu items have no help text to show.
    SetStatusBarPane(-1);
    _updateStatusBar(settings);
}

//----------------------------------------------------------------------------------------------------------------------
// Session
//----------------------------------------------------------------------------------------------------------------------

bool EditorFrame::restoreTab(const SessionTabModel& tab, const DocumentLoadResult& saved,
                             const std::optional<std::string>& unsavedText)
{
    const SettingsModel settings = SettingsManager::load(*wxConfig::Get());

    // The notebook deletes its pages.
    auto* panel = new EditorPanel(_notebook, settings, loadTheme(settings), tab.tabID);
    _notebook->AddPage(panel, panel->getDisplayName(), false);
    try
    {
        panel->restoreTab(tab, saved, unsavedText, settings);
    }
    catch(const std::bad_alloc&)
    {
        // Running out partway can leave the tab's document damaged.
        _notebook->DeletePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));
        return false;
    }
    _updateTabLabel(panel);
    return true;
}

// Shows the first tab when none has the ID.
void EditorFrame::showRestoredTab(int tabID)
{
    const std::vector<EditorPanel*> panels = listPanels();
    const auto isShown = [tabID](const EditorPanel* panel)
    {
        return panel->getTabID() == tabID;
    };
    const auto shown = std::find_if(panels.begin(), panels.end(), isShown);
    _showPanel(shown != panels.end() ? *shown : panels.front());
    _updateTabBarHeight();
}

SessionWindowModel EditorFrame::buildSessionWindow() const
{
    SessionWindowModel window;
    GeometryRecord record(&window.geometry);
    SaveGeometry(record);
    window.showStatusBar = _showStatusBar;
    for(const EditorPanel* panel : listPanels())
    {
        window.tabs.push_back(panel->buildSessionTab());
    }
    window.activeTabID = _getActivePanel()->getTabID();
    return window;
}

//----------------------------------------------------------------------------------------------------------------------
// Tabs
//----------------------------------------------------------------------------------------------------------------------

EditorPanel* EditorFrame::_addPanel()
{
    // The notebook deletes its pages.
    const SettingsModel settings = SettingsManager::load(*wxConfig::Get());
    auto* panel = new EditorPanel(_notebook, settings, loadTheme(settings));
    _notebook->AddPage(panel, panel->getDisplayName(), true);
    _updateTabBarHeight();
    _onActivePanelChanged();
    return panel;
}

// Null only while the window is being built.
EditorPanel* EditorFrame::_getActivePanel() const
{
    return dynamic_cast<EditorPanel*>(_notebook->GetCurrentPage());
}

EditorPanel* EditorFrame::_findPanel(const wxObject* editor) const
{
    for(EditorPanel* panel : listPanels())
    {
        if(panel->getEditor() == editor)
        {
            return panel;
        }
    }
    return nullptr;
}

EditorPanel* EditorFrame::_findUnsavedPanel() const
{
    for(EditorPanel* panel : listPanels())
    {
        if(panel->hasUnsavedText())
        {
            return panel;
        }
    }
    return nullptr;
}

// In the order the tab bar shows. Dragging a tab along the bar reorders only the bar, not the notebook's own pages.
// Without the split style, the one tab bar holds every tab.
std::vector<EditorPanel*> EditorFrame::listPanels() const
{
    std::vector<EditorPanel*> panels;
    panels.reserve(_notebook->GetPageCount());
    for(const wxWindow* child : _notebook->GetChildren())
    {
        const auto* tabBar = dynamic_cast<const wxAuiTabCtrl*>(child);
        if(tabBar != nullptr && tabBar->GetPageCount() == _notebook->GetPageCount())
        {
            for(size_t index = 0; index < tabBar->GetPageCount(); ++index)
            {
                panels.push_back(dynamic_cast<EditorPanel*>(tabBar->GetWindowFromIdx(index)));
            }
            return panels;
        }
    }
    for(size_t page = 0; page < _notebook->GetPageCount(); ++page)
    {
        panels.push_back(dynamic_cast<EditorPanel*>(_notebook->GetPage(page)));
    }
    return panels;
}

// Switches tabs without the notebook's page change events, which can arrive in the middle of closing the window.
void EditorFrame::_showPanel(EditorPanel* panel)
{
    _notebook->ChangeSelection(static_cast<size_t>(_notebook->GetPageIndex(panel)));
    _onActivePanelChanged();
}

// Asks about unsaved changes first. Closing the last tab closes the window.
void EditorFrame::_closePanel(EditorPanel* panel)
{
    if(_notebook->GetPageIndex(panel) == wxNOT_FOUND)
    {
        return;
    }
    if(panel->hasUnsavedText())
    {
        _showPanel(panel);
    }
    if(!panel->confirmClose())
    {
        return;
    }

    // Closing the last tab closes the window. The session stops holding the tab's text as soon as it's gone, so text
    // the user chose not to save doesn't come back.
    if(_notebook->GetPageCount() == 1)
    {
        Destroy();
    }
    else
    {
        _notebook->DeletePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));
        _updateTabBarHeight();
        _onActivePanelChanged();
    }
    _sendAppEvent(EVT_SAVE_SESSION);
}

// Closes the tab without asking, for a tab whose editor ran out of memory partway through taking text, which can
// leave Scintilla's document half-grown. A window whose last tab it was keeps an empty tab instead.
void EditorFrame::_discardPanel(EditorPanel* panel)
{
    if(_notebook->GetPageCount() == 1)
    {
        _addPanel();
    }
    _notebook->DeletePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));
    _updateTabBarHeight();
    _onActivePanelChanged();
    _sendAppEvent(EVT_SAVE_SESSION);
}

// Swaps a tab damaged by running out of memory for a new one in its place, holding the unsaved text it had as changes
// to its file, as the session brings them back. The damaged tab goes first, to make room. False when the new tab runs
// out of memory too, and is discarded in turn.
bool EditorFrame::_restoreDamagedPanel(EditorPanel* panel, const SessionTabModel& tab,
                                       const std::optional<std::string>& unsavedText)
{
    const SettingsModel settings = SettingsManager::load(*wxConfig::Get());

    // The notebook deletes its pages.
    auto* restored = new EditorPanel(_notebook, settings, loadTheme(settings), tab.tabID);
    _notebook->InsertPage(static_cast<size_t>(_notebook->GetPageIndex(panel)), restored, restored->getDisplayName(),
                          true);
    _notebook->DeletePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));

    DocumentLoadResult saved;
    saved.document.path = tab.path;
    try
    {
        restored->restoreTab(tab, saved, unsavedText, settings);
    }
    catch(const std::bad_alloc&)
    {
        _discardPanel(restored);
        return false;
    }
    _updateTabLabel(restored);
    _updateTabBarHeight();
    _onActivePanelChanged();
    _sendAppEvent(EVT_SAVE_SESSION);
    return true;
}

// Asks about each tab with unsaved changes, showing it first. A tab answered Save or Don't Save closes at once, so
// a Cancel for a later tab doesn't leave it open to be asked about again. Returns false when the window should stay.
bool EditorFrame::_confirmClosePanels()
{
    for(EditorPanel* panel = _findUnsavedPanel(); panel != nullptr; panel = _findUnsavedPanel())
    {
        _showPanel(panel);
        Raise();
        if(!panel->confirmClose())
        {
            return false;
        }
        if(_notebook->GetPageCount() == 1)
        {
            return true;
        }
        _notebook->DeletePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));
        _updateTabBarHeight();
    }
    return true;
}

// A tab bar height of 0 hides it, and -1 sizes it to the tabs.
void EditorFrame::_updateTabBarHeight()
{
    const bool showTabBar =
        _notebook->GetPageCount() > 1 || SettingsManager::load(*wxConfig::Get()).showTabBarWithOneTab;
    _notebook->SetTabCtrlHeight(showTabBar ? -1 : 0);
}

//----------------------------------------------------------------------------------------------------------------------
// Dragging tabs
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::_onTabDragStarted(int page)
{
    const auto index = static_cast<size_t>(page);
    _draggedPanel = dynamic_cast<EditorPanel*>(_notebook->GetPage(index));
    _closeTabGhost();

    // The ghost is a child of this window, which deletes it if it closes first.
    _tabGhost = new TabGhostFrame(_notebook, index);
    _tabGhost->follow(wxGetMousePosition());
}

// The notebook moves a tab dropped on another window's tab bar itself, before this runs.
void EditorFrame::_onTabDragDone()
{
    _sendAppEvent(EVT_SAVE_SESSION_SOON);

    EditorPanel* panel = _draggedPanel.get();
    _draggedPanel = nullptr;
    _closeTabGhost();
    if(panel == nullptr)
    {
        return;
    }

    if(_notebook->GetPageIndex(panel) == wxNOT_FOUND)
    {
        auto* destination = dynamic_cast<EditorFrame*>(wxGetTopLevelParent(panel));
        if(destination != nullptr)
        {
            destination->_onPanelMovedIn(panel);
            destination->Raise();
        }
        _onPanelMovedOut();
        return;
    }

    EditorFrame* destination = _findFrameAt(wxGetMousePosition(), this);
    if(destination == nullptr)
    {
        // A window's only tab stays: dragging it out would only make the same window again.
        if(_notebook->GetPageCount() > 1)
        {
            _moveToNewWindow(panel);
        }
        return;
    }

    // Dropped anywhere else on another window, the tab moves there too. When that window hides its tab bar, this is
    // the only way in.
    if(destination != this)
    {
        _notebook->RemovePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));
        destination->_addMovedPanel(panel);
        destination->Raise();
        _onPanelMovedOut();
    }
}

// The window at a point on the screen, among padish's windows. A point the preferred window covers is in it; otherwise
// the window active most recently wins where they overlap, since wxFindWindowAtPoint() goes by the order they were made
// in on macOS and GTK.
EditorFrame* EditorFrame::_findFrameAt(const wxPoint& point, EditorFrame* preferred)
{
    const auto isAt = [&point](const EditorFrame* frame)
    {
        return frame->IsShown() && !frame->IsIconized() && frame->GetScreenRect().Contains(point);
    };
    if(preferred != nullptr && isAt(preferred))
    {
        return preferred;
    }
    for(EditorFrame* frame : listFramesByActivation())
    {
        if(isAt(frame))
        {
            return frame;
        }
    }
    return nullptr;
}

void EditorFrame::_closeTabGhost()
{
    if(_tabGhost == nullptr)
    {
        return;
    }
    _tabGhost->Destroy();
    _tabGhost = nullptr;
}

// Opens the tab in a new window of the same size, placed with its tab bar under the pointer.
void EditorFrame::_moveToNewWindow(EditorPanel* panel)
{
    _notebook->RemovePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));
    _onPanelMovedOut();

    // Top-level windows have no parent to delete them; wxWidgets deletes them itself after they close.
    auto* frame = new EditorFrame(panel);
    frame->SetSize(GetSize());
    frame->Move(wxGetMousePosition() - FromDIP(wxPoint(80, 40)));
    frame->Show();
}

// Adds a tab that another window has already removed.
void EditorFrame::_addMovedPanel(EditorPanel* panel)
{
    // wxAuiNotebook only adds a page that's already its child, and the panel is still a child of the notebook it was
    // dragged out of.
    panel->Reparent(_notebook);
    _notebook->AddPage(panel, panel->getDisplayName(), true);
    _onPanelMovedIn(panel);
}

void EditorFrame::_onPanelMovedIn(EditorPanel* panel)
{
    _updateTabLabel(panel);
    _updateTabBarHeight();
    _onActivePanelChanged();
}

// Closes the window when the tab that moved out was its last.
void EditorFrame::_onPanelMovedOut()
{
    if(_notebook->GetPageCount() == 0)
    {
        Destroy();
        return;
    }
    _updateTabBarHeight();
    _onActivePanelChanged();
}

//----------------------------------------------------------------------------------------------------------------------
// Opening and closing
//----------------------------------------------------------------------------------------------------------------------

bool EditorFrame::openFile(const wxString& path)
{
    // A path from the command line can be relative to the shell's folder, and Open Recent needs it to work from
    // anywhere.
    wxFileName file(path);
    file.MakeAbsolute();

    const EditorPanel* shown = _showOpenDocument(file.GetFullPath());
    if(shown != nullptr)
    {
        _addRecentFile(shown->getDocument().path);
        return true;
    }

    const DocumentLoadResult loaded = DocumentManager::load(file.GetFullPath());
    if(_showLoadProblem(file.GetFullPath(), loaded))
    {
        return false;
    }

    EditorPanel* panel = _getActivePanel();
    if(panel == nullptr || !panel->isReusable())
    {
        panel = _addPanel();
    }
    try
    {
        panel->showDocument(loaded);
    }
    catch(const std::bad_alloc&)
    {
        _discardPanel(panel);
        DialogUtil::showError(this, wxString::Format(L"Couldn’t open “%s”.", file.GetFullName()),
                              OUT_OF_MEMORY_DETAILS);
        return false;
    }
    _updateTabLabel(panel);
    _onActivePanelChanged();
    Show();
    Raise();
    _addRecentFile(loaded.document.path);
    return true;
}

// Shows the tab that already holds the file, in whichever window has it, so a file isn't open twice. Returns null
// when no tab holds it.
EditorPanel* EditorFrame::_showOpenDocument(const wxString& path)
{
    for(wxWindow* window : wxTopLevelWindows)
    {
        auto* frame = dynamic_cast<EditorFrame*>(window);
        if(frame == nullptr || wxTheApp->IsScheduledForDestruction(frame))
        {
            continue;
        }
        for(EditorPanel* panel : frame->listPanels())
        {
            const wxString& openPath = panel->getDocument().path;
            if(!openPath.empty() && DocumentManager::isSameFile(openPath, path))
            {
                frame->_showPanel(panel);
                frame->Show();
                frame->Raise();
                return panel;
            }
        }
    }
    return nullptr;
}

// Returns true when the file couldn't be loaded, after saying why.
bool EditorFrame::_showLoadProblem(const wxString& path, const DocumentLoadResult& loaded)
{
    const wxString name = wxFileName(path).GetFullName();
    if(loaded.systemErrorCode)
    {
        DialogUtil::showError(this, wxString::Format(L"Couldn’t open “%s”.", name),
                              wxSysErrorMsgStr(*loaded.systemErrorCode));
        return true;
    }
    if(loaded.tooLarge)
    {
        DialogUtil::showError(this, wxString::Format(L"“%s” is too large to open.", name),
                              "Padish can open files with up to 2 GB of text.");
        return true;
    }
    if(loaded.outOfMemory)
    {
        DialogUtil::showError(this, wxString::Format(L"Couldn’t open “%s”.", name), OUT_OF_MEMORY_DETAILS);
        return true;
    }
    return false;
}

void EditorFrame::print(wxPageSetupDialogData& pageSetup)
{
    EditorPanel* panel = _getActivePanel();
    const wxStyledTextCtrl* editor = panel->getEditor();
    wxPrintDialogData printDialogData = buildPrintDialogData(pageSetup);
    printDialogData.EnableSelection(editor->GetSelectionStart() < editor->GetSelectionEnd());
    wxPrinter printer(&printDialogData);
    EditorPrintout printout(*panel, loadPaperTheme(), pageSetup,
                            [&printer] { return printer.GetPrintDialogData().GetSelection(); });
    printPages(this, printer, printout, pageSetup, panel->getDisplayName(), true);
}

void EditorFrame::showPrintPreview(wxPageSetupDialogData& pageSetup)
{
    EditorPanel* panel = _getActivePanel();
    const ThemeModel theme = loadPaperTheme();

    // The whole tab, also when printed from the preview, whose printer's dialog the printout can't ask about the
    // selection.
    const auto wholeTab = []
    {
        return false;
    };
    wxPrintDialogData printDialogData = buildPrintDialogData(pageSetup);
    // The preview deletes both printouts.
    auto previewPrintout = std::make_unique<EditorPrintout>(*panel, theme, pageSetup, wholeTab);
    auto printPrintout = std::make_unique<EditorPrintout>(*panel, theme, pageSetup, wholeTab);
    auto preview = std::make_unique<EditorPrintPreview>(previewPrintout.release(), printPrintout.release(),
                                                        &printDialogData, pageSetup, panel->getDisplayName());
    if(!preview->IsOk())
    {
        DialogUtil::showError(this, wxString::Format(L"Couldn’t preview “%s”.", panel->getDisplayName()),
                              L"There’s no printer to lay out the pages for.");
        return;
    }

    auto* previewFrame = new PrintPreviewFrame(preview.release(), this,
                                               wxString::Format(L"Print Preview of “%s”", panel->getDisplayName()));
    previewFrame->Initialize();
    previewFrame->Show();
}

// There's no question first: Undo brings the changes back.
void EditorFrame::_reloadFromDisk(EditorPanel* panel, std::optional<Encoding> encoding)
{
    DocumentLoadResult loaded = DocumentManager::load(panel->getDocument().path, encoding);
    if(_showLoadProblem(panel->getDocument().path, loaded))
    {
        return;
    }

    // Running out of memory partway through the reload can leave the tab's document damaged, and Undo with it, so
    // unsaved changes are copied first. Without the memory for the copy, the tab stays as it is.
    const wxString name = panel->getDisplayName();
    const SessionTabModel tab = panel->buildSessionTab();
    std::optional<std::string> unsavedText;
    try
    {
        if(panel->hasUnsavedText())
        {
            unsavedText = std::string(panel->getText());
        }
    }
    catch(const std::bad_alloc&)
    {
        DialogUtil::showError(this, wxString::Format(L"Couldn’t reload “%s”.", name), OUT_OF_MEMORY_DETAILS);
        return;
    }

    try
    {
        panel->reloadDocument(loaded);
    }
    catch(const std::bad_alloc&)
    {
        // The new text goes first, to leave room for the unsaved changes.
        loaded = DocumentLoadResult{};
        bool isRestored = false;
        if(unsavedText)
        {
            isRestored = _restoreDamagedPanel(panel, tab, unsavedText);
        }
        else
        {
            _discardPanel(panel);
        }
        DialogUtil::showError(this, wxString::Format(L"Couldn’t reload “%s”.", name),
                              isRestored ? L"There isn’t enough memory to hold it. Its tab shows your unsaved changes."
                                         : L"There isn’t enough memory to hold it, so its tab has closed.");
        return;
    }
    _updateTabLabel(panel);
    _updateTitle();
    _updateDocumentStatus();

    // The session keeps the encoding a file was read in, which may have changed without the text.
    _sendAppEvent(EVT_SAVE_SESSION_SOON);

    if(loaded.unreadable)
    {
        panel->showUnreadableBytes(*loaded.unreadable);
    }
}

// Waits until the event that activated the window or showed the tab is done. A window that isn't active, because it's
// behind another or has a dialog open over it, such as the question before closing, is checked when it's activated.
void EditorFrame::_checkDiskSoon()
{
    CallAfter(
        [this]
        {
            EditorPanel* panel = _getActivePanel();
            if(panel != nullptr && IsActive() && !wxTheApp->IsScheduledForDestruction(this))
            {
                _checkDisk(panel);
            }
        });
}

// A file without unsaved changes is reloaded without asking, since Undo brings the old text back.
void EditorFrame::_checkDisk(EditorPanel* panel)
{
    const DiskCheckResult checked = DocumentManager::checkDisk(panel->getDocument());
    if(checked.status == DiskStatus::UNCHANGED)
    {
        return;
    }

    // Taken before any question, so a check while it's open finds nothing new.
    panel->setStamp(checked.stamp);
    _sendAppEvent(EVT_SAVE_SESSION_SOON);

    if(checked.status == DiskStatus::MISSING)
    {
        panel->showMissingFile();
        return;
    }
    if(!panel->getEditor()->GetModify() || panel->confirmReload())
    {
        _reloadFromDisk(panel);
    }
}

void EditorFrame::_onOpen()
{
    wxFileDialog dialog(this, "Open", wxEmptyString, wxEmptyString, wxFileSelectorDefaultWildcardStr,
                        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if(dialog.ShowModal() == wxID_OK)
    {
        openFile(dialog.GetPath());
    }
}

// A close that can't be vetoed comes from quitting, which has already saved the session with this window in it.
void EditorFrame::_onClose(wxCloseEvent& event)
{
    if(!event.CanVeto())
    {
        Destroy();
        return;
    }

    // Closing the last window quits padish, so it keeps the session as Exit does: with Restore Session on, the window
    // and its unsaved changes come back at the next launch instead of being asked about now.
    const std::vector<EditorFrame*> frames = listFramesByActivation();
    if(frames.size() == 1 && frames.front() == this)
    {
        wxCommandEvent quit(EVT_SAVE_SESSION_FOR_QUIT);
        quit.SetEventObject(this);
        ProcessWindowEvent(quit);
        if(quit.GetInt() != 0)
        {
            Destroy();
            return;
        }
    }

    if(_confirmClosePanels())
    {
        Destroy();
    }
    else
    {
        event.Veto();
    }

    // Tabs answered Save or Don't Save have closed even when a later one was cancelled.
    _sendAppEvent(EVT_SAVE_SESSION);
}

//----------------------------------------------------------------------------------------------------------------------
// Recent files
//----------------------------------------------------------------------------------------------------------------------

// A file that's gone stays in the list until it's chosen and padish has said it couldn't open it.
void EditorFrame::_openRecentFile(const wxString& path)
{
    if(!openFile(path) && !DocumentManager::fileExists(path))
    {
        SettingsManager::removeRecentFile(getSettingsConfig(), path);
        _updateAllRecentFilesMenus();
    }
}

// The files, then Clear Menu, as macOS apps show them.
void EditorFrame::_updateRecentFilesMenu()
{
    while(_recentFilesMenu->GetMenuItemCount() > 0)
    {
        _recentFilesMenu->Destroy(_recentFilesMenu->FindItemByPosition(0));
    }

    const std::vector<wxString> labels = formatRecentFileLabels(SettingsManager::loadRecentFiles(*wxConfig::Get()));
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

void EditorFrame::_addRecentFile(const wxString& path)
{
    SettingsManager::addRecentFile(getSettingsConfig(), path);
    _updateAllRecentFilesMenus();
}

// Every window's File menu shows the same list.
void EditorFrame::_updateAllRecentFilesMenus()
{
    for(wxWindow* window : wxTopLevelWindows)
    {
        auto* frame = dynamic_cast<EditorFrame*>(window);
        if(frame != nullptr && frame->_recentFilesMenu != nullptr)
        {
            frame->_updateRecentFilesMenu();
        }
    }
}

//----------------------------------------------------------------------------------------------------------------------
// Finding
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::_openFindDialog(bool showReplace)
{
    if(_findDialog == nullptr)
    {
        // The frame deletes the dialog along with its other child windows.
        _findDialog = new FindDialog(this, [this](FindAction action) { _onFindAction(action); });
    }
    _findDialog->open(showReplace);
}

void EditorFrame::_onFindAction(FindAction action)
{
    const FindOptions options = _findDialog->getOptions();
    EditorPanel* panel = _getActivePanel();
    switch(action)
    {
        case FindAction::NEXT:
            _showSearchProblem(options, panel->find(options, FindDirection::NEXT));
            return;
        case FindAction::PREVIOUS:
            _showSearchProblem(options, panel->find(options, FindDirection::PREVIOUS));
            return;
        case FindAction::REPLACE:
            _showSearchProblem(options, panel->replace(options));
            return;
        case FindAction::REPLACE_ALL:
            _showSearchProblem(options, panel->replaceAll(options));
            return;
    }
}

// Find Next and Find Previous search for what the find dialog holds, whether it's open or not.
void EditorFrame::_findAgain(FindDirection direction)
{
    const FindOptions options = _findDialog != nullptr ? _findDialog->getOptions() : FindOptions();
    if(options.text.empty())
    {
        _openFindDialog(false);
        return;
    }
    _showSearchProblem(options, _getActivePanel()->find(options, direction));
}

void EditorFrame::_showSearchProblem(const FindOptions& options, const SearchResult& result)
{
    wxString message;
    wxString detail;
    switch(result.status)
    {
        case SearchStatus::FOUND:
            return;
        case SearchStatus::NOT_FOUND:
            message = wxString::Format(L"Can’t find “%s”.", options.text);
            break;
        case SearchStatus::INVALID_PATTERN:
            message = L"That regular expression isn’t valid.";
            detail = formatPatternError(result.patternError);
            break;
        case SearchStatus::TOO_COMPLEX:
            message = "The regular expression needs too much work to search this document.";
            detail = "Nested repeats, such as (a+)+, are a common cause.";
            break;
        case SearchStatus::OUT_OF_MEMORY:
            message = L"There isn’t enough memory to replace every match.";
            detail = L"Undo takes back any replacements already made.";
            break;
    }

    // Shown over the find dialog when it's open, so it doesn't come up behind it.
    wxWindow* parent = this;
    if(_findDialog != nullptr && _findDialog->IsShown())
    {
        parent = _findDialog;
    }
    const long icon = result.status == SearchStatus::NOT_FOUND ? wxICON_INFORMATION : wxICON_WARNING;
    wxMessageDialog dialog(parent, message, "Padish", wxOK | icon);
    dialog.SetExtendedMessage(detail);
    dialog.ShowModal();
}

void EditorFrame::_goToLine()
{
    wxStyledTextCtrl* editor = _getActivePanel()->getEditor();
    const int lineCount = editor->GetLineCount();
    const long line = wxGetNumberFromUser(wxString::Format("The document has %d lines.", lineCount),
                                          "Line:", "Go To Line", editor->GetCurrentLine() + 1, 1, lineCount, this);

    // wxGetNumberFromUser() returns -1 when the dialog is cancelled.
    if(line > 0)
    {
        editor->GotoLine(static_cast<int>(line) - 1);
    }
}

//----------------------------------------------------------------------------------------------------------------------
// Settings
//----------------------------------------------------------------------------------------------------------------------

// Picked by how dark the window background is rather than by the system's setting: on Windows, an app stays light until
// it asks for dark mode.
ThemeModel EditorFrame::loadTheme(const SettingsModel& settings)
{
    const bool hasDarkBackground = wxSystemSettings::GetAppearance().IsUsingDarkBackground();
    return ThemeManager::loadTheme(ThemeManager::getThemesFolder(AppUtil::getDataFolder()),
                                   hasDarkBackground ? settings.darkTheme : settings.lightTheme, hasDarkBackground);
}

void EditorFrame::changeSettings(wxWindow* parent, const std::function<void(SettingsModel&)>& change)
{
    SettingsResourceAccess& config = getSettingsConfig();
    const AppAppearance appearance = SettingsManager::load(config).appearance;

    // The config keeps the change even when its file can't be written, so the windows still take it.
    if(!SettingsManager::change(config, change))
    {
        DialogUtil::showError(parent, L"Couldn’t save your settings.",
                              "Padish will start with its earlier settings next time.");
    }

    for(wxWindow* window : wxTopLevelWindows)
    {
        wxCommandEvent event(EVT_SETTINGS_CHANGED);
        event.SetEventObject(window);
        window->ProcessWindowEventLocally(event);
    }

    // The windows take their new colours from the system's colour change event, once the settings are saved.
    const AppAppearance changed = SettingsManager::load(config).appearance;
    if(changed != appearance)
    {
        AppUtil::applyAppearance(*wxTheApp, changed);
    }
}

void EditorFrame::chooseFont(wxWindow* parent)
{
    const SettingsModel saved = SettingsManager::load(*wxConfig::Get());
    const std::optional<FontModel> font = askForFont(parent, FontModel{ saved.fontFace, saved.fontSize });
    if(!font)
    {
        return;
    }
    changeSettings(parent,
                   [&font](SettingsModel& settings)
                   {
                       settings.fontFace = font->face;
                       settings.fontSize = font->size;
                   });
}

std::optional<FontModel> EditorFrame::askForFont(wxWindow* parent, const FontModel& font)
{
    FontDialog dialog(parent, FontUtil::buildEditorFont(font.face, font.size).GetFaceName(), font.size);
    if(dialog.ShowModal() != wxID_OK)
    {
        return std::nullopt;
    }
    return FontModel{ dialog.getFaceName(), dialog.getSize() };
}

void EditorFrame::_applySettings(const SettingsModel& settings)
{
    _updateStatusBar(settings);
    _updateTabBarHeight();

    // Applying a theme wraps the whole document again, so a tab whose theme is the same keeps its styles.
    const ThemeModel theme = loadTheme(settings);
    for(EditorPanel* panel : listPanels())
    {
        if(panel->getTheme() != theme)
        {
            panel->applyTheme(theme);
        }
        panel->applySettings(settings);
    }
}

void EditorFrame::_updateStatusBar(const SettingsModel& settings)
{
    const bool showStatusBar = _showStatusBar.value_or(settings.showStatusBar);
    if(showStatusBar != GetStatusBar()->IsShown())
    {
        GetStatusBar()->Show(showStatusBar);
        SendSizeEvent();
    }
}

bool EditorFrame::isInFront() const
{
    for(wxWindow* window : wxTopLevelWindows)
    {
        auto* topLevel = dynamic_cast<wxTopLevelWindow*>(window);
        if(topLevel != nullptr && topLevel->IsActive())
        {
            wxWindow* parent = topLevel->GetParent();
            return topLevel == this || (parent != nullptr && wxGetTopLevelParent(parent) == this);
        }
    }
    return false;
}

std::vector<EditorFrame*> EditorFrame::listFramesByActivation()
{
    std::vector<EditorFrame*> frames;
    for(const wxWeakRef<EditorFrame>& frame : activationOrder)
    {
        if(frame.get() != nullptr && !wxTheApp->IsScheduledForDestruction(frame.get()))
        {
            frames.push_back(frame.get());
        }
    }
    for(wxWindow* window : wxTopLevelWindows)
    {
        auto* frame = dynamic_cast<EditorFrame*>(window);
        if(frame != nullptr && !wxTheApp->IsScheduledForDestruction(frame) &&
           std::find(frames.begin(), frames.end(), frame) == frames.end())
        {
            frames.push_back(frame);
        }
    }
    return frames;
}

// The active top-level window when it's neither this window nor one of its own, such as its find dialog. Null when
// padish isn't the active app.
wxWindow* EditorFrame::_findWindowInFront() const
{
    for(wxWindow* window : wxTopLevelWindows)
    {
        auto* topLevel = dynamic_cast<wxTopLevelWindow*>(window);
        if(topLevel == nullptr || !topLevel->IsActive())
        {
            continue;
        }

        wxWindow* parent = topLevel->GetParent();
        if(topLevel == this || (parent != nullptr && wxGetTopLevelParent(parent) == this))
        {
            return nullptr;
        }
        return topLevel;
    }
    return nullptr;
}

// The window in front, when it isn't this one or one of its own: another window's dialog, or, with no padish window
// active, the key window, such as the About panel on macOS. False when nothing was closed.
bool EditorFrame::_closeWindowInFront()
{
    wxWindow* front = _findWindowInFront();
    if(front != nullptr)
    {
        front->Close();
        return true;
    }
    if(!isInFront())
    {
        AppUtil::closeKeyWindow();
        return true;
    }
    return false;
}

//----------------------------------------------------------------------------------------------------------------------
// Updates
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::showUpdateStatus(const UpdateStatusModel& status)
{
    // The notice of a downloaded update has Restart and Later, and every other message has Close. wxWidgets draws its
    // own close button's background before the bar has its colours, which shows as a black square on macOS, and the
    // bar hides that button while it has others.
    const bool isReady = std::holds_alternative<UpdateStatus::Ready>(status);
    if(_updateBar->GetButtonCount() == 0 || _updateBar->HasButtonId(RESTART_TO_UPDATE) != isReady)
    {
        for(const int button : { RESTART_TO_UPDATE, HIDE_UPDATE_BAR })
        {
            if(_updateBar->HasButtonId(button))
            {
                _updateBar->RemoveButton(button);
            }
        }
        if(isReady)
        {
            _updateBar->AddButton(RESTART_TO_UPDATE, "Restart");
            _updateBar->AddButton(HIDE_UPDATE_BAR, "Later");
        }
        else
        {
            _updateBar->AddButton(HIDE_UPDATE_BAR, "Close");
        }
    }

    if(const auto* ready = std::get_if<UpdateStatus::Ready>(&status))
    {
        _updateBar->ShowMessage(
            wxString::Format("Padish %s is ready. Restart to update.", wxString::FromUTF8(ready->version)),
            wxICON_INFORMATION);
    }
    else if(const auto* downloading = std::get_if<UpdateStatus::Downloading>(&status))
    {
        _updateBar->ShowMessage(wxString::Format(L"Downloading an update… %d%%", downloading->percent),
                                wxICON_INFORMATION);
    }
    else if(std::holds_alternative<UpdateStatus::Failed>(status))
    {
        _updateBar->ShowMessage(L"Couldn’t check for updates.", wxICON_WARNING);
    }
    else if(std::holds_alternative<UpdateStatus::UpToDate>(status))
    {
        _updateBar->ShowMessage("Padish is up to date.", wxICON_INFORMATION);
    }
    else if(std::holds_alternative<UpdateStatus::Checking>(status))
    {
        _updateBar->ShowMessage(L"Checking for updates…", wxICON_INFORMATION);
    }
}

void EditorFrame::refreshUpdateStatus(const UpdateStatusModel& status)
{
    if(_updateBar->IsShown())
    {
        showUpdateStatus(status);
    }
}

void EditorFrame::_buildUpdateBar()
{
    if(!UpdateManager::isAvailable())
    {
        return;
    }

    // It starts hidden, above the tabs.
    _updateBar = new wxInfoBar(this);
    GetSizer()->Prepend(_updateBar, wxSizerFlags().Expand());

    // A button without a handler closes the bar, which is all Later and Close do.
    _updateBar->Bind(
        wxEVT_BUTTON, [this](wxCommandEvent&) { _sendAppEvent(EVT_RESTART_TO_UPDATE); }, RESTART_TO_UPDATE);
}

//----------------------------------------------------------------------------------------------------------------------
// Title, tabs and status bar
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::_updateTitle()
{
    const EditorPanel* panel = _getActivePanel();
    if(panel == nullptr)
    {
        return;
    }
    // The bullet shows unsaved changes when the tab bar is hidden, and on Windows and Linux, which have no counterpart
    // to the Mac's dot in the close button.
    SetTitle(formatTabName(*panel));
    SetRepresentedFilename(panel->getDocument().path);
    OSXSetModified(panel->getEditor()->GetModify());
}

void EditorFrame::_updateTabLabel(EditorPanel* panel)
{
    const int index = _notebook->GetPageIndex(panel);
    if(index == wxNOT_FOUND)
    {
        return;
    }
    const auto page = static_cast<size_t>(index);
    _notebook->SetPageText(page, formatTabName(*panel));
    _notebook->SetPageToolTip(page, panel->getDocument().path);
}

void EditorFrame::_updatePosition()
{
    const EditorPanel* panel = _getActivePanel();
    if(panel == nullptr)
    {
        return;
    }
    const wxStyledTextCtrl* editor = panel->getEditor();
    const int position = editor->GetCurrentPos();
    const int line = editor->LineFromPosition(position) + 1;
    const int column = editor->GetColumn(position) + 1;
    SetStatusText(wxString::Format("Ln %d, Col %d", line, column), POSITION_FIELD);
}

void EditorFrame::_updateDocumentStatus()
{
    const EditorPanel* panel = _getActivePanel();
    if(panel == nullptr)
    {
        return;
    }
    SetStatusText(formatIndentation(panel->getEditorSettings()), INDENTATION_FIELD);
    SetStatusText(EditorPanel::formatEncoding(panel->getDocument().encoding), ENCODING_FIELD);
    SetStatusText(formatLineEnding(panel->getDocument().lineEnding), LINE_ENDING_FIELD);
    SetStatusText(SyntaxStyler::getDisplayName(panel->getLanguage()), LANGUAGE_FIELD);
}

void EditorFrame::_onActivePanelChanged()
{
    const EditorPanel* panel = _getActivePanel();
    if(panel == nullptr)
    {
        return;
    }
    _updateTitle();
    _updatePosition();
    _updateDocumentStatus();
    panel->getEditor()->SetFocus();
    _sendAppEvent(EVT_SAVE_SESSION_SOON);
    _checkDiskSoon();
}

void EditorFrame::_sendAppEvent(wxEventType type)
{
    wxCommandEvent event(type);
    event.SetEventObject(this);
    ProcessWindowEvent(event);
}

//----------------------------------------------------------------------------------------------------------------------
