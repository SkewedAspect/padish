//----------------------------------------------------------------------------------------------------------------------
// Editor Panel
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <memory>
#include <utility>
#include <wx/brush.h>
#include <wx/dataobj.h>
#include <wx/dcclient.h>
#include <wx/dnd.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/msgdlg.h>
#include <wx/pen.h>
#include <wx/sizer.h>
#include <wx/toplevel.h>

// Clients
#include "clients/editorFrame.h"
#include "clients/editorPanel.h"
#include "clients/syntax.h"

// Managers
#include "managers/settings.h"

// Utils
#include "utils/dialog.h"
#include "utils/font.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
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

// Where a position in the text before a replace is in the text after it. Nothing when the text it was in is gone.
std::optional<int> findNewPosition(const TextChange& change, int position)
{
    const auto offset = static_cast<std::size_t>(position);
    if(offset <= change.start)
    {
        return position;
    }
    if(offset >= change.beforeEnd)
    {
        return static_cast<int>(offset - change.beforeEnd + change.afterEnd);
    }
    return std::nullopt;
}

// Files dropped on the editor open as they would from File > Open. Dropped text goes to Scintilla the way
// wxStyledTextCtrl's own drop target, which this one replaces, passes it on.
class EditorDropTarget : public wxDropTarget
{
public:
    explicit EditorDropTarget(wxStyledTextCtrl* editor) : _editor(editor)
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

            auto* frame = dynamic_cast<EditorFrame*>(wxGetTopLevelParent(_editor));
            if(frame == nullptr)
            {
                return wxDragNone;
            }

            // Opening a file can show an error dialog, which shouldn't run inside the system's handling of the drop.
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
    wxStyledTextCtrl* _editor;
    wxDataObjectComposite* _composite;
    wxFileDataObject* _files;
    wxTextDataObject* _text;
};

int nextTabID = 1;
}

// The event type's initializer, wxNewEventType(), only increments a counter.
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_DOCUMENT_SAVED_AS, wxCommandEvent);

//----------------------------------------------------------------------------------------------------------------------
// Construction
//----------------------------------------------------------------------------------------------------------------------

EditorPanel::EditorPanel(wxWindow* parent, const SettingsModel& settings, ThemeModel theme, std::optional<int> tabID)
    : wxPanel(parent, wxID_ANY),
      _tabID(tabID.value_or(nextTabID)),
      _theme(std::move(theme)),
      _settings(settings)
{
    startTabIDsAbove(_tabID);

    // wxWidgets gives controls a theme border by default, which GTK draws as a dark frame around the text.
    _editor = new wxStyledTextCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE);

    // Takes over from wxStyledTextCtrl's own drop target, which accepts only text. The editor deletes the one it had
    // and owns this one.
    _editor->SetDropTarget(std::make_unique<EditorDropTarget>(_editor).release());

    // wxWidgets copies the text of every change into the event it sends, at four bytes per character, which doubles
    // the memory a large file takes to load. padish follows the save point and the caret instead, and asks only for
    // the last step of each undo and redo, which can bring back other line endings.
    _editor->SetModEventMask(wxSTC_LASTSTEPINUNDOREDO);

    // Scintilla starts with a 16-pixel margin for markers such as bookmarks, which padish doesn't use.
    _editor->SetMarginWidth(1, 0);

    // Scintilla's default scroll width is 2000 pixels, so the horizontal scrollbar shows even on an empty document.
    // Starting at 1 pixel and tracking the widest line drawn shows it only once a line is wider than the window.
    _editor->SetScrollWidth(1);
    _editor->SetScrollWidthTracking(true);

    // Scintilla styles the text in idle time, about 20 ms at a time, so a large file can be scrolled and edited while
    // it's lexed. With wxSTC_IDLESTYLING_AFTERVISIBLE it styles everything below the visible text in one go, which
    // takes two seconds for a 100 MB Python file.
    _editor->SetIdleStyling(wxSTC_IDLESTYLING_ALL);

    // Scintilla has no top padding setting, so the panel provides it, painted in the editor's background colour.
    const int padding = FromDIP(6);
    _editor->SetMarginLeft(padding);

    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(_editor, wxSizerFlags(1).Expand().Border(wxTOP, padding));
    SetSizer(sizer);

    _editor->SetEOLMode(getEOLMode(_document.lineEnding));

    // applySettings() applies the theme only along with a different font.
    _updateLanguage();
    applySettings(settings);

    // The part of the padding above the line number margin is painted in the margin's colour, so the margin runs to
    // the top of the panel.
    Bind(wxEVT_PAINT,
         [this](wxPaintEvent&)
         {
             wxPaintDC dc(this);
             dc.SetPen(*wxTRANSPARENT_PEN);
             dc.SetBrush(wxBrush(_editor->StyleGetBackground(wxSTC_STYLE_LINENUMBER)));
             dc.DrawRectangle(0, 0, _editor->GetMarginWidth(0), _editor->GetPosition().y);
         });

    // The line count changes as the text does, and zoom resizes the digits. The window needs both events too.
    _editor->Bind(wxEVT_STC_UPDATEUI,
                  [this](wxStyledTextEvent& event)
                  {
                      _updateLineNumberWidth();
                      event.Skip();
                  });
    _editor->Bind(wxEVT_STC_ZOOM,
                  [this](wxStyledTextEvent& event)
                  {
                      _updateLineNumberWidth();
                      event.Skip();
                  });

    // Only converting line endings and reloading replace them throughout, so other documents skip reading their whole
    // text after each undo. The window updates the status bar from the same event.
    _editor->Bind(wxEVT_STC_MODIFIED,
                  [this](wxStyledTextEvent& event)
                  {
                      if(_hasReplacedLineEndings)
                      {
                          _detectLineEnding();
                      }
                      event.Skip();
                  });

    // wxWidgets also gives the editor focus when its window opens without becoming active, and no deactivation follows.
    // wxStyledTextCtrl's own handler runs after this one and sets the focus flag, so the check waits until it has.
    _editor->Bind(wxEVT_SET_FOCUS,
                  [this](wxFocusEvent& event)
                  {
                      CallAfter(
                          [this]
                          {
                              auto* window = dynamic_cast<wxTopLevelWindow*>(wxGetTopLevelParent(this));
                              _editor->SetSTCFocus(window != nullptr && window->IsActive());
                          });
                      event.Skip();
                  });
}

void EditorPanel::startTabIDsAbove(int tabID)
{
    nextTabID = std::max(nextTabID, tabID + 1);
}

int EditorPanel::getTabID() const
{
    return _tabID;
}

wxStyledTextCtrl* EditorPanel::getEditor() const
{
    return _editor;
}

const DocumentModel& EditorPanel::getDocument() const
{
    return _document;
}

wxString EditorPanel::getDisplayName() const
{
    if(_document.path.empty())
    {
        return "Untitled";
    }
    return wxFileName(_document.path).GetFullName();
}

bool EditorPanel::isReusable() const
{
    return _document.path.empty() && !_editor->GetModify();
}

bool EditorPanel::hasUnsavedText() const
{
    return _editor->GetModify() || (!_document.path.empty() && !DocumentManager::fileExists(_document.path));
}

//----------------------------------------------------------------------------------------------------------------------
// Opening
//----------------------------------------------------------------------------------------------------------------------

void EditorPanel::showDocument(const DocumentLoadResult& loaded)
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
    _hasReplacedLineEndings = false;
    _updateLanguage();
}

void EditorPanel::reloadDocument(const DocumentLoadResult& loaded)
{
    const int caret = _editor->GetCurrentPos();
    const int caretLine = _editor->LineFromPosition(caret);
    const int caretColumn = _editor->GetColumn(caret);
    const int firstVisibleLine = _editor->DocLineFromVisible(_editor->GetFirstVisibleLine());
    const int firstVisiblePosition = _editor->PositionFromLine(firstVisibleLine);

    _document = loaded.document;
    const TextChange change = _replaceChangedText(loaded.text);
    _editor->SetSavePoint();
    _editor->SetEOLMode(getEOLMode(_document.lineEnding));
    _hasReplacedLineEndings = true;
    _updateLanguage();

    // Scintilla moves a position inside the replaced text, or at its end, to the start of the replacement, which can be
    // far up a file another program rewrote. Elsewhere it gets them right, and the selection stays.
    const std::optional<int> newCaret = findNewPosition(change, caret);
    const int caretTarget = newCaret ? *newCaret : _editor->FindColumn(caretLine, caretColumn);
    if(caretTarget != _editor->GetCurrentPos())
    {
        _editor->GotoPos(caretTarget);
    }
    const std::optional<int> newFirstVisible = findNewPosition(change, firstVisiblePosition);
    const int firstVisibleTarget = newFirstVisible ? _editor->LineFromPosition(*newFirstVisible) : firstVisibleLine;
    if(firstVisibleTarget != _editor->DocLineFromVisible(_editor->GetFirstVisibleLine()))
    {
        _editor->SetFirstVisibleLine(_editor->VisibleFromDocLine(firstVisibleTarget));
    }
}

// Replaces only the part of the text that differs, as one undo step.
TextChange EditorPanel::_replaceChangedText(std::string_view text)
{
    const TextChange change = DocumentManager::findChange(getText(), text);
    if(change.beforeEnd == change.start && change.afterEnd == change.start)
    {
        return change;
    }

    // Scintilla records a target replace as one undo step.
    const std::string_view inserted = text.substr(change.start, change.afterEnd - change.start);
    _editor->SetTargetRange(static_cast<int>(change.start), static_cast<int>(change.beforeEnd));
    _editor->ReplaceTargetRaw(inserted.data(), static_cast<int>(inserted.size()));
    return change;
}

void EditorPanel::convertLineEndings(LineEnding lineEnding)
{
    const int eolMode = getEOLMode(lineEnding);
    _editor->ConvertEOLs(eolMode);
    _editor->SetEOLMode(eolMode);
    _document.lineEnding = lineEnding;
    _hasReplacedLineEndings = true;
}

// A text without line breaks keeps the ending new lines get.
void EditorPanel::_detectLineEnding()
{
    const LineEnding lineEnding = DocumentManager::detectLineEnding(getText());
    if(lineEnding == LineEnding::NONE)
    {
        return;
    }
    _document.lineEnding = lineEnding;
    _editor->SetEOLMode(getEOLMode(lineEnding));
}

void EditorPanel::setStamp(const std::optional<FileStamp>& stamp)
{
    _document.stamp = stamp;
}

bool EditorPanel::confirmReload()
{
    wxMessageDialog dialog(this, wxString::Format(L"“%s” changed on disk.", getDisplayName()), "Padish",
                           wxYES_NO | wxICON_WARNING);
    dialog.SetExtendedMessage(L"Reloading replaces your unsaved changes with the file’s text. Undo brings them back.");
    dialog.SetYesNoLabels("Reload", "Keep My Version");
    return dialog.ShowModal() == wxID_YES;
}

void EditorPanel::showMissingFile()
{
    wxMessageDialog dialog(this, wxString::Format(L"“%s” was deleted or moved.", getDisplayName()), "Padish",
                           wxOK | wxICON_WARNING);
    dialog.SetExtendedMessage(L"Its text is still open. Saving it creates the file again.");
    dialog.ShowModal();
}

std::string_view EditorPanel::getText() const
{
    // GetCharacterPointer() reads Scintilla's buffer in place, where GetTextRaw() would copy it once more first.
    return { _editor->GetCharacterPointer(), static_cast<std::size_t>(_editor->GetLength()) };
}

//----------------------------------------------------------------------------------------------------------------------
// Session
//----------------------------------------------------------------------------------------------------------------------

SessionTabModel EditorPanel::buildSessionTab() const
{
    SessionTabModel tab;
    tab.tabID = _tabID;
    tab.path = _document.path;
    tab.anchor = static_cast<std::size_t>(_editor->GetAnchor());
    tab.caret = static_cast<std::size_t>(_editor->GetCurrentPos());
    tab.firstVisibleLine = static_cast<std::size_t>(_editor->DocLineFromVisible(_editor->GetFirstVisibleLine()));
    tab.zoom = _editor->GetZoom();
    tab.overrides = _overrides;
    tab.language = _chosenLanguage;
    tab.stamp = _document.stamp;
    if(hasUnsavedText())
    {
        tab.unsaved = UnsavedDocumentModel{ _document.encoding, _document.lineEnding };
    }
    return tab;
}

void EditorPanel::restoreTab(const SessionTabModel& tab, const DocumentLoadResult& saved,
                             const std::optional<std::string>& unsavedText, const SettingsModel& settings)
{
    showDocument(saved);
    if(tab.unsaved && unsavedText)
    {
        // The unsaved text goes with the file as the tab last saw it, so a change made since shows up when checked.
        _document.stamp = tab.stamp;
        _document.encoding = tab.unsaved->encoding;
        _document.lineEnding = tab.unsaved->lineEnding;
        _editor->SetEOLMode(getEOLMode(_document.lineEnding));
        _replaceChangedText(*unsavedText);
        _hasReplacedLineEndings = true;
        DocumentManager::detectLanguage(_document, *unsavedText);
    }
    _chosenLanguage = tab.language;
    _updateLanguage();

    // Wrapping and zoom change how many lines fit above the first visible one, so they come first. Selecting scrolls
    // to the caret, so the scroll position comes last. Until Scintilla has wrapped the lines above, each is one line on
    // screen, and it keeps the same line at the top as it wraps them.
    setOverrides(tab.overrides, settings);
    _editor->SetZoom(tab.zoom);
    _editor->SetSelection(static_cast<int>(tab.anchor), static_cast<int>(tab.caret));
    _editor->SetFirstVisibleLine(_editor->VisibleFromDocLine(static_cast<int>(tab.firstVisibleLine)));
}

//----------------------------------------------------------------------------------------------------------------------
// Saving and closing
//----------------------------------------------------------------------------------------------------------------------

bool EditorPanel::save()
{
    if(_document.path.empty())
    {
        return saveAs();
    }

    // Save As asks before replacing a file in its own dialog. A file that's gone is written again without a question.
    const DiskCheckResult checked = DocumentManager::checkDisk(_document);
    if(checked.status == DiskStatus::CHANGED)
    {
        if(!_confirmSaveOverChange())
        {
            return false;
        }
        _document.stamp = checked.stamp;
    }
    return _saveTo(_document.path);
}

bool EditorPanel::saveAs()
{
    wxFileDialog dialog(this, "Save As", wxFileName(_document.path).GetPath(), getDisplayName(),
                        wxFileSelectorDefaultWildcardStr, wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if(dialog.ShowModal() != wxID_OK)
    {
        return false;
    }
    return _saveTo(dialog.GetPath());
}

bool EditorPanel::_saveTo(const wxString& path)
{
    DocumentModel document = _document;
    document.path = path;

    DocumentSaveResult saved = DocumentManager::save(document, std::string(getText()));
    if(saved.unencodable)
    {
        if(!_confirmSaveAsUTF8(*saved.unencodable))
        {
            return false;
        }
        document.encoding = Encoding::UTF8;
        saved = DocumentManager::save(document, std::string(getText()));
    }

    if(saved.systemErrorCode)
    {
        DialogUtil::showError(this, wxString::Format(L"Couldn’t save “%s”.", wxFileName(path).GetFullName()),
                              wxSysErrorMsgStr(*saved.systemErrorCode));
        return false;
    }

    const bool isNewPath = path != _document.path;
    document.stamp = saved.stamp;
    if(isNewPath)
    {
        DocumentManager::detectLanguage(document, getText());
    }
    _document = std::move(document);
    _editor->SetSavePoint();
    _updateLanguage();

    if(isNewPath)
    {
        wxCommandEvent event(EVT_DOCUMENT_SAVED_AS);
        event.SetEventObject(this);
        event.SetString(path);
        ProcessWindowEvent(event);
    }
    return true;
}

// Shows the character in the editor and asks whether to save as UTF-8 instead.
bool EditorPanel::_confirmSaveAsUTF8(const UnencodableCharacter& unencodable)
{
    const int position = static_cast<int>(unencodable.offset);
    _editor->GotoPos(position);

    const wxString message =
        wxString::Format(L"%s has no character for “%s” on line %d.", formatEncoding(),
                         wxString(wxUniChar(unencodable.codePoint)), _editor->LineFromPosition(position) + 1);
    wxMessageDialog dialog(this, message, "Padish", wxYES_NO | wxICON_WARNING);
    dialog.SetExtendedMessage(L"Save the file as UTF-8 instead? Programs that expect " + formatEncoding() +
                              L" may show some characters differently.");
    dialog.SetYesNoLabels("Save as UTF-8", "Cancel");
    return dialog.ShowModal() == wxID_YES;
}

bool EditorPanel::_confirmSaveOverChange()
{
    wxMessageDialog dialog(this, wxString::Format(L"“%s” changed on disk.", getDisplayName()), "Padish",
                           wxYES_NO | wxICON_WARNING);
    dialog.SetExtendedMessage(wxString(L"Another program changed the file since Padish opened or saved it. ") +
                              L"Saving replaces those changes.");
    dialog.SetYesNoLabels("Save Anyway", "Cancel");
    return dialog.ShowModal() == wxID_YES;
}

bool EditorPanel::confirmClose()
{
    if(!hasUnsavedText())
    {
        return true;
    }

    // A file that's gone may have no changes at all, but its text is still all that's left of it.
    const bool isModified = _editor->GetModify();
    const wxString message =
        isModified ? wxString::Format(L"Do you want to save the changes you made to “%s”?", getDisplayName())
                   : wxString::Format(L"“%s” was deleted or moved. Do you want to save it?", getDisplayName());
    wxMessageDialog dialog(this, message, "Padish", wxYES_NO | wxCANCEL | wxICON_WARNING);
    dialog.SetExtendedMessage(isModified ? L"Your changes will be lost if you don’t save them."
                                         : L"Its text will be lost if you don’t save it.");
    dialog.SetYesNoCancelLabels("Save", L"Don’t Save", "Cancel");

    const int answer = dialog.ShowModal();
    if(answer == wxID_YES)
    {
        return save();
    }
    return answer == wxID_NO;
}

//----------------------------------------------------------------------------------------------------------------------
// Finding and replacing
//----------------------------------------------------------------------------------------------------------------------

SearchResult EditorPanel::find(const FindOptions& options, FindDirection direction)
{
    const SearchResult result =
        direction == FindDirection::NEXT
            ? DocumentManager::findNext(getText(), static_cast<std::size_t>(_editor->GetSelectionEnd()), options)
            : DocumentManager::findPrevious(getText(), static_cast<std::size_t>(_editor->GetSelectionStart()), options);
    if(result.status == SearchStatus::FOUND)
    {
        _select(result.match.start, result.match.end);
    }
    return result;
}

SearchResult EditorPanel::replace(const FindOptions& options)
{
    const auto start = static_cast<std::size_t>(_editor->GetSelectionStart());
    const auto end = static_cast<std::size_t>(_editor->GetSelectionEnd());
    const ReplaceResult result = DocumentManager::findReplacement(getText(), start, end, options);
    if(result.status == SearchStatus::INVALID_PATTERN || result.status == SearchStatus::TOO_COMPLEX)
    {
        return { result.status, {}, result.patternError };
    }

    if(result.status == SearchStatus::FOUND)
    {
        const std::string& text = result.replacements.front().text;
        _editor->SetTargetRange(static_cast<int>(start), static_cast<int>(end));
        _editor->ReplaceTargetRaw(text.data(), static_cast<int>(text.size()));
        _editor->SetSelection(_editor->GetTargetStart(), _editor->GetTargetEnd());
    }
    return find(options, FindDirection::NEXT);
}

SearchResult EditorPanel::replaceAll(const FindOptions& options)
{
    const ReplaceResult result = DocumentManager::listReplacements(getText(), options);

    // From the last match back, so the offsets of the ones still to replace stay right.
    _editor->BeginUndoAction();
    for(auto replacement = result.replacements.rbegin(); replacement != result.replacements.rend(); ++replacement)
    {
        _editor->SetTargetRange(static_cast<int>(replacement->start), static_cast<int>(replacement->end));
        _editor->ReplaceTargetRaw(replacement->text.data(), static_cast<int>(replacement->text.size()));
    }
    _editor->EndUndoAction();
    return { result.status, {}, result.patternError };
}

void EditorPanel::_select(std::size_t start, std::size_t end)
{
    const auto selectionStart = static_cast<int>(start);
    const auto selectionEnd = static_cast<int>(end);
    _editor->SetSelection(selectionStart, selectionEnd);

    // wxStyledTextCtrl::SetSelection() sets the selection's start and end one at a time, and Scintilla doesn't scroll
    // for either. The caret, at the match's end, takes priority if the whole match doesn't fit.
    _editor->ScrollRange(selectionStart, selectionEnd);
}

//----------------------------------------------------------------------------------------------------------------------
// Appearance
//----------------------------------------------------------------------------------------------------------------------

wxString EditorPanel::formatEncoding() const
{
    switch(_document.encoding)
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

const EditorOverridesModel& EditorPanel::getOverrides() const
{
    return _overrides;
}

void EditorPanel::setOverrides(const EditorOverridesModel& overrides, const SettingsModel& settings)
{
    _overrides = overrides;
    applySettings(settings);
}

void EditorPanel::applySettings(const SettingsModel& settings)
{
    _settings = settings;
    const wxFont font = FontUtil::buildEditorFont(settings.fontFace, settings.fontSize);
    if(font.GetFaceName() != _editor->StyleGetFaceName(wxSTC_STYLE_DEFAULT) ||
       font.GetPointSize() != _editor->StyleGetSize(wxSTC_STYLE_DEFAULT))
    {
        _editor->StyleSetFont(wxSTC_STYLE_DEFAULT, font);

        // Its StyleClearAll() copies the default style's font to the other styles.
        _applyTheme();
    }

    _applyEditorSettings();
}

void EditorPanel::_applyEditorSettings()
{
    const EditorSettingsModel resolved =
        SettingsManager::resolveEditorSettings(_settings, getLanguage(), _document.modeline, _overrides);
    const int wrapMode = resolved.useWordWrap ? wxSTC_WRAP_WORD : wxSTC_WRAP_NONE;
    if(wrapMode != _editor->GetWrapMode())
    {
        _editor->SetWrapMode(wrapMode);
    }
    _setLineNumberWidth(resolved.showLineNumbers ? _getLineNumberWidth() : 0);

    if(resolved.tabWidth != _editor->GetTabWidth())
    {
        _editor->SetTabWidth(resolved.tabWidth);
    }
    if(resolved.indentWidth != _editor->GetIndent())
    {
        _editor->SetIndent(resolved.indentWidth);
    }
    if(resolved.indentUsingSpaces == _editor->GetUseTabs())
    {
        _editor->SetUseTabs(!resolved.indentUsingSpaces);
    }
}

const ThemeModel& EditorPanel::getTheme() const
{
    return _theme;
}

void EditorPanel::applyTheme(const ThemeModel& theme)
{
    _theme = theme;
    _applyTheme();
}

void EditorPanel::_applyTheme()
{
    SyntaxStyler::applyTheme(_editor, getLanguage(), _theme);

    // The panel paints the padding above the editor.
    SetBackgroundColour(_editor->StyleGetBackground(wxSTC_STYLE_DEFAULT));
    Refresh();

    _updateLineNumberWidth();
}

Language EditorPanel::getLanguage() const
{
    return _chosenLanguage.value_or(_document.language);
}

void EditorPanel::setLanguage(Language language)
{
    _chosenLanguage = language;
    _updateLanguage();
}

// Setting a lexer styles the whole text again, so it only happens when the language changes. The settings follow the
// language and the modeline, which can change without it.
void EditorPanel::_updateLanguage()
{
    const Language language = getLanguage();
    if(language != _styledLanguage)
    {
        _styledLanguage = language;
        SyntaxStyler::setLanguage(_editor, language);
        _applyTheme();
    }
    _applyEditorSettings();
}

// Room for the last line's number, and at least three digits so the margin doesn't grow while a short file is typed.
int EditorPanel::_getLineNumberWidth() const
{
    const int lineCount = std::max(_editor->GetLineCount(), 999);
    return _editor->TextWidth(wxSTC_STYLE_LINENUMBER, wxString::Format("_%d", lineCount));
}

void EditorPanel::_updateLineNumberWidth()
{
    if(_editor->GetMarginWidth(0) > 0)
    {
        _setLineNumberWidth(_getLineNumberWidth());
    }
}

void EditorPanel::_setLineNumberWidth(int width)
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
