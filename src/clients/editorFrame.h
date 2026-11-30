//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <functional>
#include <vector>
#include <wx/aui/auibook.h>
#include <wx/frame.h>

// Clients
#include "clients/editorPanel.h"
#include "clients/findDialog.h"
#include "clients/tabGhostFrame.h"

// Models
#include "models/find.h"
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

// A window holding one or more documents in tabs. It always has at least one tab: closing the last one closes it.
class EditorFrame : public wxFrame
{
public:
    // A window holding the given tab, dragged out of another window, or one new tab when there's none.
    explicit EditorFrame(EditorPanel* movedPanel = nullptr);

    // Opens the file in the current tab when it holds an untitled, unedited document, and in a new tab otherwise.
    // Returns false when it couldn't, after saying why.
    bool openFile(const wxString& path);

private:
    wxAuiNotebook* _notebook = nullptr;
    wxMenu* _recentFilesMenu = nullptr;
    FindDialog* _findDialog = nullptr;
    bool _showTabBarWithOneTab = true;
    EditorPanel* _draggedPanel = nullptr;
    TabGhostFrame* _tabGhost = nullptr;

    void _buildNotebook();
    void _buildMenuBar(const SettingsModel& saved);
    void _buildStatusBar(const SettingsModel& settings);

    EditorPanel* _addPanel();
    EditorPanel* _getActivePanel() const;
    EditorPanel* _findPanel(const wxObject* editor) const;
    EditorPanel* _findModifiedPanel() const;
    std::vector<EditorPanel*> _listPanels() const;
    void _showPanel(EditorPanel* panel);

    void _closePanel(EditorPanel* panel);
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
    void _goToLine();

    void _chooseFont();
    void _showStatusBar(bool showStatusBar);
    void _changeSettings(const std::function<void(SettingsModel&)>& change);
    void _updateTabBarHeight();

    void _updateTitle();
    void _updateTabLabel(EditorPanel* panel);
    void _updatePosition();
    void _updateDocumentStatus();
    void _onActivePanelChanged();

    static EditorPanel* _showOpenDocument(const wxString& path);
    void _onOpen();
    void _onClose(wxCloseEvent& event);

    void _openRecentFile(const wxString& path);
    void _updateRecentFilesMenu();
    static void _addRecentFile(const wxString& path);
    static void _updateAllRecentFilesMenus();
};

//----------------------------------------------------------------------------------------------------------------------
