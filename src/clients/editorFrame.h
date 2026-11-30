//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <functional>
#include <string>
#include <wx/fdrepdlg.h>
#include <wx/frame.h>
#include <wx/stc/stc.h>

// Managers
#include "managers/document.h"

// Models
#include "models/document.h"
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

class EditorFrame : public wxFrame
{
public:
    EditorFrame();

    // Opens the file here when this window holds an untitled, unedited document, and in a new window otherwise.
    void openFile(const wxString& path);

private:
    wxStyledTextCtrl* _editor = nullptr;
    wxFindReplaceDialog* _findDialog = nullptr;
    wxFindReplaceData _findData{ wxFR_DOWN };
    DocumentModel _document;

    void _buildEditor(const SettingsModel& settings);
    void _buildMenuBar(const SettingsModel& settings);
    void _buildStatusBar(const SettingsModel& settings);

    void _showDocument(const DocumentLoadResult& loaded);
    bool _isReusable() const;
    std::string _getText() const;
    wxString _getDisplayName() const;

    bool _save();
    bool _saveAs();
    bool _saveTo(const wxString& path);
    bool _confirmSaveAsUTF8(const UnencodableCharacter& unencodable);
    bool _confirmClose();

    void _openFindDialog(bool includeReplace);
    void _closeFindDialog();
    void _findAgain(bool isForward);
    bool _find(bool isForward);
    void _replace();
    void _replaceAll();
    void _showNotFound();
    void _goToLine();

    void _applyFont(const wxFont& font);
    void _applyColours();
    void _chooseFont();
    void _showLineNumbers(bool showLineNumbers);
    void _showStatusBar(bool showStatusBar);
    void _changeSettings(const std::function<void(SettingsModel&)>& change);

    void _updateTitle();
    void _updatePosition();
    void _updateDocumentStatus();
    int _getLineNumberWidth() const;
    void _updateLineNumberWidth();
    void _setLineNumberWidth(int width);

    void _onOpen();
    void _onClose(wxCloseEvent& event);
};

//----------------------------------------------------------------------------------------------------------------------
