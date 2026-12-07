//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include <wx/app.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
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
#include "clients/app.h"
#include "clients/appIcon.h"
#include "clients/appSettings.h"
#include "clients/documentLabels.h"
#include "clients/documentMessages.h"
#include "clients/editorFrame.h"
#include "clients/editorFrameCommands.h"
#include "clients/editorPrintout.h"
#include "clients/nativeTabArt.h"
#include "clients/printPreviewFrame.h"
#include "clients/windowRegistry.h"

// Managers
#include "managers/document.h"
#include "managers/theme.h"
#include "managers/update.h"

// Utils
#include "utils/app.h"
#include "utils/dialog.h"
#include "utils/overloaded.h"
#include "utils/print.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
enum StatusField
{
    POSITION_FIELD,
    INDENTATION_FIELD,
    ENCODING_FIELD,
    LINE_ENDING_FIELD,
    LANGUAGE_FIELD,
    STATUS_FIELD_COUNT,
};

// What the Tab key inserts and the width that matters for it, then the other width when a modeline sets the two apart,
// as vim's ts=8 sw=4 does.
wxString formatIndentation(const EditorSettingsModel& settings)
{
    const int indentWidth = getIndentWidth(settings);
    if(settings.useSpacesForIndent)
    {
        wxString text = wxString::Format("Spaces: %d", indentWidth);
        if(settings.tabWidth != indentWidth)
        {
            text += wxString::Format(", Tab Width: %d", settings.tabWidth);
        }
        return text;
    }

    wxString text = wxString::Format("Tabs: %d", settings.tabWidth);
    if(indentWidth != settings.tabWidth)
    {
        text += wxString::Format(", Indent: %d", indentWidth);
    }
    return text;
}

// The tab's name as its label and the window's title show it, after a bullet while it has unsaved changes.
wxString formatTabName(const EditorPanel& panel)
{
    const wxString name = panel.getDisplayName();
    return panel.isModified() ? L"• " + name : name;
}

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
wxDEFINE_EVENT(EVT_SAVE_SESSION, wxCommandEvent);
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_SAVE_SESSION_SOON, wxCommandEvent);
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

    _buildStatusBar(AppSettings::load());
    _buildNotebook();
    _buildUpdateBar();
    _buildMenuBar();

    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& event) { _onClose(event); });
    Bind(EVT_SETTINGS_CHANGED, [this](wxCommandEvent&) { _applySettings(AppSettings::load()); });
    Bind(EVT_RECENT_FILES_CHANGED, [this](wxCommandEvent&) { _updateRecentFilesMenu(); });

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
                 WindowRegistry::noteActivated(*this);
             }
             event.Skip();
         });

    // wxStyledTextCtrl picks its colours once, when it's created, so a switch between light and dark mode would leave
    // it in the old ones, and in the other mode's theme.
    Bind(wxEVT_SYS_COLOUR_CHANGED,
         [this](wxSysColourChangedEvent& event)
         {
             const ThemeModel theme = AppSettings::loadTheme(AppSettings::load());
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

    // The tabs' and the editors' events come up through the notebook.
    Bind(EVT_DOCUMENT_CHANGED, [this](wxCommandEvent& event) { _onDocumentChanged(event); });
    Bind(wxEVT_STC_UPDATEUI,
         [this](wxStyledTextEvent& event)
         {
             _updatePosition();

             // Scintilla also reports restyling as a change of content.
             if((static_cast<unsigned int>(event.GetUpdated()) & wxSTC_UPDATE_CONTENT) != 0)
             {
                 _sendAppEvent(EVT_SAVE_SESSION_SOON);
             }
         });
    Bind(EVT_DOCUMENT_SAVED_AS, [](wxCommandEvent& event) { AppSettings::addRecentFile(event.GetString()); });

    // The tabs' drop targets queue the files dropped on them.
    Bind(wxEVT_DROP_FILES,
         [this](wxDropFilesEvent& event)
         {
             // The event holds the paths in an array of its own, as long as it says.
             const wxString* files = event.GetFiles();
             const std::vector<wxString> paths(files, files + event.GetNumberOfFiles());
             for(const wxString& path : paths)
             {
                 openFile(path);
             }
         });
}

void EditorFrame::_buildNotebook()
{
    const unsigned int style = static_cast<unsigned int>(wxAUI_NB_TOP) | wxAUI_NB_TAB_MOVE |
                               wxAUI_NB_TAB_EXTERNAL_MOVE | wxAUI_NB_SCROLL_BUTTONS | wxAUI_NB_WINDOWLIST_BUTTON |
                               wxAUI_NB_CLOSE_ON_ALL_TABS | wxAUI_NB_MIDDLE_CLICK_CLOSE;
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
                        if(WindowRegistry::findFrameAt(wxGetMousePosition(), source) == this)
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

bool EditorFrame::restoreTab(const SessionTabModel& tab, const DocumentLoad::Loaded& saved,
                             const std::optional<std::string>& unsavedText)
{
    const SettingsModel settings = AppSettings::load();

    auto* panel = new EditorPanel(_notebook, settings, AppSettings::loadTheme(settings), tab.tabID);
    _notebook->AddPage(panel, panel->getDisplayName(), false);
    try
    {
        panel->restoreTab(tab, saved, unsavedText);
    }
    catch(const std::bad_alloc&)
    {
        // Running out partway can leave the tab's document damaged.
        _notebook->DeletePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));
        return false;
    }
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
    const SettingsModel settings = AppSettings::load();
    auto* panel = new EditorPanel(_notebook, settings, AppSettings::loadTheme(settings));
    _notebook->AddPage(panel, panel->getDisplayName(), true);
    _onTabsChanged();
    return panel;
}

// Null only while the window is being built.
EditorPanel* EditorFrame::_getActivePanel() const
{
    return dynamic_cast<EditorPanel*>(_notebook->GetCurrentPage());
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
        _sendAppEvent(EVT_SAVE_SESSION);
        return;
    }
    _notebook->DeletePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));
    _onTabsChanged();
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
    _onTabsChanged();
}

// Swaps a tab damaged by running out of memory for a new one in its place, holding the unsaved text it had as changes
// to its file, as the session brings them back. The damaged tab goes first, to make room. False when the new tab runs
// out of memory too, and is discarded in turn.
bool EditorFrame::_restoreDamagedPanel(EditorPanel* panel, const SessionTabModel& tab,
                                       const std::optional<std::string>& unsavedText)
{
    const SettingsModel settings = AppSettings::load();

    auto* restored = new EditorPanel(_notebook, settings, AppSettings::loadTheme(settings), tab.tabID);
    _notebook->InsertPage(static_cast<size_t>(_notebook->GetPageIndex(panel)), restored, restored->getDisplayName(),
                          true);
    _notebook->DeletePage(static_cast<size_t>(_notebook->GetPageIndex(panel)));

    DocumentLoad::Loaded saved;
    saved.document.path = tab.path;
    try
    {
        restored->restoreTab(tab, saved, unsavedText);
    }
    catch(const std::bad_alloc&)
    {
        _discardPanel(restored);
        return false;
    }
    _onTabsChanged();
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
    const bool showTabBar = _notebook->GetPageCount() > 1 || AppSettings::load().showTabBarWithOneTab;
    _notebook->SetTabCtrlHeight(showTabBar ? -1 : 0);
}

// After a tab is added, closed or moved. The session takes it at once, so text in a closed tab doesn't come back.
void EditorFrame::_onTabsChanged()
{
    _updateTabBarHeight();
    _onActivePanelChanged();
    _sendAppEvent(EVT_SAVE_SESSION);
}

// Scintilla reports leaving the save point in the middle of an insert or a delete, before it has finished the change,
// so everything here waits until it's done. On GTK a new tab label draws the whole window at once, and an editor drawn
// mid-change can put the error squiggle on a run of width 0, which wxWidgets asserts on. By then the tab may have
// closed, or moved to another window, which shows it from then on.
void EditorFrame::_onDocumentChanged(const wxCommandEvent& event)
{
    const wxWeakRef<EditorPanel> panel = dynamic_cast<EditorPanel*>(event.GetEventObject());
    const auto write = static_cast<SessionWrite>(event.GetInt());
    CallAfter(
        [this, panel, write]
        {
            if(!panel || _notebook->GetPageIndex(panel) == wxNOT_FOUND)
            {
                return;
            }
            _updateTabLabel(panel);
            if(panel == _getActivePanel())
            {
                _updateTitle();
                _updateDocumentStatus();
            }
            _sendAppEvent(write == SessionWrite::NOW ? EVT_SAVE_SESSION : EVT_SAVE_SESSION_SOON);
        });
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

    EditorFrame* destination = WindowRegistry::findFrameAt(wxGetMousePosition(), this);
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
    _onTabsChanged();
}

// Closes the window when the tab that moved out was its last.
void EditorFrame::_onPanelMovedOut()
{
    if(_notebook->GetPageCount() == 0)
    {
        Destroy();
        return;
    }
    _onTabsChanged();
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

    // A file is never open twice: the tab that holds it, in whichever window has it, comes to the front instead.
    for(EditorFrame* frame : WindowRegistry::listFrames())
    {
        const EditorPanel* shown = frame->showFile(file.GetFullPath());
        if(shown != nullptr)
        {
            AppSettings::addRecentFile(shown->getDocument().path);
            return true;
        }
    }

    const DocumentLoadResult result = DocumentManager::load(file.GetFullPath());
    const auto* loaded = std::get_if<DocumentLoad::Loaded>(&result);
    if(loaded == nullptr)
    {
        _showLoadProblem(file.GetFullPath(), result);
        return false;
    }

    EditorPanel* panel = _getActivePanel();
    if(panel == nullptr || !panel->isReusable())
    {
        panel = _addPanel();
    }
    try
    {
        panel->showDocument(*loaded);
    }
    catch(const std::bad_alloc&)
    {
        _discardPanel(panel);
        DialogUtil::showError(this, wxString::Format(L"Couldn’t open “%s”.", file.GetFullName()),
                              DocumentMessages::OUT_OF_MEMORY_DETAILS);
        return false;
    }
    Show();
    Raise();
    AppSettings::addRecentFile(loaded->document.path);
    return true;
}

EditorPanel* EditorFrame::showFile(const wxString& path)
{
    for(EditorPanel* panel : listPanels())
    {
        const wxString& openPath = panel->getDocument().path;
        if(!openPath.empty() && DocumentManager::isSameFile(openPath, path))
        {
            _showPanel(panel);
            Show();
            Raise();
            return panel;
        }
    }
    return nullptr;
}

void EditorFrame::_showLoadProblem(const wxString& path, const DocumentLoadResult& result)
{
    const wxString name = wxFileName(path).GetFullName();
    const wxString message = std::holds_alternative<DocumentLoad::TooLarge>(result)
                                 ? wxString::Format(L"“%s” is too large to open.", name)
                                 : wxString::Format(L"Couldn’t open “%s”.", name);
    DialogUtil::showError(this, message, DocumentMessages::describeLoadFailure(result));
}

void EditorFrame::print(wxPageSetupDialogData& pageSetup)
{
    EditorPanel* panel = _getActivePanel();
    const wxStyledTextCtrl* editor = panel->getEditor();
    wxPrintDialogData printDialogData = PrintUtil::buildPrintDialogData(pageSetup);
    printDialogData.EnableSelection(editor->GetSelectionStart() < editor->GetSelectionEnd());
    wxPrinter printer(&printDialogData);
    EditorPrintout printout(*panel, AppSettings::loadPaperTheme(), pageSetup,
                            [&printer] { return printer.GetPrintDialogData().GetSelection(); });
    PrintUtil::print(this, printer, printout, pageSetup, panel->getDisplayName(), true);
}

void EditorFrame::showPrintPreview(wxPageSetupDialogData& pageSetup)
{
    EditorPanel* panel = _getActivePanel();
    const ThemeModel theme = AppSettings::loadPaperTheme();

    // The whole tab, also when printed from the preview, whose printer's dialog the printout can't ask about the
    // selection.
    const auto wholeTab = []
    {
        return false;
    };
    wxPrintDialogData printDialogData = PrintUtil::buildPrintDialogData(pageSetup);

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
    DocumentLoadResult result = DocumentManager::load(panel->getDocument().path, encoding);
    auto* loaded = std::get_if<DocumentLoad::Loaded>(&result);
    if(loaded == nullptr)
    {
        _showLoadProblem(panel->getDocument().path, result);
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
        DialogUtil::showError(this, wxString::Format(L"Couldn’t reload “%s”.", name),
                              DocumentMessages::OUT_OF_MEMORY_DETAILS);
        return;
    }

    try
    {
        panel->reloadDocument(*loaded);
    }
    catch(const std::bad_alloc&)
    {
        // The new text goes first, to leave room for the unsaved changes.
        *loaded = DocumentLoad::Loaded{};
        bool isRestored = false;
        if(unsavedText)
        {
            isRestored = _restoreDamagedPanel(panel, tab, unsavedText);
        }
        else
        {
            _discardPanel(panel);
        }
        DialogUtil::showError(
            this, wxString::Format(L"Couldn’t reload “%s”.", name),
            DocumentMessages::OUT_OF_MEMORY_DETAILS +
                wxString(isRestored ? L" Its tab shows your unsaved changes." : L" Its tab has closed."));
        return;
    }
    if(loaded->unreadable)
    {
        panel->showUnreadableBytes(*loaded->unreadable);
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

    if(checked.status == DiskStatus::MISSING)
    {
        panel->showMissingFile();
        return;
    }
    if(!panel->isModified() || panel->confirmReload())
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
    const std::vector<EditorFrame*> frames = WindowRegistry::listFrames();
    if(frames.size() == 1 && frames.front() == this && wxGetApp().saveSessionForQuit())
    {
        Destroy();
        return;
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
// Finding
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::_openFindDialog(bool showReplace)
{
    if(_findDialog == nullptr)
    {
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
            std::visit(
                Overloaded{
                    [this, &options](const SearchResult& result) { _showSearchProblem(options, result); },
                    [this](const ReplaceAllOutOfMemory&)
                    {
                        _showFindProblem(L"There isn’t enough memory to replace every match.",
                                         L"Undo takes back any replacements already made.", wxICON_WARNING);
                    },
                },
                panel->replaceAll(options));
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
    switch(result.status)
    {
        case SearchStatus::FOUND:
            return;
        case SearchStatus::NOT_FOUND:
            _showFindProblem(wxString::Format(L"Can’t find “%s”.", options.text), wxEmptyString, wxICON_INFORMATION);
            return;
        case SearchStatus::INVALID_PATTERN:
            _showFindProblem(L"That regular expression isn’t valid.", formatPatternError(result.patternError),
                             wxICON_WARNING);
            return;
        case SearchStatus::TOO_COMPLEX:
            _showFindProblem("The regular expression needs too much work to search this document.",
                             "Nested repeats, such as (a+)+, are a common cause.", wxICON_WARNING);
            return;
    }
}

// Shown over the find dialog when it's open, so it doesn't come up behind it.
void EditorFrame::_showFindProblem(const wxString& message, const wxString& details, long icon)
{
    wxWindow* parent = this;
    if(_findDialog != nullptr && _findDialog->IsShown())
    {
        parent = _findDialog;
    }
    wxMessageDialog dialog(parent, message, wxTheApp->GetAppDisplayName(), wxOK | icon);
    dialog.SetExtendedMessage(details);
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

void EditorFrame::_applySettings(const SettingsModel& settings)
{
    _updateStatusBar(settings);
    _updateTabBarHeight();

    // Applying a theme wraps the whole document again, so a tab whose theme is the same keeps its styles.
    const ThemeModel theme = AppSettings::loadTheme(settings);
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

// The active top-level window when it's neither this window nor one of its own, such as its find dialog. Null when
// padish isn't the active app.
wxWindow* EditorFrame::_findWindowInFront() const
{
    wxTopLevelWindow* active = WindowRegistry::findActiveWindow();
    return active != nullptr && WindowRegistry::findOwner(active) != this ? active : nullptr;
}

// The window in front, when it isn't this one or one of its own: another window's dialog, or, with no padish window
// active, the key window, such as the About panel on macOS. False when nothing was closed.
bool EditorFrame::_closeWindowInFront()
{
    wxTopLevelWindow* active = WindowRegistry::findActiveWindow();
    if(active == nullptr)
    {
        AppUtil::closeKeyWindow();
        return true;
    }
    if(WindowRegistry::findOwner(active) != this)
    {
        active->Close();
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

    std::visit(
        Overloaded{
            // No check has run, so there's nothing to say.
            [](const UpdateStatus::Idle&) { },

            [this](const UpdateStatus::Checking&)
            { _updateBar->ShowMessage(L"Checking for updates…", wxICON_INFORMATION); },
            [this](const UpdateStatus::Downloading& downloading)
            {
                _updateBar->ShowMessage(wxString::Format(L"Downloading an update… %d%%", downloading.percent),
                                        wxICON_INFORMATION);
            },
            [this](const UpdateStatus::UpToDate&)
            { _updateBar->ShowMessage("Padish is up to date.", wxICON_INFORMATION); },
            [this](const UpdateStatus::Ready& ready)
            {
                _updateBar->ShowMessage(
                    wxString::Format("Padish %s is ready. Restart to update.", wxString::FromUTF8(ready.version)),
                    wxICON_INFORMATION);
            },
            [this](const UpdateStatus::Failed&)
            { _updateBar->ShowMessage(L"Couldn’t check for updates.", wxICON_WARNING); },
        },
        status);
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
    OSXSetModified(panel->isModified());
}

void EditorFrame::_updateTabLabel(EditorPanel* panel)
{
    const int index = _notebook->GetPageIndex(panel);
    if(index == wxNOT_FOUND)
    {
        return;
    }
    // Changing a label lays out the tab bar again, and on GTK draws the whole window.
    const auto page = static_cast<size_t>(index);
    const wxString label = formatTabName(*panel);
    if(_notebook->GetPageText(page) != label)
    {
        _notebook->SetPageText(page, label);
    }
    if(_notebook->GetPageToolTip(page) != panel->getDocument().path)
    {
        _notebook->SetPageToolTip(page, panel->getDocument().path);
    }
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
    SetStatusText(DocumentLabels::formatEncoding(panel->getDocument().encoding), ENCODING_FIELD);
    SetStatusText(DocumentLabels::formatLineEnding(panel->getDocument().lineEnding), LINE_ENDING_FIELD);
    SetStatusText(DocumentLabels::formatLanguage(panel->getLanguage()), LANGUAGE_FIELD);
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
