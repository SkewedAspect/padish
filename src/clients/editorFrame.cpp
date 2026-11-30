//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#include <array>
#include <initializer_list>
#include <wx/config.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/numdlg.h>
#include <wx/sizer.h>
#include <wx/statusbr.h>
#include <wx/stc/stc.h>
#include <wx/utils.h>

// Clients
#include "clients/appIcon.h"
#include "clients/editorFrame.h"
#include "clients/fontDialog.h"

// Managers
#include "managers/document.h"
#include "managers/settings.h"

// Utils
#include "utils/dialog.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
enum StatusField
{
    POSITION_FIELD,
    ENCODING_FIELD,
    LINE_ENDING_FIELD,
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
    NEXT_TAB,
    PREVIOUS_TAB,
    HIDE_SINGLE_TAB_BAR,
};

// wxWidgets and Scintilla both pass search options as bit flags, in signed ints, which are tested as unsigned.
int getSearchFlags(const wxFindReplaceData& data)
{
    const auto findFlags = static_cast<unsigned int>(data.GetFlags());
    unsigned int searchFlags = 0;
    if((findFlags & wxFR_MATCHCASE) != 0)
    {
        searchFlags |= wxSTC_FIND_MATCHCASE;
    }
    if((findFlags & wxFR_WHOLEWORD) != 0)
    {
        searchFlags |= wxSTC_FIND_WHOLEWORD;
    }
    return static_cast<int>(searchFlags);
}

bool isSearchForward(const wxFindReplaceData& data)
{
    return (static_cast<unsigned int>(data.GetFlags()) & wxFR_DOWN) != 0;
}

// The find dialog and the replace dialog are one class with a style bit.
bool hasReplace(const wxFindReplaceDialog& dialog)
{
    return (static_cast<unsigned long>(dialog.GetWindowStyleFlag()) & wxFR_REPLACEDIALOG) != 0;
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
}

//----------------------------------------------------------------------------------------------------------------------
// Construction
//----------------------------------------------------------------------------------------------------------------------

EditorFrame::EditorFrame(EditorPanel* movedPanel)
    : wxFrame(nullptr, wxID_ANY, "Padish", wxDefaultPosition, wxSize(800, 600))
{
    SetIcons(AppIcon::load());

    const SettingsModel saved = SettingsManager::load(*wxConfig::Get());
    _showTabBarWithOneTab = saved.showTabBarWithOneTab;
    _buildStatusBar(saved);
    _buildNotebook();
    _buildMenuBar(saved);

    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& event) { _onClose(event); });

    // The editor keeps keyboard focus while its window is in the background, so Scintilla would keep blinking the
    // caret, waking padish twice a second. Without focus it stops the timer and hides the caret, as macOS editors do
    // in inactive windows.
    Bind(wxEVT_ACTIVATE,
         [this](wxActivateEvent& event)
         {
             const EditorPanel* panel = _getActivePanel();
             if(panel != nullptr)
             {
                 panel->getEditor()->SetSTCFocus(event.GetActive());
             }
             event.Skip();
         });

    // wxStyledTextCtrl picks its colours once, when it's created, so a switch between light and dark mode would leave
    // it in the old ones.
    Bind(wxEVT_SYS_COLOUR_CHANGED,
         [this](wxSysColourChangedEvent& event)
         {
             for(EditorPanel* panel : _listPanels())
             {
                 panel->applyColours();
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
    const auto onSavePoint = [this](wxStyledTextEvent& event)
    {
        EditorPanel* panel = _findPanel(event.GetEventObject());
        if(panel != nullptr)
        {
            _updateTabLabel(panel);
        }
        _updateTitle();
    };
    Bind(wxEVT_STC_SAVEPOINTREACHED, onSavePoint);
    Bind(wxEVT_STC_SAVEPOINTLEFT, onSavePoint);
    Bind(wxEVT_STC_UPDATEUI, [this](wxStyledTextEvent&) { _updatePosition(); });

    // Scintilla also zooms on its own shortcuts and on Cmd with the scroll wheel, so this is where zoom gets saved. A
    // new tab applies the saved zoom before it's the active tab, and the other tabs' zoom events from copying it here
    // aren't from the active tab, so neither saves it again.
    Bind(wxEVT_STC_ZOOM,
         [this](wxStyledTextEvent& event)
         {
             const EditorPanel* active = _getActivePanel();
             if(active == nullptr || event.GetEventObject() != active->getEditor())
             {
                 return;
             }

             const int zoom = active->getEditor()->GetZoom();
             for(const EditorPanel* panel : _listPanels())
             {
                 panel->getEditor()->SetZoom(zoom);
             }
             _changeSettings([zoom](SettingsModel& settings) { settings.zoom = zoom; });
         });

    Bind(wxEVT_FIND, [this](wxFindDialogEvent&) { _find(isSearchForward(_findData)); });
    Bind(wxEVT_FIND_NEXT, [this](wxFindDialogEvent&) { _find(isSearchForward(_findData)); });
    Bind(wxEVT_FIND_REPLACE, [this](wxFindDialogEvent&) { _replace(); });
    Bind(wxEVT_FIND_REPLACE_ALL, [this](wxFindDialogEvent&) { _replaceAll(); });
    Bind(wxEVT_FIND_CLOSE, [this](wxFindDialogEvent&) { _closeFindDialog(); });

    if(movedPanel == nullptr)
    {
        _addPanel();
        return;
    }
    _addMovedPanel(movedPanel);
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

    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(_notebook, wxSizerFlags(1).Expand());
    SetSizer(sizer);

    _notebook->Bind(wxEVT_AUINOTEBOOK_PAGE_CHANGED, [this](wxAuiNotebookEvent&) { _onActivePanelChanged(); });
    _notebook->Bind(wxEVT_AUINOTEBOOK_BG_DCLICK, [this](wxAuiNotebookEvent&) { _addPanel(); });

    // The notebook only moves a tab dropped on another window's tab bar when the receiving notebook agrees.
    _notebook->Bind(wxEVT_AUINOTEBOOK_ALLOW_DND, [](wxAuiNotebookEvent& event) { event.Allow(); });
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

void EditorFrame::_buildMenuBar(const SettingsModel& saved)
{
    auto* fileMenu = new wxMenu();
    fileMenu->Append(NEW_TAB, "New &Tab\tCtrl+T");
    fileMenu->Append(wxID_NEW, "&New Window\tCtrl+N");
    fileMenu->Append(wxID_OPEN);
    fileMenu->AppendSeparator();
    fileMenu->Append(wxID_CLOSE, "&Close Tab\tCtrl+W");
    fileMenu->Append(CLOSE_WINDOW, "Close &Window\tCtrl+Shift+W");
    fileMenu->Append(wxID_SAVE);
    fileMenu->Append(wxID_SAVEAS);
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

    auto* formatMenu = new wxMenu();
    formatMenu->Append(wxID_SELECT_FONT, "&Font...");
    formatMenu->AppendCheckItem(WORD_WRAP, "&Word Wrap");

    auto* viewMenu = new wxMenu();
    viewMenu->Append(wxID_ZOOM_IN, "Zoom &In\tCtrl+=");
    viewMenu->Append(wxID_ZOOM_OUT, "Zoom &Out\tCtrl+-");
    viewMenu->Append(wxID_ZOOM_100, "&Actual Size\tCtrl+0");
    viewMenu->AppendSeparator();
    viewMenu->AppendCheckItem(LINE_NUMBERS, "&Line Numbers");
    viewMenu->AppendCheckItem(STATUS_BAR, "&Status Bar");
    viewMenu->Check(STATUS_BAR, saved.showStatusBar);
    viewMenu->AppendSeparator();
    viewMenu->Append(NEXT_TAB, "Show &Next Tab\tCtrl+Shift+]");
    viewMenu->Append(PREVIOUS_TAB, "Show &Previous Tab\tCtrl+Shift+[");
    viewMenu->AppendCheckItem(HIDE_SINGLE_TAB_BAR, "&Hide Tab Bar With One Tab");
    viewMenu->Check(HIDE_SINGLE_TAB_BAR, !saved.showTabBarWithOneTab);

    // The menu bar owns its menus and the frame owns the menu bar.
    auto* menuBar = new wxMenuBar();
    menuBar->Append(fileMenu, "&File");
    menuBar->Append(editMenu, "&Edit");
    menuBar->Append(formatMenu, "F&ormat");
    menuBar->Append(viewMenu, "&View");
    SetMenuBar(menuBar);

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _addPanel(); }, NEW_TAB);
    // Top-level windows have no parent to delete them; wxWidgets deletes them itself after they close.
    Bind(wxEVT_MENU, [](wxCommandEvent&) { (new EditorFrame())->Show(); }, wxID_NEW);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _onOpen(); }, wxID_OPEN);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _closePanel(_getActivePanel()); }, wxID_CLOSE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, CLOSE_WINDOW);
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
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _findAgain(true); }, FIND_NEXT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _findAgain(false); }, FIND_PREVIOUS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _openFindDialog(true); }, wxID_REPLACE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _goToLine(); }, GO_TO_LINE);

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _chooseFont(); }, wxID_SELECT_FONT);

    // Word wrap belongs to each tab. The check marks follow the active tab, and the commands toggle what it has rather
    // than trusting the menu's own check state, which is only up to date while the menu is open.
    Bind(
        wxEVT_UPDATE_UI,
        [this](wxUpdateUIEvent& event)
        {
            const EditorPanel* panel = _getActivePanel();
            event.Check(panel != nullptr && panel->getEditor()->GetWrapMode() != wxSTC_WRAP_NONE);
        },
        WORD_WRAP);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            wxStyledTextCtrl* editor = _getActivePanel()->getEditor();
            const bool useWordWrap = editor->GetWrapMode() == wxSTC_WRAP_NONE;
            editor->SetWrapMode(useWordWrap ? wxSTC_WRAP_WORD : wxSTC_WRAP_NONE);
            _changeSettings([useWordWrap](SettingsModel& settings) { settings.useWordWrap = useWordWrap; });
        },
        WORD_WRAP);

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _getActivePanel()->getEditor()->ZoomIn(); }, wxID_ZOOM_IN);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _getActivePanel()->getEditor()->ZoomOut(); }, wxID_ZOOM_OUT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _getActivePanel()->getEditor()->SetZoom(0); }, wxID_ZOOM_100);

    // Line numbers apply to every tab in the window.
    Bind(
        wxEVT_UPDATE_UI,
        [this](wxUpdateUIEvent& event)
        {
            const EditorPanel* panel = _getActivePanel();
            event.Check(panel != nullptr && panel->getEditor()->GetMarginWidth(0) > 0);
        },
        LINE_NUMBERS);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            const bool showLineNumbers = _getActivePanel()->getEditor()->GetMarginWidth(0) == 0;
            for(EditorPanel* panel : _listPanels())
            {
                panel->showLineNumbers(showLineNumbers);
            }
            _changeSettings([showLineNumbers](SettingsModel& settings) { settings.showLineNumbers = showLineNumbers; });
        },
        LINE_NUMBERS);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent& event)
        {
            const bool showStatusBar = event.IsChecked();
            _showStatusBar(showStatusBar);
            _changeSettings([showStatusBar](SettingsModel& settings) { settings.showStatusBar = showStatusBar; });
        },
        STATUS_BAR);

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _notebook->AdvanceSelection(true); }, NEXT_TAB);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _notebook->AdvanceSelection(false); }, PREVIOUS_TAB);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent& event)
        {
            const bool showTabBarWithOneTab = !event.IsChecked();
            _showTabBarWithOneTab = showTabBarWithOneTab;
            _updateTabBarHeight();
            _changeSettings([showTabBarWithOneTab](SettingsModel& settings)
                            { settings.showTabBarWithOneTab = showTabBarWithOneTab; });
        },
        HIDE_SINGLE_TAB_BAR);
}

void EditorFrame::_buildStatusBar(const SettingsModel& settings)
{
    CreateStatusBar(STATUS_FIELD_COUNT);
    const std::array<int, STATUS_FIELD_COUNT> widths = { -1, FromDIP(140), FromDIP(80) };
    SetStatusWidths(STATUS_FIELD_COUNT, widths.data());
    _showStatusBar(settings.showStatusBar);
}

//----------------------------------------------------------------------------------------------------------------------
// Tabs
//----------------------------------------------------------------------------------------------------------------------

EditorPanel* EditorFrame::_addPanel()
{
    // The notebook deletes its pages.
    auto* panel = new EditorPanel(_notebook, SettingsManager::load(*wxConfig::Get()));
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
    for(EditorPanel* panel : _listPanels())
    {
        if(panel->getEditor() == editor)
        {
            return panel;
        }
    }
    return nullptr;
}

EditorPanel* EditorFrame::_findModifiedPanel() const
{
    for(EditorPanel* panel : _listPanels())
    {
        if(panel->getEditor()->GetModify())
        {
            return panel;
        }
    }
    return nullptr;
}

std::vector<EditorPanel*> EditorFrame::_listPanels() const
{
    std::vector<EditorPanel*> panels;
    panels.reserve(_notebook->GetPageCount());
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
    if(panel->getEditor()->GetModify())
    {
        _showPanel(panel);
    }
    if(!panel->confirmClose())
    {
        return;
    }

    if(_notebook->GetPageCount() == 1)
    {
        Destroy();
        return;
    }
    _notebook->DeletePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));
    _updateTabBarHeight();
    _onActivePanelChanged();
}

// Asks about each tab with unsaved changes, showing it first. A tab answered Save or Don't Save closes at once, so
// a Cancel for a later tab doesn't leave it open to be asked about again. Returns false when the window should stay.
bool EditorFrame::_confirmClosePanels()
{
    for(EditorPanel* panel = _findModifiedPanel(); panel != nullptr; panel = _findModifiedPanel())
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
    _notebook->SetTabCtrlHeight(!_showTabBarWithOneTab && _notebook->GetPageCount() == 1 ? 0 : -1);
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
    EditorPanel* panel = _draggedPanel;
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

    wxWindow* target = wxFindWindowAtPoint(wxGetMousePosition());
    if(target == nullptr)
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
    auto* destination = dynamic_cast<EditorFrame*>(wxGetTopLevelParent(target));
    if(destination != nullptr && destination != this)
    {
        _notebook->RemovePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));
        destination->_addMovedPanel(panel);
        destination->Raise();
        _onPanelMovedOut();
    }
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

void EditorFrame::openFile(const wxString& path)
{
    const DocumentLoadResult loaded = DocumentManager::load(path);
    const wxString name = wxFileName(path).GetFullName();
    if(loaded.systemErrorCode)
    {
        DialogUtil::showError(this, wxString::Format(L"Couldn’t open “%s”.", name),
                              wxSysErrorMsgStr(*loaded.systemErrorCode));
        return;
    }
    if(loaded.tooLarge)
    {
        DialogUtil::showError(this, wxString::Format(L"“%s” is too large to open.", name),
                              "Padish can open files with up to 2 GB of text.");
        return;
    }

    EditorPanel* panel = _getActivePanel();
    if(panel == nullptr || !panel->isReusable())
    {
        panel = _addPanel();
    }
    panel->showDocument(loaded);
    _updateTabLabel(panel);
    _onActivePanelChanged();
    Show();
    Raise();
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

void EditorFrame::_onClose(wxCloseEvent& event)
{
    if(event.CanVeto() && !_confirmClosePanels())
    {
        event.Veto();
        return;
    }
    Destroy();
}

//----------------------------------------------------------------------------------------------------------------------
// Finding
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::_openFindDialog(bool includeReplace)
{
    // The dialog's style can't change once it's created.
    if(_findDialog != nullptr && hasReplace(*_findDialog) != includeReplace)
    {
        _closeFindDialog();
    }

    if(_findDialog == nullptr)
    {
        // The frame deletes the dialog along with its other child windows.
        _findDialog = new wxFindReplaceDialog(this, &_findData, includeReplace ? "Replace" : "Find",
                                              includeReplace ? wxFR_REPLACEDIALOG : 0);
    }
    _findDialog->Show();
    _findDialog->Raise();
}

void EditorFrame::_closeFindDialog()
{
    _findDialog->Destroy();
    _findDialog = nullptr;
}

void EditorFrame::_findAgain(bool isForward)
{
    if(_findData.GetFindString().empty())
    {
        _openFindDialog(false);
        return;
    }
    _find(isForward);
}

// Searches the active tab from the selection towards the end or the start, then wraps around the document. Selects
// the match.
bool EditorFrame::_find(bool isForward)
{
    const wxString& text = _findData.GetFindString();
    if(text.empty())
    {
        return false;
    }

    wxStyledTextCtrl* editor = _getActivePanel()->getEditor();
    editor->SetSearchFlags(getSearchFlags(_findData));

    // Scintilla searches backwards when the target's start comes after its end.
    const auto search = [editor, &text](int start, int end)
    {
        editor->SetTargetRange(start, end);
        return editor->SearchInTarget(text);
    };

    const int length = editor->GetLength();
    int found = isForward ? search(editor->GetSelectionEnd(), length) : search(editor->GetSelectionStart(), 0);
    if(found < 0)
    {
        found = isForward ? search(0, length) : search(length, 0);
    }
    if(found < 0)
    {
        _showNotFound();
        return false;
    }

    const int matchStart = editor->GetTargetStart();
    const int matchEnd = editor->GetTargetEnd();
    editor->SetSelection(matchStart, matchEnd);

    // wxStyledTextCtrl::SetSelection() sets the selection's start and end one at a time, and Scintilla doesn't scroll
    // for either. The caret, at the match's end, takes priority if the whole match doesn't fit.
    editor->ScrollRange(matchStart, matchEnd);
    return true;
}

// Replaces the selection if it is a match, then finds the next one. Any other selection is left as it is.
void EditorFrame::_replace()
{
    const wxString& text = _findData.GetFindString();
    if(text.empty())
    {
        return;
    }

    wxStyledTextCtrl* editor = _getActivePanel()->getEditor();
    editor->SetSearchFlags(getSearchFlags(_findData));
    const int start = editor->GetSelectionStart();
    const int end = editor->GetSelectionEnd();
    editor->SetTargetRange(start, end);
    if(start != end && editor->SearchInTarget(text) == start && editor->GetTargetEnd() == end)
    {
        editor->ReplaceTarget(_findData.GetReplaceString());
        editor->SetSelection(editor->GetTargetStart(), editor->GetTargetEnd());
    }
    _find(isSearchForward(_findData));
}

void EditorFrame::_replaceAll()
{
    const wxString& text = _findData.GetFindString();
    if(text.empty())
    {
        return;
    }

    wxStyledTextCtrl* editor = _getActivePanel()->getEditor();
    editor->SetSearchFlags(getSearchFlags(_findData));
    bool hasReplaced = false;

    // One undo action, so a single Undo puts back every replacement.
    editor->BeginUndoAction();
    editor->SetTargetRange(0, editor->GetLength());
    while(editor->SearchInTarget(text) >= 0)
    {
        editor->ReplaceTarget(_findData.GetReplaceString());
        editor->SetTargetRange(editor->GetTargetEnd(), editor->GetLength());
        hasReplaced = true;
    }
    editor->EndUndoAction();

    if(!hasReplaced)
    {
        _showNotFound();
    }
}

void EditorFrame::_showNotFound()
{
    wxWindow* parent = this;
    if(_findDialog != nullptr)
    {
        parent = _findDialog;
    }
    wxMessageDialog dialog(parent, wxString::Format(L"Can’t find “%s”.", _findData.GetFindString()), "Padish",
                           wxOK | wxICON_INFORMATION);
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

// The font applies to every tab in the window.
void EditorFrame::_chooseFont()
{
    wxStyledTextCtrl* editor = _getActivePanel()->getEditor();
    FontDialog dialog(this, editor->StyleGetFaceName(wxSTC_STYLE_DEFAULT), editor->StyleGetSize(wxSTC_STYLE_DEFAULT));
    if(dialog.ShowModal() != wxID_OK)
    {
        return;
    }

    const wxString faceName = dialog.getFaceName();
    const int size = dialog.getSize();
    for(EditorPanel* panel : _listPanels())
    {
        panel->setFont(faceName, size);
    }
    _changeSettings(
        [&faceName, size](SettingsModel& settings)
        {
            settings.fontFace = faceName;
            settings.fontSize = size;
        });
}

void EditorFrame::_showStatusBar(bool showStatusBar)
{
    GetStatusBar()->Show(showStatusBar);
    SendSizeEvent();
}

// Settings changed in one window become the defaults for windows and tabs opened later. Each change reloads the saved
// settings and changes only its own value, so two windows don't overwrite each other's choices.
void EditorFrame::_changeSettings(const std::function<void(SettingsModel&)>& change)
{
    wxConfigBase& config = *wxConfig::Get();
    SettingsModel settings = SettingsManager::load(config);
    change(settings);
    if(!SettingsManager::save(config, settings))
    {
        DialogUtil::showError(this, L"Couldn’t save your settings.",
                              "Padish will start with its earlier settings next time.");
    }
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
    SetTitle(panel->getDisplayName());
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
    const wxString name = panel->getDisplayName();
    _notebook->SetPageText(page, panel->getEditor()->GetModify() ? L"• " + name : name);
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
    SetStatusText(panel->formatEncoding(), ENCODING_FIELD);
    SetStatusText(formatLineEnding(panel->getDocument().lineEnding), LINE_ENDING_FIELD);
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
}

//----------------------------------------------------------------------------------------------------------------------
