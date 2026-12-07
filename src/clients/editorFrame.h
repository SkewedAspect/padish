//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>
#include <wx/aui/auibook.h>
#include <wx/cmndata.h>
#include <wx/frame.h>
#include <wx/infobar.h>
#include <wx/weakref.h>

// Clients
#include "clients/editorPanel.h"
#include "clients/findDialog.h"
#include "clients/tabGhostFrame.h"

// Models
#include "models/editorSettings.h"
#include "models/find.h"
#include "models/session.h"
#include "models/settings.h"
#include "models/update.h"

//----------------------------------------------------------------------------------------------------------------------

// Sent up to the app when what the session holds changes: EVT_SAVE_SESSION_SOON has it saved within a few seconds, and
// EVT_SAVE_SESSION at once.
wxDECLARE_EVENT(EVT_SAVE_SESSION, wxCommandEvent);
wxDECLARE_EVENT(EVT_SAVE_SESSION_SOON, wxCommandEvent);

// Sent up to the app by Check for Updates and by the update notice's Restart button.
wxDECLARE_EVENT(EVT_CHECK_FOR_UPDATES, wxCommandEvent);
wxDECLARE_EVENT(EVT_RESTART_TO_UPDATE, wxCommandEvent);

// A window holding one or more documents in tabs. It always has at least one tab: closing the last one closes it. Its
// menus are built in editorFrameMenus.cpp.
class EditorFrame : public wxFrame
{
public:
    // A window holding the given tab, dragged out of another window, or one new tab when there's none.
    explicit EditorFrame(EditorPanel* movedPanel = nullptr);

    // A window from the session, with its size, position and status bar but no tabs yet. restoreTab() adds them, and
    // showRestoredTab() finishes it.
    explicit EditorFrame(const SessionWindowModel& window);

    // False when there wasn't the memory for the tab, which is left out.
    bool restoreTab(const SessionTabModel& tab, const DocumentLoad::Loaded& saved,
                    const std::optional<std::string>& unsavedText);
    void showRestoredTab(int tabID);

    SessionWindowModel buildSessionWindow() const;
    std::vector<EditorPanel*> listPanels() const;

    // Opens the file in the current tab when it holds an untitled, unedited document, and in a new tab otherwise.
    // Returns false when it couldn't, after saying why.
    bool openFile(const wxString& path);

    // Shows the tab holding the file and brings the window to the front. Null when no tab here holds it.
    EditorPanel* showFile(const wxString& path);

    // Prints the current tab after the printer's dialog, on the page set up, which keeps the printer and paper chosen.
    void print(wxPageSetupDialogData& pageSetup);

    // Shows the current tab's pages on the page set up, in a window of their own, whose Print button prints as print()
    // does.
    void showPrintPreview(wxPageSetupDialogData& pageSetup);

    // Shows where an update stands, in a bar above the tabs.
    void showUpdateStatus(const UpdateStatusModel& status);

    // Changes what the bar says while it's showing, and leaves it hidden otherwise.
    void refreshUpdateStatus(const UpdateStatusModel& status);

private:
    // Shows the rest of a tab command's menu item, such as its check mark, and says whether the command applies to the
    // active tab.
    using TabCommandUpdate = std::function<bool(wxUpdateUIEvent& event, const EditorPanel& panel)>;

    wxAuiNotebook* _notebook = nullptr;
    wxMenu* _recentFilesMenu = nullptr;
    FindDialog* _findDialog = nullptr;

    // Weak, since closing the tab during the drag deletes it. A drag wxAuiNotebook cancels or refuses sends no event,
    // so this can outlast its drag until the next one starts.
    wxWeakRef<EditorPanel> _draggedPanel;
    TabGhostFrame* _tabGhost = nullptr;

    // Only in copies that can update.
    wxInfoBar* _updateBar = nullptr;

    // What this window sets for itself from the View menu. Empty means it follows the settings.
    std::optional<bool> _showStatusBar;

    void _buildWindow();
    void _buildNotebook();
    void _buildUpdateBar();
    void _buildStatusBar(const SettingsModel& settings);

    void _buildMenuBar();
    wxMenu* _buildFileMenu();
    wxMenu* _buildEditMenu();
    wxMenu* _buildFormatMenu();
    wxMenu* _buildViewMenu();
    wxMenu* _buildLanguageMenu();
    wxMenu* _buildHelpMenu();
    void _bindTabCommand(int command, const std::function<void(EditorPanel&)>& run,
                         const TabCommandUpdate& update = {});
    void _bindTabCommandUpdate(int command, const TabCommandUpdate& update = {});
    void _bindOverrideToggle(int command, bool EditorSettingsModel::* setting,
                             std::optional<bool> EditorOverridesModel::* override);
    void _openRecentFile(const wxString& path);
    void _updateRecentFilesMenu();

    EditorPanel* _addPanel();
    EditorPanel* _getActivePanel() const;
    EditorPanel* _findUnsavedPanel() const;
    void _showPanel(EditorPanel* panel);
    void _onTabsChanged();
    void _onDocumentChanged(const wxCommandEvent& event);

    void _closePanel(EditorPanel* panel);
    void _discardPanel(EditorPanel* panel);
    bool _restoreDamagedPanel(EditorPanel* panel, const SessionTabModel& tab,
                              const std::optional<std::string>& unsavedText);
    bool _confirmClosePanels();

    void _onTabDragStarted(int page);
    void _onTabDragDone();
    void _closeTabGhost();
    void _moveToNewWindow(EditorPanel* panel);
    void _addMovedPanel(EditorPanel* panel);
    void _onPanelMovedIn(EditorPanel* panel);
    void _onPanelMovedOut();

    void _openFindDialog(bool showReplace);
    void _onFindAction(FindAction action);
    void _findAgain(FindDirection direction);
    void _showSearchProblem(const FindOptions& options, const SearchResult& result);
    void _showFindProblem(const wxString& message, const wxString& details, long icon);
    void _goToLine();

    void _applySettings(const SettingsModel& settings);
    void _updateStatusBar(const SettingsModel& settings);
    void _updateTabBarHeight();
    wxWindow* _findWindowInFront() const;
    bool _closeWindowInFront();

    void _updateTitle();
    void _updateTabLabel(EditorPanel* panel);
    void _updatePosition();
    void _updateDocumentStatus();
    void _onActivePanelChanged();
    void _sendAppEvent(wxEventType type);

    void _showLoadProblem(const wxString& path, const DocumentLoadResult& result);
    void _reloadFromDisk(EditorPanel* panel, std::optional<Encoding> encoding = std::nullopt);
    void _checkDiskSoon();
    void _checkDisk(EditorPanel* panel);
    void _onOpen();
    void _onClose(wxCloseEvent& event);
};

//----------------------------------------------------------------------------------------------------------------------
