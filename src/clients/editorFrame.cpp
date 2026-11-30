//----------------------------------------------------------------------------------------------------------------------
// Editor Frame
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <memory>
#include <utility>
#include <wx/brush.h>
#include <wx/config.h>
#include <wx/dataobj.h>
#include <wx/dcclient.h>
#include <wx/dnd.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/numdlg.h>
#include <wx/pen.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/statusbr.h>
#include <wx/textctrl.h>

// Clients
#include "clients/editorFrame.h"
#include "clients/fontDialog.h"

// Managers
#include "managers/settings.h"

// Utils
#include "utils/colour.h"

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
};

// An empty face name means the system's fixed-width font.
wxFont buildFont(const wxString& faceName, int size)
{
    wxFont font = wxSystemSettings::GetFont(wxSYS_ANSI_FIXED_FONT);
    if(!faceName.empty())
    {
        font.SetFaceName(faceName);
    }
    font.SetPointSize(size);
    return font;
}

// Mixes the given share of the foreground into the background.
wxColour blendColours(const wxColour& foreground, const wxColour& background, double share)
{
    return { wxColour::AlphaBlend(foreground.Red(), background.Red(), share),
             wxColour::AlphaBlend(foreground.Green(), background.Green(), share),
             wxColour::AlphaBlend(foreground.Blue(), background.Blue(), share) };
}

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
    wxMessageDialog dialog(parent, message, "Padish", wxOK | wxICON_ERROR);
    dialog.SetExtendedMessage(details);
    dialog.ShowModal();
}

// Files dropped on the editor open as they would from File > Open. Dropped text goes to Scintilla the way
// wxStyledTextCtrl's own drop target, which this one replaces, passes it on.
class EditorDropTarget : public wxDropTarget
{
public:
    EditorDropTarget(EditorFrame* frame, wxStyledTextCtrl* editor) : _frame(frame), _editor(editor)
    {
        // On macOS a drop is read in the order the formats were added, and a file dragged from Finder can also carry
        // its path as text, so files come first. The composite owns the objects it holds and the drop target owns the
        // composite.
        auto composite = std::make_unique<wxDataObjectComposite>();
        auto files = std::make_unique<wxFileDataObject>();
        auto text = std::make_unique<wxTextDataObject>();
        _composite = composite.get();
        _files = files.get();
        _text = text.get();
        composite->Add(files.release(), true);
        composite->Add(text.release());
        SetDataObject(composite.release());
    }

    wxDragResult OnEnter(wxCoord x, wxCoord y, wxDragResult defaultResult) override
    {
        return _editor->DoDragEnter(x, y, defaultResult);
    }

    wxDragResult OnDragOver(wxCoord x, wxCoord y, wxDragResult defaultResult) override
    {
        return _editor->DoDragOver(x, y, defaultResult);
    }

    void OnLeave() override
    {
        _editor->DoDragLeave();
    }

    wxDragResult OnData(wxCoord x, wxCoord y, wxDragResult defaultResult) override
    {
        if(!GetData())
        {
            return wxDragNone;
        }

        if(_composite->GetReceivedFormat() == wxDF_FILENAME)
        {
            // Clears the drop position Scintilla showed while the files were dragged over the text.
            _editor->DoDragLeave();

            // Opening a file can show an error dialog, which shouldn't run inside the system's handling of the drop.
            EditorFrame* frame = _frame;
            const wxArrayString paths = _files->GetFilenames();
            frame->CallAfter(
                [frame, paths]
                {
                    for(const wxString& path : paths)
                    {
                        frame->openFile(path);
                    }
                });
            return wxDragCopy;
        }

        if(_editor->DoDropText(x, y, _text->GetText()))
        {
            return defaultResult;
        }
        return wxDragNone;
    }

private:
    EditorFrame* _frame;
    wxStyledTextCtrl* _editor;
    wxDataObjectComposite* _composite;
    wxFileDataObject* _files;
    wxTextDataObject* _text;
};
}

//----------------------------------------------------------------------------------------------------------------------
// Construction
//----------------------------------------------------------------------------------------------------------------------

EditorFrame::EditorFrame() : wxFrame(nullptr, wxID_ANY, "Padish", wxDefaultPosition, wxSize(800, 600))
{
    const SettingsModel settings = SettingsManager::load(*wxConfig::Get());
    _buildEditor(settings);
    _buildMenuBar(settings);
    _buildStatusBar(settings);

    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& event) { _onClose(event); });

    // The editor keeps keyboard focus while its window is in the background, so Scintilla would keep blinking the
    // caret, waking padish twice a second. Without focus it stops the timer and hides the caret, as macOS editors do
    // in inactive windows.
    Bind(wxEVT_ACTIVATE,
         [this](wxActivateEvent& event)
         {
             _editor->SetSTCFocus(event.GetActive());
             event.Skip();
         });

    // wxWidgets also gives the editor focus when its window opens without becoming active, and no deactivation follows.
    // wxStyledTextCtrl's own handler runs after this one and sets the focus flag, so the check waits until it has.
    _editor->Bind(wxEVT_SET_FOCUS,
                  [this](wxFocusEvent& event)
                  {
                      CallAfter([this] { _editor->SetSTCFocus(IsActive()); });
                      event.Skip();
                  });

    // wxStyledTextCtrl picks its colours once, when it's created, so a switch between light and dark mode would leave
    // it in the old ones.
    Bind(wxEVT_SYS_COLOUR_CHANGED,
         [this](wxSysColourChangedEvent& event)
         {
             _applyColours();
             event.Skip();
         });

    // The frame's background colour fills the padding above the editor. The part above the line number margin is
    // painted in the margin's colour, so the margin runs to the top of the window.
    Bind(wxEVT_PAINT,
         [this](wxPaintEvent&)
         {
             wxPaintDC dc(this);
             dc.SetPen(*wxTRANSPARENT_PEN);
             dc.SetBrush(wxBrush(_editor->StyleGetBackground(wxSTC_STYLE_LINENUMBER)));
             dc.DrawRectangle(0, 0, _editor->GetMarginWidth(0), _editor->GetPosition().y);
         });

    Bind(wxEVT_FIND, [this](wxFindDialogEvent&) { _find(isSearchForward(_findData)); });
    Bind(wxEVT_FIND_NEXT, [this](wxFindDialogEvent&) { _find(isSearchForward(_findData)); });
    Bind(wxEVT_FIND_REPLACE, [this](wxFindDialogEvent&) { _replace(); });
    Bind(wxEVT_FIND_REPLACE_ALL, [this](wxFindDialogEvent&) { _replaceAll(); });
    Bind(wxEVT_FIND_CLOSE, [this](wxFindDialogEvent&) { _closeFindDialog(); });

    _updateTitle();
    _updatePosition();
    _updateDocumentStatus();
}

void EditorFrame::_buildEditor(const SettingsModel& settings)
{
    _editor = new wxStyledTextCtrl(this, wxID_ANY);

    // Takes over from wxStyledTextCtrl's own drop target, which accepts only text. The editor deletes the one it had
    // and owns this one.
    _editor->SetDropTarget(std::make_unique<EditorDropTarget>(this, _editor).release());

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

    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(_editor, wxSizerFlags(1).Expand().Border(wxTOP, padding));
    SetSizer(sizer);

    _editor->SetEOLMode(getEOLMode(_document.lineEnding));

    _applyFont(buildFont(settings.fontFace, settings.fontSize));
    _editor->SetZoom(settings.zoom);
    _editor->SetWrapMode(settings.useWordWrap ? wxSTC_WRAP_WORD : wxSTC_WRAP_NONE);
    _showLineNumbers(settings.showLineNumbers);

    _editor->Bind(wxEVT_STC_SAVEPOINTREACHED, [this](wxStyledTextEvent&) { _updateTitle(); });
    _editor->Bind(wxEVT_STC_SAVEPOINTLEFT, [this](wxStyledTextEvent&) { _updateTitle(); });
    _editor->Bind(wxEVT_STC_UPDATEUI,
                  [this](wxStyledTextEvent&)
                  {
                      _updatePosition();
                      _updateLineNumberWidth();
                  });

    // Bound after the saved zoom is applied, so opening a window doesn't save it again. Scintilla also zooms on its own
    // shortcuts and on Cmd with the scroll wheel, so this is where zoom gets saved.
    _editor->Bind(wxEVT_STC_ZOOM,
                  [this](wxStyledTextEvent&)
                  {
                      _updateLineNumberWidth();
                      const int zoom = _editor->GetZoom();
                      _changeSettings([zoom](SettingsModel& settings) { settings.zoom = zoom; });
                  });
}

void EditorFrame::_buildMenuBar(const SettingsModel& settings)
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
    formatMenu->Check(WORD_WRAP, settings.useWordWrap);

    auto* viewMenu = new wxMenu();
    viewMenu->Append(wxID_ZOOM_IN, "Zoom &In\tCtrl+=");
    viewMenu->Append(wxID_ZOOM_OUT, "Zoom &Out\tCtrl+-");
    viewMenu->Append(wxID_ZOOM_100, "&Actual Size\tCtrl+0");
    viewMenu->AppendSeparator();
    viewMenu->AppendCheckItem(LINE_NUMBERS, "&Line Numbers");
    viewMenu->Check(LINE_NUMBERS, settings.showLineNumbers);
    viewMenu->AppendCheckItem(STATUS_BAR, "&Status Bar");
    viewMenu->Check(STATUS_BAR, settings.showStatusBar);

    // The menu bar owns its menus and the frame owns the menu bar.
    auto* menuBar = new wxMenuBar();
    menuBar->Append(fileMenu, "&File");
    menuBar->Append(editMenu, "&Edit");
    menuBar->Append(formatMenu, "F&ormat");
    menuBar->Append(viewMenu, "&View");
    SetMenuBar(menuBar);

    // Top-level windows have no parent to delete them; wxWidgets deletes them itself after they close.
    Bind(wxEVT_MENU, [](wxCommandEvent&) { (new EditorFrame())->Show(); }, wxID_NEW);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _onOpen(); }, wxID_OPEN);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_CLOSE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _save(); }, wxID_SAVE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _saveAs(); }, wxID_SAVEAS);

    // Cut, Copy, Paste and Select All go to whichever control has focus, but wxWidgets sends Undo and Redo to the frame
    // even when a text field in the find dialog has focus.
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            if(FindFocus() == _editor)
            {
                _editor->Undo();
            }
        },
        wxID_UNDO);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent&)
        {
            if(FindFocus() == _editor)
            {
                _editor->Redo();
            }
        },
        wxID_REDO);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->Cut(); }, wxID_CUT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->Copy(); }, wxID_COPY);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->Paste(); }, wxID_PASTE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->SelectAll(); }, wxID_SELECTALL);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _openFindDialog(false); }, wxID_FIND);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _findAgain(true); }, FIND_NEXT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _findAgain(false); }, FIND_PREVIOUS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _openFindDialog(true); }, wxID_REPLACE);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _goToLine(); }, GO_TO_LINE);

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _chooseFont(); }, wxID_SELECT_FONT);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent& event)
        {
            const bool useWordWrap = event.IsChecked();
            _editor->SetWrapMode(useWordWrap ? wxSTC_WRAP_WORD : wxSTC_WRAP_NONE);
            _changeSettings([useWordWrap](SettingsModel& settings) { settings.useWordWrap = useWordWrap; });
        },
        WORD_WRAP);

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->ZoomIn(); }, wxID_ZOOM_IN);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->ZoomOut(); }, wxID_ZOOM_OUT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { _editor->SetZoom(0); }, wxID_ZOOM_100);
    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent& event)
        {
            const bool showLineNumbers = event.IsChecked();
            _showLineNumbers(showLineNumbers);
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
}

void EditorFrame::_buildStatusBar(const SettingsModel& settings)
{
    CreateStatusBar(STATUS_FIELD_COUNT);
    const std::array<int, STATUS_FIELD_COUNT> widths = { -1, FromDIP(140), FromDIP(80) };
    SetStatusWidths(STATUS_FIELD_COUNT, widths.data());
    _showStatusBar(settings.showStatusBar);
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
                  "Padish can open files with up to 2 GB of text.");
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
    wxMessageDialog dialog(this, message, "Padish", wxYES_NO | wxICON_WARNING);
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
                           "Padish", wxYES_NO | wxCANCEL | wxICON_WARNING);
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

// Searches from the selection towards the end or the start, then wraps around the document. Selects the match.
bool EditorFrame::_find(bool isForward)
{
    const wxString& text = _findData.GetFindString();
    if(text.empty())
    {
        return false;
    }

    _editor->SetSearchFlags(getSearchFlags(_findData));

    // Scintilla searches backwards when the target's start comes after its end.
    const auto search = [this, &text](int start, int end)
    {
        _editor->SetTargetRange(start, end);
        return _editor->SearchInTarget(text);
    };

    const int length = _editor->GetLength();
    int found = isForward ? search(_editor->GetSelectionEnd(), length) : search(_editor->GetSelectionStart(), 0);
    if(found < 0)
    {
        found = isForward ? search(0, length) : search(length, 0);
    }
    if(found < 0)
    {
        _showNotFound();
        return false;
    }

    const int matchStart = _editor->GetTargetStart();
    const int matchEnd = _editor->GetTargetEnd();
    _editor->SetSelection(matchStart, matchEnd);

    // wxStyledTextCtrl::SetSelection() sets the selection's start and end one at a time, and Scintilla doesn't scroll
    // for either. The caret, at the match's end, takes priority if the whole match doesn't fit.
    _editor->ScrollRange(matchStart, matchEnd);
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

    _editor->SetSearchFlags(getSearchFlags(_findData));
    const int start = _editor->GetSelectionStart();
    const int end = _editor->GetSelectionEnd();
    _editor->SetTargetRange(start, end);
    if(start != end && _editor->SearchInTarget(text) == start && _editor->GetTargetEnd() == end)
    {
        _editor->ReplaceTarget(_findData.GetReplaceString());
        _editor->SetSelection(_editor->GetTargetStart(), _editor->GetTargetEnd());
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

    _editor->SetSearchFlags(getSearchFlags(_findData));
    bool hasReplaced = false;

    // One undo action, so a single Undo puts back every replacement.
    _editor->BeginUndoAction();
    _editor->SetTargetRange(0, _editor->GetLength());
    while(_editor->SearchInTarget(text) >= 0)
    {
        _editor->ReplaceTarget(_findData.GetReplaceString());
        _editor->SetTargetRange(_editor->GetTargetEnd(), _editor->GetLength());
        hasReplaced = true;
    }
    _editor->EndUndoAction();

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
    const int lineCount = _editor->GetLineCount();
    const long line = wxGetNumberFromUser(wxString::Format("The document has %d lines.", lineCount),
                                          "Line:", "Go To Line", _editor->GetCurrentLine() + 1, 1, lineCount, this);

    // wxGetNumberFromUser() returns -1 when the dialog is cancelled.
    if(line > 0)
    {
        _editor->GotoLine(static_cast<int>(line) - 1);
    }
}

//----------------------------------------------------------------------------------------------------------------------
// Appearance and settings
//----------------------------------------------------------------------------------------------------------------------

void EditorFrame::_applyFont(const wxFont& font)
{
    _editor->StyleSetFont(wxSTC_STYLE_DEFAULT, font);
    _applyColours();
}

void EditorFrame::_applyColours()
{
    // The colours wxStyledTextCtrl picks when it's created, for the current light or dark mode.
    const wxVisualAttributes system = wxTextCtrl::GetClassDefaultAttributes();
    const wxColour background = ColourUtil::toOpaqueRGB(system.colBg);
    const wxColour text = ColourUtil::toOpaqueRGB(system.colFg, background);
    _editor->StyleSetForeground(wxSTC_STYLE_DEFAULT, text);
    _editor->StyleSetBackground(wxSTC_STYLE_DEFAULT, background);

    // Copies the default style, font included, to every other style.
    _editor->StyleClearAll();

    // macOS has no system colour for a margin beside text: its window background matches the text background. So the
    // margin is the background with a little of the text colour mixed in. The numbers are the text colour at half
    // strength, as macOS draws secondary text; wxWidgets has no system colour for that.
    const wxColour gutter = blendColours(text, background, 0.06);
    _editor->StyleSetBackground(wxSTC_STYLE_LINENUMBER, gutter);
    _editor->StyleSetForeground(wxSTC_STYLE_LINENUMBER, blendColours(text, gutter, 0.5));

    _editor->SetCaretForeground(text);

    // Selected text keeps its colour, as in macOS's own text views. With a selection text colour, Scintilla also draws
    // the text on each side of a selection edge separately, which moves the letters there slightly.
    _editor->SetSelForeground(false, text);
    _editor->SetSelBackground(true,
                              ColourUtil::toOpaqueRGB(wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT), background));

    // The frame paints the padding above the editor.
    SetBackgroundColour(background);
    Refresh();

    _updateLineNumberWidth();
}

void EditorFrame::_chooseFont()
{
    FontDialog dialog(this, _editor->StyleGetFaceName(wxSTC_STYLE_DEFAULT), _editor->StyleGetSize(wxSTC_STYLE_DEFAULT));
    if(dialog.ShowModal() != wxID_OK)
    {
        return;
    }

    const wxString faceName = dialog.getFaceName();
    const int size = dialog.getSize();
    _applyFont(buildFont(faceName, size));
    _changeSettings(
        [&faceName, size](SettingsModel& settings)
        {
            settings.fontFace = faceName;
            settings.fontSize = size;
        });
}

void EditorFrame::_showLineNumbers(bool showLineNumbers)
{
    _setLineNumberWidth(showLineNumbers ? _getLineNumberWidth() : 0);
}

void EditorFrame::_showStatusBar(bool showStatusBar)
{
    GetStatusBar()->Show(showStatusBar);
    SendSizeEvent();
}

// Settings changed in one window become the defaults for windows opened later. Each change reloads the saved settings
// and changes only its own value, so two windows don't overwrite each other's choices.
void EditorFrame::_changeSettings(const std::function<void(SettingsModel&)>& change)
{
    wxConfigBase& config = *wxConfig::Get();
    SettingsModel settings = SettingsManager::load(config);
    change(settings);
    if(!SettingsManager::save(config, settings))
    {
        showError(this, L"Couldn’t save your settings.", "Padish will start with its earlier settings next time.");
    }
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

// Room for the last line's number, and at least three digits so the margin doesn't grow while a short file is typed.
int EditorFrame::_getLineNumberWidth() const
{
    const int lineCount = std::max(_editor->GetLineCount(), 999);
    return _editor->TextWidth(wxSTC_STYLE_LINENUMBER, wxString::Format("_%d", lineCount));
}

// The line count changes as the text does, and zoom or a font change resizes the digits.
void EditorFrame::_updateLineNumberWidth()
{
    if(_editor->GetMarginWidth(0) > 0)
    {
        _setLineNumberWidth(_getLineNumberWidth());
    }
}

void EditorFrame::_setLineNumberWidth(int width)
{
    if(width == _editor->GetMarginWidth(0))
    {
        return;
    }
    _editor->SetMarginWidth(0, width);

    // The padding above the editor carries on the margin's colour.
    RefreshRect(wxRect(0, 0, GetClientSize().GetWidth(), _editor->GetPosition().y));
}

//----------------------------------------------------------------------------------------------------------------------
