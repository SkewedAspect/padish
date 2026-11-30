//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <string>
#include <wx/frame.h>
#include <wx/stc/stc.h>

// Managers
#include "managers/document.h"

// Models
#include "models/document.h"

//----------------------------------------------------------------------------------------------------------------------

class EditorFrame : public wxFrame
{
public:
    EditorFrame();

    // Opens the file here when this window holds an untitled, unedited document, and in a new window otherwise.
    void openFile(const wxString& path);

private:
    wxStyledTextCtrl* _editor = nullptr;
    DocumentModel _document;

    void _buildEditor();
    void _buildMenuBar();
    void _buildStatusBar();

    void _showDocument(const DocumentLoadResult& loaded);
    bool _isReusable() const;
    std::string _getText() const;
    wxString _getDisplayName() const;

    bool _save();
    bool _saveAs();
    bool _saveTo(const wxString& path);
    bool _confirmSaveAsUTF8(const UnencodableCharacter& unencodable);
    bool _confirmClose();

    void _updateTitle();
    void _updatePosition();
    void _updateDocumentStatus();

    void _onOpen();
    void _onClose(wxCloseEvent& event);
};

//----------------------------------------------------------------------------------------------------------------------
