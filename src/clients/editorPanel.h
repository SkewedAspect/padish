//----------------------------------------------------------------------------------------------------------------------
// Editor Panel
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <string_view>
#include <wx/event.h>
#include <wx/panel.h>
#include <wx/stc/stc.h>

// Managers
#include "managers/document.h"

// Models
#include "models/document.h"
#include "models/editorSettings.h"
#include "models/find.h"
#include "models/settings.h"

//----------------------------------------------------------------------------------------------------------------------

// Sent up to the window after a document is saved under a new path, which is the event's string.
wxDECLARE_EVENT(EVT_DOCUMENT_SAVED_AS, wxCommandEvent);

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

    // Replaces the text with the file's as one undo step and marks it saved. Only the part that differs is replaced:
    // Scintilla's undo history keeps both the removed and the inserted text, and the caret and view stay where they
    // are when the change is elsewhere.
    void reloadDocument(const DocumentLoadResult& loaded);

    bool save();
    bool saveAs();

    // Asks about unsaved changes. Returns false when the document should stay open.
    bool confirmClose();

    // Searches from the selection and selects the match.
    SearchResult find(const FindOptions& options, FindDirection direction);

    // Replaces the selection when it is a match, then finds the next match.
    SearchResult replace(const FindOptions& options);

    // Replaces every match as one undo action. The result has no match.
    SearchResult replaceAll(const FindOptions& options);

    wxString formatEncoding() const;

    // What this tab sets for itself from the menus, over the defaults in the settings.
    const EditorOverridesModel& getOverrides() const;
    void setOverrides(const EditorOverridesModel& overrides, const SettingsModel& settings);

    // The one place a tab's settings reach Scintilla. It changes only what differs: each of Scintilla's style setters
    // wraps the whole document again.
    void applySettings(const SettingsModel& settings);
    void applyColours();

private:
    wxStyledTextCtrl* _editor = nullptr;
    DocumentModel _document;
    EditorOverridesModel _overrides;

    // Scintilla's own buffer, valid until the text changes.
    std::string_view _getText() const;
    bool _saveTo(const wxString& path);
    void _select(std::size_t start, std::size_t end);
    bool _confirmSaveAsUTF8(const UnencodableCharacter& unencodable);

    int _getLineNumberWidth() const;
    void _updateLineNumberWidth();
    void _setLineNumberWidth(int width);
};

//----------------------------------------------------------------------------------------------------------------------
