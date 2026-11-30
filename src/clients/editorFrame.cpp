//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#include <array>
#include <utility>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/settings.h>
#include <wx/sizer.h>

// Clients
#include "clients/editorFrame.h"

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

wxString formatEncoding(Encoding encoding)
{
    switch(encoding)
    {
        case Encoding::UTF8:
            return "UTF-8";
        case Encoding::UTF8_BOM:
            return "UTF-8 with BOM";
        case Encoding::UTF16LE_BOM:
            return "UTF-16 LE";
        case Encoding::UTF16BE_BOM:
            return "UTF-16 BE";
        case Encoding::WINDOWS_1252:
            break;
    }
    return "Windows-1252";
}

// A file with no line breaks, or with more than one kind, gets LF for new lines.
int getEOLMode(LineEnding lineEnding)
{
    switch(lineEnding)
    {
        case LineEnding::CRLF:
            return wxSTC_EOL_CRLF;
        case LineEnding::CR:
            return wxSTC_EOL_CR;
        case LineEnding::LF:
        case LineEnding::MIXED:
        case LineEnding::NONE:
            break;
    }
    return wxSTC_EOL_LF;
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

void showError(wxWindow* parent, const wxString& message, const wxString& details)
{
    wxMessageDialog dialog(parent, message, "padish", wxOK | wxICON_ERROR);
    dialog.SetExtendedMessage(details);
    dialog.ShowModal();
}
}

//----------------------------------------------------------------------------------------------------------------------
// Construction
//----------------------------------------------------------------------------------------------------------------------

EditorFrame::EditorFrame() : wxFrame(nullptr, wxID_ANY, "padish", wxDefaultPosition, wxSize(800, 600))
{
    _buildEditor();
    _buildMenuBar();
    _buildStatusBar();

    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& event) { _onClose(event); });

    _updateTitle();
    _updatePosition();
    _updateDocumentStatus();
}

void EditorFrame::_buildEditor()
{
    _editor = new wxStyledTextCtrl(this, wxID_ANY);

    wxFont font = wxSystemSettings::GetFont(wxSYS_ANSI_FIXED_FONT);
    font.SetPointSize(12);
    _editor->StyleSetFont(wxSTC_STYLE_DEFAULT, font);
    _editor->StyleClearAll();

    // wxWidgets copies the text of every change into the event it sends, at four bytes per character, which doubles
    // the memory a large file takes to load. padish follows the save point and the caret instead, whose events don't
    // need it.
    _editor->SetModEventMask(0);

    // Scintilla starts with a 16-pixel margin for markers such as bookmarks, which padish doesn't use.
    _editor->SetMarginWidth(1, 0);

    // Scintilla's default scroll width is 2000 pixels, so the horizontal scrollbar shows even on an empty document.
    // Starting at 1 pixel and tracking the widest line drawn shows it only once a line is wider than the window.
    _editor->SetScrollWidth(1);
    _editor->SetScrollWidthTracking(true);

    // Scintilla has no top padding setting, so the frame provides it, painted in the editor's background colour.
    const int padding = FromDIP(6);
    _editor->SetMarginLeft(padding);
    SetBackgroundColour(_editor->StyleGetBackground(wxSTC_STYLE_DEFAULT));

    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(_editor, wxSizerFlags(1).Expand().Border(wxTOP, padding));
    SetSizer(sizer);

    _editor->SetEOLMode(getEOLMode(_document.lineEnding));

    _editor->Bind(wxEVT_STC_SAVEPOINTREACHED, [this](wxStyledTextEvent&) { _updateTitle(); });
    _editor->Bind(wxEVT_STC_SAVEPOINTLEFT, [this](wxStyledTextEvent&) { _updateTitle(); });
    _editor->Bind(wxEVT_STC_UPDATEUI, [this](wxStyledTextEvent&) { _updatePosition(); });
}

void EditorFrame::_buildMenuBar()
{
    auto* fileMenu = new wxMenu();
    fileMenu->Append(wxID_NEW);
    fileMenu->Append(wxID_OPEN);
    fileMenu->AppendSeparator();
    fileMenu->Append(wxID_CLOSE);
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

    // The menu bar owns its menus and the frame owns the menu bar.
    auto* menuBar = new wxMenuBar();
    menuBar->Append(fileMenu, "&File");
    menuBar->Append(editMenu, "&Edit");
    SetMenuBar(menuBar);

    // Top-level windows have no parent to delete them; wxWidgets deletes them itself after they close.
    Bind(wxEVT_MENU, [](wxCommandEvent&) { (new EditorFrame())->Show(); }, wxID_NEW);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _onOpen(); }, wxID_OPEN);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_CLOSE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _save(); }, wxID_SAVE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _saveAs(); }, wxID_SAVEAS);

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->Undo(); }, wxID_UNDO);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->Redo(); }, wxID_REDO);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->Cut(); }, wxID_CUT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->Copy(); }, wxID_COPY);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->Paste(); }, wxID_PASTE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->SelectAll(); }, wxID_SELECTALL);
}

void EditorFrame::_buildStatusBar()
{
    CreateStatusBar(STATUS_FIELD_COUNT);
    const std::array<int, STATUS_FIELD_COUNT> widths = { -1, FromDIP(140), FromDIP(80) };
    SetStatusWidths(STATUS_FIELD_COUNT, widths.data());
}

//----------------------------------------------------------------------------------------------------------------------
// Opening
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::openFile(const wxString& path)
{
    const DocumentLoadResult loaded = DocumentManager::load(path);
    const wxString name = wxFileName(path).GetFullName();
    if(loaded.systemErrorCode)
    {
        showError(this, wxString::Format(L"Couldn’t open “%s”.", name), wxSysErrorMsgStr(*loaded.systemErrorCode));
        return;
    }
    if(loaded.tooLarge)
    {
        showError(this, wxString::Format(L"“%s” is too large to open.", name),
                  "padish can open files with up to 2 GB of text.");
        return;
    }

    EditorFrame* frame = this;
    if(!_isReusable())
    {
        // Top-level windows have no parent to delete them; wxWidgets deletes them itself after they close.
        frame = new EditorFrame();
    }
    frame->_showDocument(loaded);
    frame->Show();
    frame->Raise();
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

void EditorFrame::_showDocument(const DocumentLoadResult& loaded)
{
    _document = loaded.document;

    // Recording the load as an undoable insert would keep a second copy of the file in the undo history.
    _editor->SetUndoCollection(false);
    _editor->ClearAll();
    _editor->AddTextRaw(loaded.text.data(), static_cast<int>(loaded.text.size()));
    _editor->SetUndoCollection(true);
    _editor->EmptyUndoBuffer();
    _editor->SetSavePoint();
    _editor->GotoPos(0);
    _editor->SetEOLMode(getEOLMode(_document.lineEnding));

    _updateTitle();
    _updatePosition();
    _updateDocumentStatus();
}

bool EditorFrame::_isReusable() const
{
    return _document.path.empty() && !_editor->GetModify();
}

std::string EditorFrame::_getText() const
{
    // GetCharacterPointer() reads Scintilla's buffer in place, where GetTextRaw() would copy it once more first.
    return { _editor->GetCharacterPointer(), static_cast<std::size_t>(_editor->GetLength()) };
}

wxString EditorFrame::_getDisplayName() const
{
    if(_document.path.empty())
    {
        return "Untitled";
    }
    return wxFileName(_document.path).GetFullName();
}

//----------------------------------------------------------------------------------------------------------------------
// Saving
//----------------------------------------------------------------------------------------------------------------------

bool EditorFrame::_save()
{
    if(_document.path.empty())
    {
        return _saveAs();
    }
    return _saveTo(_document.path);
}

bool EditorFrame::_saveAs()
{
    wxFileDialog dialog(this, "Save As", wxFileName(_document.path).GetPath(), _getDisplayName(),
                        wxFileSelectorDefaultWildcardStr, wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if(dialog.ShowModal() != wxID_OK)
    {
        return false;
    }
    return _saveTo(dialog.GetPath());
}

bool EditorFrame::_saveTo(const wxString& path)
{
    DocumentModel document = _document;
    document.path = path;

    DocumentSaveResult saved = DocumentManager::save(document, _getText());
    if(saved.unencodable)
    {
        if(!_confirmSaveAsUTF8(*saved.unencodable))
        {
            return false;
        }
        document.encoding = Encoding::UTF8;
        saved = DocumentManager::save(document, _getText());
    }

    if(saved.systemErrorCode)
    {
        showError(this, wxString::Format(L"Couldn’t save “%s”.", wxFileName(path).GetFullName()),
                  wxSysErrorMsgStr(*saved.systemErrorCode));
        return false;
    }

    _document = std::move(document);
    _editor->SetSavePoint();
    _updateTitle();
    _updateDocumentStatus();
    return true;
}

// Shows the character in the editor and asks whether to save as UTF-8 instead.
bool EditorFrame::_confirmSaveAsUTF8(const UnencodableCharacter& unencodable)
{
    const int position = static_cast<int>(unencodable.offset);
    _editor->GotoPos(position);

    const wxString message =
        wxString::Format(L"%s has no character for “%s” on line %d.", formatEncoding(_document.encoding),
                         wxString(wxUniChar(unencodable.codePoint)), _editor->LineFromPosition(position) + 1);
    wxMessageDialog dialog(this, message, "padish", wxYES_NO | wxICON_WARNING);
    dialog.SetExtendedMessage(L"Save the file as UTF-8 instead? Programs that expect " +
                              formatEncoding(_document.encoding) + L" may show some characters differently.");
    dialog.SetYesNoLabels("Save as UTF-8", "Cancel");
    return dialog.ShowModal() == wxID_YES;
}

//----------------------------------------------------------------------------------------------------------------------
// Closing
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::_onClose(wxCloseEvent& event)
{
    if(event.CanVeto() && !_confirmClose())
    {
        event.Veto();
        return;
    }
    Destroy();
}

// Asks about unsaved changes. Returns false when the window should stay open.
bool EditorFrame::_confirmClose()
{
    if(!_editor->GetModify())
    {
        return true;
    }

    // When quitting, each window with changes asks in turn, so it comes to the front to show which document it means.
    Raise();

    wxMessageDialog dialog(this,
                           wxString::Format(L"Do you want to save the changes you made to “%s”?", _getDisplayName()),
                           "padish", wxYES_NO | wxCANCEL | wxICON_WARNING);
    dialog.SetExtendedMessage(L"Your changes will be lost if you don’t save them.");
    dialog.SetYesNoCancelLabels("Save", L"Don’t Save", "Cancel");

    const int answer = dialog.ShowModal();
    if(answer == wxID_YES)
    {
        return _save();
    }
    return answer == wxID_NO;
}

//----------------------------------------------------------------------------------------------------------------------
// Title and status bar
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::_updateTitle()
{
    SetTitle(_getDisplayName());
    SetRepresentedFilename(_document.path);
    OSXSetModified(_editor->GetModify());
}

void EditorFrame::_updatePosition()
{
    const int position = _editor->GetCurrentPos();
    const int line = _editor->LineFromPosition(position) + 1;
    const int column = _editor->GetColumn(position) + 1;
    SetStatusText(wxString::Format("Ln %d, Col %d", line, column), POSITION_FIELD);
}

void EditorFrame::_updateDocumentStatus()
{
    SetStatusText(formatEncoding(_document.encoding), ENCODING_FIELD);
    SetStatusText(formatLineEnding(_document.lineEnding), LINE_ENDING_FIELD);
}

//----------------------------------------------------------------------------------------------------------------------
