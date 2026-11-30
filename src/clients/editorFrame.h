//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <functional>
#include <vector>
#include <wx/aui/auibook.h>
#include <wx/fdrepdlg.h>
#include <wx/frame.h>

// Clients
#include "clients/editorPanel.h"
#include "clients/tabGhostFrame.h"

// Models
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

// A window holding one or more documents in tabs. It always has at least one tab: closing the last one closes it.
class EditorFrame : public wxFrame
{
public:
    // A window holding the given tab, dragged out of another window, or one new tab when there's none.
    explicit EditorFrame(EditorPanel* movedPanel = nullptr);

    // Opens the file in the current tab when it holds an untitled, unedited document, and in a new tab otherwise.
    void openFile(const wxString& path);

private:
    wxAuiNotebook* _notebook = nullptr;
    wxFindReplaceDialog* _findDialog = nullptr;
    wxFindReplaceData _findData{ wxFR_DOWN };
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

    void _openFindDialog(bool includeReplace);
    void _closeFindDialog();
    void _findAgain(bool isForward);
    bool _find(bool isForward);
    void _replace();
    void _replaceAll();
    void _showNotFound();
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

    void _onOpen();
    void _onClose(wxCloseEvent& event);
};

//----------------------------------------------------------------------------------------------------------------------
