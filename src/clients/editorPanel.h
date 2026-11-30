//----------------------------------------------------------------------------------------------------------------------
// Editor Panel
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <string>
#include <wx/panel.h>
#include <wx/stc/stc.h>

// Managers
#include "managers/document.h"

// Models
#include "models/document.h"
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

// One document in a tab: the text, its file, and saving it. The editor's events propagate up to the window, which
// keeps the title, tab labels and status bar up to date from them.
class EditorPanel : public wxPanel
{
public:
    EditorPanel(wxWindow* parent, const SettingsModel& settings);

    wxStyledTextCtrl* getEditor() const;
    const DocumentModel& getDocument() const;
    wxString getDisplayName() const;
    bool isReusable() const;

    void showDocument(const DocumentLoadResult& loaded);
    bool save();
    bool saveAs();

    // Asks about unsaved changes. Returns false when the document should stay open.
    bool confirmClose();

    wxString formatEncoding() const;
    void setFont(const wxString& faceName, int size);
    void applyColours();
    void showLineNumbers(bool showLineNumbers);

private:
    wxStyledTextCtrl* _editor = nullptr;
    DocumentModel _document;

    std::string _getText() const;
    bool _saveTo(const wxString& path);
    bool _confirmSaveAsUTF8(const UnencodableCharacter& unencodable);

    int _getLineNumberWidth() const;
    void _updateLineNumberWidth();
    void _setLineNumberWidth(int width);
};

//----------------------------------------------------------------------------------------------------------------------
