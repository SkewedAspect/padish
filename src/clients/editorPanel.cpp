//----------------------------------------------------------------------------------------------------------------------
// Editor Panel
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <memory>
#include <new>
#include <utility>
#include <variant>
#include <wx/app.h>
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
#include "clients/documentLabels.h"
#include "clients/editorPanel.h"

// Managers
#include "managers/settings.h"

// Utils
#include "utils/dialog.h"
#include "utils/overloaded.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// Scintilla's mode for the ending new lines get.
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

// padish's only undo actions of its own are changes of encoding. Each one's token holds the encodings before and after,
// one in each byte.
struct EncodingChange
{
    Encoding before;
    Encoding after;
};

constexpr unsigned int ENCODING_TOKEN_SHIFT = 8;
constexpr unsigned int ENCODING_TOKEN_MASK = 0xFF;

int buildEncodingToken(EncodingChange change)
{
    return static_cast<int>((static_cast<unsigned int>(change.before) << ENCODING_TOKEN_SHIFT) |
                            static_cast<unsigned int>(change.after));
}

EncodingChange readEncodingToken(int token)
{
    const auto bits = static_cast<unsigned int>(token);
    return { static_cast<Encoding>(bits >> ENCODING_TOKEN_SHIFT), static_cast<Encoding>(bits & ENCODING_TOKEN_MASK) };
}

wxString describeUnencodable(const wxString& encodingName, const UnencodableCharacter& unencodable, int line)
{
    return wxString::Format(L"%s has no character for “%s” on line %d.", encodingName,
                            wxString(wxUniChar(unencodable.codePoint)), line + 1);
}

// Files dropped on the editor open as they would from File > Open. Dropped text goes to Scintilla the way
// wxStyledTextCtrl's own drop target, which this one replaces, passes it on.
class EditorDropTarget : public wxDropTarget
{
public:
    explicit EditorDropTarget(wxStyledTextCtrl* editor) : _editor(editor)
    {
        // On macOS a drop is read in the order the formats were added, and a file dragged from Finder can also carry
        // its path as text, so files come first.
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

            // The window opens them once the drop is done: opening a file can show an error dialog, which shouldn't run
            // inside the system's handling of the drop. The window's queue owns the event, and the event the array of
            // paths, which it deletes with delete[].
            const wxArrayString paths = _files->GetFilenames();
            // NOLINTNEXTLINE(modernize-avoid-c-arrays)
            auto files = std::make_unique<wxString[]>(paths.size());
            std::copy(paths.begin(), paths.end(), files.get());
            wxGetTopLevelParent(_editor)->GetEventHandler()->QueueEvent(
                std::make_unique<wxDropFilesEvent>(wxEVT_DROP_FILES, static_cast<int>(paths.size()), files.release())
                    .release());
            return wxDragCopy;
        }

        // The only text Scintilla takes as a wxString, since a drop brings one: DoDropText() moves a selection dragged
        // within the tab, where inserting the bytes would copy it, and gives the text the document's line endings.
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

// The event types' initializer, wxNewEventType(), only increments a counter.
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_DOCUMENT_SAVED_AS, wxCommandEvent);
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
wxDEFINE_EVENT(EVT_DOCUMENT_CHANGED, wxCommandEvent);

//----------------------------------------------------------------------------------------------------------------------
// Construction
//----------------------------------------------------------------------------------------------------------------------

EditorPanel::EditorPanel(wxWindow* parent, const SettingsModel& settings, ThemeModel theme, std::optional<int> tabID)
    : EditorView(parent, std::move(theme)),
      _tabID(tabID.value_or(nextTabID)),
      _settings(settings)
{
    startTabIDsAbove(_tabID);

    // Takes over from wxStyledTextCtrl's own drop target, which accepts only text.
    getEditor()->SetDropTarget(std::make_unique<EditorDropTarget>(getEditor()).release());

    // wxWidgets copies the text of every change into the event it sends, at four bytes per character, which doubles
    // the memory a large file takes to load. padish follows the save point and the caret instead, and asks only for
    // the last step of each undo and redo, which can bring back other line endings, and for its own undo actions.
    getEditor()->SetModEventMask(wxSTC_LASTSTEPINUNDOREDO | wxSTC_MOD_CONTAINER);

    _updateEOLMode();

    // applySettings() applies the theme only along with a different font.
    _updateLanguage();
    applySettings(settings);

    // Saving, or changing a saved document, decides whether the session needs the tab's text.
    const auto onSavePoint = [this](wxStyledTextEvent& event)
    {
        _sendDocumentChanged(SessionWrite::NOW);
        event.Skip();
    };
    getEditor()->Bind(wxEVT_STC_SAVEPOINTREACHED, onSavePoint);
    getEditor()->Bind(wxEVT_STC_SAVEPOINTLEFT, onSavePoint);

    // Only converting line endings and reloading replace them throughout, so other documents skip reading their whole
    // text after each undo. The status bar shows the encoding and line endings an undo can bring back.
    getEditor()->Bind(wxEVT_STC_MODIFIED,
                      [this](wxStyledTextEvent& event)
                      {
                          const auto type = static_cast<unsigned int>(event.GetModificationType());
                          if((type & wxSTC_MOD_CONTAINER) != 0)
                          {
                              const EncodingChange change = readEncodingToken(event.GetToken());
                              const bool isUndo = (type & wxSTC_PERFORMED_UNDO) != 0;
                              _document.encoding = isUndo ? change.before : change.after;
                          }
                          else if(_hasReplacedLineEndings)
                          {
                              _detectLineEnding();
                          }
                          _sendDocumentChanged(SessionWrite::SOON);
                          event.Skip();
                      });

    // Typing or undoing a shebang or modeline changes what the tab detects. Scintilla also reports restyling as a
    // change of content.
    getEditor()->Bind(wxEVT_STC_UPDATEUI,
                      [this](wxStyledTextEvent& event)
                      {
                          if((static_cast<unsigned int>(event.GetUpdated()) & wxSTC_UPDATE_CONTENT) != 0)
                          {
                              ++_textRevision;
                              _detectAgainIfChanged();
                          }
                          event.Skip();
                      });

    // wxWidgets also gives the editor focus when its window opens without becoming active, and no deactivation follows.
    // wxStyledTextCtrl's own handler runs after this one and sets the focus flag, so the check waits until it has.
    getEditor()->Bind(wxEVT_SET_FOCUS,
                      [this](wxFocusEvent& event)
                      {
                          CallAfter(
                              [this]
                              {
                                  auto* window = dynamic_cast<wxTopLevelWindow*>(wxGetTopLevelParent(this));
                                  getEditor()->SetSTCFocus(window != nullptr && window->IsActive());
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

const DocumentModel& EditorPanel::getDocument() const
{
    return _document;
}

wxString EditorPanel::getDisplayName() const
{
    return DocumentLabels::formatFileName(_document.path);
}

bool EditorPanel::isReusable() const
{
    return _document.path.empty() && !isModified();
}

bool EditorPanel::hasUnsavedText() const
{
    return isModified() || (!_document.path.empty() && !DocumentManager::fileExists(_document.path));
}

bool EditorPanel::isModified() const
{
    return getEditor()->GetModify();
}

//----------------------------------------------------------------------------------------------------------------------
// Opening
//----------------------------------------------------------------------------------------------------------------------

void EditorPanel::showDocument(const DocumentLoad::Loaded& loaded)
{
    _document = loaded.document;

    // Recording the load as an undoable insert would keep a second copy of the file in the undo history.
    getEditor()->SetUndoCollection(false);
    getEditor()->ClearAll();
    getEditor()->AddTextRaw(loaded.text.data(), static_cast<int>(loaded.text.size()));
    getEditor()->SetUndoCollection(true);
    getEditor()->EmptyUndoBuffer();
    getEditor()->SetSavePoint();
    getEditor()->GotoPos(0);
    _updateEOLMode();
    _hasReplacedLineEndings = false;
    _detectionExcerpt = _readDetectionExcerpt();

    // A language or Format setting chosen for the tab's last document doesn't carry over to this one.
    _chosenLanguage.reset();
    _overrides = EditorOverridesModel();
    _updateLanguage();
}

void EditorPanel::reloadDocument(const DocumentLoad::Loaded& loaded)
{
    const int caret = getEditor()->GetCurrentPos();
    const int caretLine = getEditor()->LineFromPosition(caret);
    const int caretColumn = getEditor()->GetColumn(caret);
    const int firstVisibleLine = getEditor()->DocLineFromVisible(getEditor()->GetFirstVisibleLine());
    const int firstVisiblePosition = getEditor()->PositionFromLine(firstVisibleLine);

    const Encoding encoding = _document.encoding;
    _document = loaded.document;
    getEditor()->BeginUndoAction();
    const TextChange change = _replaceChangedText(loaded.text);
    _addEncodingUndoAction(encoding);
    getEditor()->EndUndoAction();
    getEditor()->SetSavePoint();
    _updateEOLMode();
    _hasReplacedLineEndings = true;
    _detectionExcerpt = _readDetectionExcerpt();
    _updateLanguage();

    // Scintilla moves a position inside the replaced text, or at its end, to the start of the replacement, which can be
    // far up a file another program rewrote. Elsewhere it gets them right, and the selection stays.
    const std::optional<int> newCaret = findNewPosition(change, caret);
    const int caretTarget = newCaret ? *newCaret : getEditor()->FindColumn(caretLine, caretColumn);
    if(caretTarget != getEditor()->GetCurrentPos())
    {
        getEditor()->GotoPos(caretTarget);
    }
    const std::optional<int> newFirstVisible = findNewPosition(change, firstVisiblePosition);
    const int firstVisibleTarget = newFirstVisible ? getEditor()->LineFromPosition(*newFirstVisible) : firstVisibleLine;
    if(firstVisibleTarget != getEditor()->DocLineFromVisible(getEditor()->GetFirstVisibleLine()))
    {
        getEditor()->SetFirstVisibleLine(getEditor()->VisibleFromDocLine(firstVisibleTarget));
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
    getEditor()->SetTargetRange(static_cast<int>(change.start), static_cast<int>(change.beforeEnd));
    getEditor()->ReplaceTargetRaw(inserted.data(), static_cast<int>(inserted.size()));
    return change;
}

void EditorPanel::convertLineEndings(LineEnding lineEnding)
{
    getEditor()->ConvertEOLs(getEOLMode(lineEnding));
    _document.lineEnding = lineEnding;
    _updateEOLMode();
    _hasReplacedLineEndings = true;
    _sendDocumentChanged(SessionWrite::SOON);
}

// A file with no line breaks, or with more than one kind, gets LF for new lines.
LineEnding EditorPanel::getNewLineEnding() const
{
    const LineEnding lineEnding = _document.lineEnding;
    return lineEnding == LineEnding::CRLF || lineEnding == LineEnding::CR ? lineEnding : LineEnding::LF;
}

void EditorPanel::_updateEOLMode()
{
    getEditor()->SetEOLMode(getEOLMode(getNewLineEnding()));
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
    _updateEOLMode();
}

void EditorPanel::setStamp(const std::optional<FileStamp>& stamp)
{
    _document.stamp = stamp;
    _sendDocumentChanged(SessionWrite::SOON);
}

// Undo brings the changes back, so Reload is the default.
bool EditorPanel::confirmReload()
{
    return DialogUtil::confirm(this, wxString::Format(L"“%s” changed on disk.", getDisplayName()),
                               L"Reloading replaces your unsaved changes with the file’s text. Undo brings them back.",
                               "Reload", "Keep My Version", DialogUtil::DefaultAnswer::CONFIRM);
}

void EditorPanel::showMissingFile()
{
    DialogUtil::showWarning(this, wxString::Format(L"“%s” was deleted or moved.", getDisplayName()),
                            L"Its text is still open. Saving it creates the file again.");
}

void EditorPanel::showUnreadableBytes(const UnreadableBytes& unreadable)
{
    const int position = static_cast<int>(unreadable.firstOffset);
    getEditor()->GotoPos(position);

    const int line = getEditor()->LineFromPosition(position) + 1;
    const wxString places = unreadable.count == 1
                                ? wxString::Format("in 1 place, on line %d", line)
                                : wxString::Format("in %zu places, the first on line %d", unreadable.count, line);
    DialogUtil::showWarning(
        this,
        wxString::Format(L"Some of “%s” isn’t %s.", getDisplayName(),
                         DocumentLabels::formatEncoding(_document.encoding)),
        wxString::Format(L"Padish shows what it couldn’t read as \uFFFD, %s. Saving writes \uFFFD there.", places));
}

bool EditorPanel::changeEncoding(Encoding encoding)
{
    const std::optional<UnencodableCharacter> unencodable = DocumentManager::findUnencodable(getText(), encoding);
    if(unencodable)
    {
        const int position = static_cast<int>(unencodable->offset);
        getEditor()->GotoPos(position);
        DialogUtil::showWarning(this,
                                describeUnencodable(DocumentLabels::formatEncoding(encoding), *unencodable,
                                                    getEditor()->LineFromPosition(position)),
                                L"The file stays " + DocumentLabels::formatEncoding(_document.encoding) + ".");
        return false;
    }

    // Scintilla doesn't report leaving the save point for this, as it does for an edit.
    const Encoding before = _document.encoding;
    _document.encoding = encoding;
    _addEncodingUndoAction(before);
    _sendDocumentChanged(SessionWrite::NOW);
    return true;
}

// Scintilla doesn't report leaving the save point for an undo action of padish's own, as it does for a change to the
// text. Undoing back to the save point is reported.
void EditorPanel::_addEncodingUndoAction(Encoding before)
{
    if(before != _document.encoding)
    {
        getEditor()->AddUndoAction(buildEncodingToken({ before, _document.encoding }), 0);
    }
}

std::uint64_t EditorPanel::getTextRevision() const
{
    return _textRevision;
}

std::string_view EditorPanel::getText() const
{
    // GetCharacterPointer() reads Scintilla's buffer in place, where GetTextRaw() would copy it once more first.
    return { getEditor()->GetCharacterPointer(), static_cast<std::size_t>(getEditor()->GetLength()) };
}

//----------------------------------------------------------------------------------------------------------------------
// Session
//----------------------------------------------------------------------------------------------------------------------

SessionTabModel EditorPanel::buildSessionTab() const
{
    SessionTabModel tab;
    tab.tabID = _tabID;
    tab.path = _document.path;
    tab.anchor = static_cast<std::size_t>(getEditor()->GetAnchor());
    tab.caret = static_cast<std::size_t>(getEditor()->GetCurrentPos());
    tab.firstVisibleLine =
        static_cast<std::size_t>(getEditor()->DocLineFromVisible(getEditor()->GetFirstVisibleLine()));
    tab.zoom = getEditor()->GetZoom();
    tab.overrides = _overrides;
    tab.language = _chosenLanguage;
    tab.stamp = _document.stamp;
    if(!_document.path.empty())
    {
        tab.fileEncoding = _document.fileEncoding;
    }
    if(hasUnsavedText())
    {
        tab.unsaved = UnsavedDocumentModel{ _document.encoding, _document.lineEnding };
    }
    return tab;
}

void EditorPanel::restoreTab(const SessionTabModel& tab, const DocumentLoad::Loaded& saved,
                             const std::optional<std::string>& unsavedText)
{
    showDocument(saved);
    if(tab.unsaved && unsavedText)
    {
        // The unsaved text goes with the file as the tab last saw it, so a change made since shows up when checked.
        _document.stamp = tab.stamp;
        const Encoding savedEncoding = _document.encoding;
        _document.encoding = tab.unsaved->encoding;
        _document.lineEnding = tab.unsaved->lineEnding;
        _updateEOLMode();
        getEditor()->BeginUndoAction();
        _replaceChangedText(*unsavedText);
        _addEncodingUndoAction(savedEncoding);
        getEditor()->EndUndoAction();
        _hasReplacedLineEndings = true;
        DocumentManager::detectModelineAndLanguage(_document, *unsavedText);
        _detectionExcerpt = _readDetectionExcerpt();
    }
    _chosenLanguage = tab.language;
    _updateLanguage();

    // Wrapping and zoom change how many lines fit above the first visible one, so they come first. Until Scintilla has
    // wrapped the lines above, each is one line on screen, and it keeps the same line at the top as it wraps them.
    // wxStyledTextCtrl::SetSelection() sets the start and then the end, which collapses a selection made backwards, so
    // the anchor and caret are set themselves.
    setOverrides(tab.overrides);
    getEditor()->SetZoom(tab.zoom);
    getEditor()->SetAnchor(static_cast<int>(tab.anchor));
    getEditor()->SetCurrentPos(static_cast<int>(tab.caret));
    getEditor()->SetFirstVisibleLine(getEditor()->VisibleFromDocLine(static_cast<int>(tab.firstVisibleLine)));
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
    return _saveTo(_document.path, _document.encoding);
}

bool EditorPanel::saveAs()
{
    wxFileDialog dialog(this, "Save As", wxFileName(_document.path).GetPath(), getDisplayName(),
                        wxFileSelectorDefaultWildcardStr, wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if(dialog.ShowModal() != wxID_OK)
    {
        return false;
    }
    return _saveTo(dialog.GetPath(), _document.encoding);
}

bool EditorPanel::_saveTo(const wxString& path, Encoding encoding)
{
    DocumentModel document = _document;
    document.path = path;
    document.encoding = encoding;

    const wxString headline = wxString::Format(L"Couldn’t save “%s”.", wxFileName(path).GetFullName());
    return std::visit(
        Overloaded{
            [this, &document](const DocumentSave::Saved& saved)
            {
                document.stamp = saved.stamp;
                _finishSave(std::move(document));
                return true;
            },

            // UTF-8 has bytes for every character, so the second save can't come back here.
            [this, &path](const DocumentSave::Unencodable& unencodable)
            { return _confirmSaveAsUTF8(unencodable.character) && _saveTo(path, Encoding::UTF8); },

            [this, &headline](const DocumentSave::Failed& failed)
            {
                wxString details = wxSysErrorMsgStr(failed.systemErrorCode);
                if(failed.writtenInPlace)
                {
                    details += wxString(L"\n\nThe file may now be incomplete.") +
                               L" Your text is still in its tab, so save again or choose Save As.";
                }
                DialogUtil::showError(this, headline, details);
                return false;
            },
            [this, &headline](const DocumentSave::OutOfMemory&)
            {
                DialogUtil::showError(this, headline,
                                      wxString(L"There isn’t enough memory to prepare its text.") +
                                          L" Close other documents or programs, and try again.");
                return false;
            },
        },
        DocumentManager::save(document, getText()));
}

// Takes the document as saved, and reads the language again for a new name.
void EditorPanel::_finishSave(DocumentModel document)
{
    const bool isNewPath = document.path != _document.path;
    document.fileEncoding = document.encoding;
    if(isNewPath)
    {
        DocumentManager::detectModelineAndLanguage(document, getText());
        _detectionExcerpt = _readDetectionExcerpt();
    }
    _document = std::move(document);
    getEditor()->SetSavePoint();
    _updateLanguage();

    if(isNewPath)
    {
        wxCommandEvent event(EVT_DOCUMENT_SAVED_AS);
        event.SetEventObject(this);
        event.SetString(_document.path);
        ProcessWindowEvent(event);
    }
}

// Shows the character in the editor and asks whether to save as UTF-8 instead.
bool EditorPanel::_confirmSaveAsUTF8(const UnencodableCharacter& unencodable)
{
    const int position = static_cast<int>(unencodable.offset);
    getEditor()->GotoPos(position);

    const wxString encodingName = DocumentLabels::formatEncoding(_document.encoding);
    return DialogUtil::confirm(this,
                               describeUnencodable(encodingName, unencodable, getEditor()->LineFromPosition(position)),
                               L"Save the file as UTF-8 instead? Programs that expect " + encodingName +
                                   L" may show some characters differently.",
                               "Save as UTF-8", "Cancel", DialogUtil::DefaultAnswer::DECLINE);
}

bool EditorPanel::_confirmSaveOverChange()
{
    return DialogUtil::confirm(this, wxString::Format(L"“%s” changed on disk.", getDisplayName()),
                               wxString(L"Another program changed the file since Padish opened or saved it.") +
                                   L" Saving replaces those changes.",
                               "Save Anyway", "Cancel", DialogUtil::DefaultAnswer::DECLINE);
}

bool EditorPanel::confirmClose()
{
    if(!hasUnsavedText())
    {
        return true;
    }

    // A file that's gone may have no changes at all, but its text is still all that's left of it.
    const bool hasChanges = isModified();
    const wxString message =
        hasChanges ? wxString::Format(L"Do you want to save the changes you made to “%s”?", getDisplayName())
                   : wxString::Format(L"“%s” was deleted or moved. Do you want to save it?", getDisplayName());
    wxMessageDialog dialog(this, message, wxTheApp->GetAppDisplayName(), wxYES_NO | wxCANCEL | wxICON_WARNING);
    dialog.SetExtendedMessage(hasChanges ? L"Your changes will be lost if you don’t save them."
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
            ? DocumentManager::findNext(getText(), static_cast<std::size_t>(getEditor()->GetSelectionEnd()), options)
            : DocumentManager::findPrevious(getText(), static_cast<std::size_t>(getEditor()->GetSelectionStart()),
                                            options);
    if(result.status == SearchStatus::FOUND)
    {
        _select(result.match.start, result.match.end);
    }
    return result;
}

SearchResult EditorPanel::replace(const FindOptions& options)
{
    const auto start = static_cast<std::size_t>(getEditor()->GetSelectionStart());
    const auto end = static_cast<std::size_t>(getEditor()->GetSelectionEnd());
    const ReplacementResult result = DocumentManager::findReplacement(getText(), start, end, options);
    if(result.status == SearchStatus::INVALID_PATTERN || result.status == SearchStatus::TOO_COMPLEX)
    {
        return { result.status, {}, result.patternError };
    }

    if(result.status == SearchStatus::FOUND)
    {
        const std::string& text = result.replacement.text;
        getEditor()->SetTargetRange(static_cast<int>(start), static_cast<int>(end));
        getEditor()->ReplaceTargetRaw(text.data(), static_cast<int>(text.size()));
        getEditor()->SetSelection(getEditor()->GetTargetStart(), getEditor()->GetTargetEnd());
    }
    return find(options, FindDirection::NEXT);
}

// Listing every replacement and making them both take memory in proportion to the matches, so either can run out on
// a large document. wxStyledTextCtrl doesn't catch Scintilla running out, as its other front ends do.
ReplaceAllResult EditorPanel::replaceAll(const FindOptions& options)
{
    ReplaceResult result;
    try
    {
        result = DocumentManager::listReplacements(getText(), options);
    }
    catch(const std::bad_alloc&)
    {
        return ReplaceAllOutOfMemory{};
    }

    // From the last match back, so the offsets of the ones still to replace stay right.
    getEditor()->BeginUndoAction();
    try
    {
        for(auto replacement = result.replacements.rbegin(); replacement != result.replacements.rend(); ++replacement)
        {
            getEditor()->SetTargetRange(static_cast<int>(replacement->start), static_cast<int>(replacement->end));
            getEditor()->ReplaceTargetRaw(replacement->text.data(), static_cast<int>(replacement->text.size()));
        }
    }
    catch(const std::bad_alloc&)
    {
        getEditor()->EndUndoAction();
        return ReplaceAllOutOfMemory{};
    }
    getEditor()->EndUndoAction();
    return SearchResult{ result.status, {}, result.patternError };
}

void EditorPanel::_select(std::size_t start, std::size_t end)
{
    const auto selectionStart = static_cast<int>(start);
    const auto selectionEnd = static_cast<int>(end);
    getEditor()->SetSelection(selectionStart, selectionEnd);

    // wxStyledTextCtrl::SetSelection() sets the selection's start and end one at a time, and Scintilla doesn't scroll
    // for either. The caret, at the match's end, takes priority if the whole match doesn't fit.
    getEditor()->ScrollRange(selectionStart, selectionEnd);
}

//----------------------------------------------------------------------------------------------------------------------
// Appearance
//----------------------------------------------------------------------------------------------------------------------

const EditorOverridesModel& EditorPanel::getOverrides() const
{
    return _overrides;
}

void EditorPanel::setOverrides(const EditorOverridesModel& overrides)
{
    _overrides = overrides;
    _updateEditorSettings();
}

void EditorPanel::applySettings(const SettingsModel& settings)
{
    _settings = settings;
    _updateEditorSettings();
}

EditorSettingsModel EditorPanel::getEditorSettings() const
{
    return SettingsManager::resolveEditorSettings(_settings, getLanguage(), _document.modeline, _overrides);
}

void EditorPanel::_updateEditorSettings()
{
    applyEditorSettings(getEditorSettings());
    _sendDocumentChanged(SessionWrite::SOON);
}

Language EditorPanel::getLanguage() const
{
    return _chosenLanguage.value_or(_document.language);
}

Language EditorPanel::getDetectedLanguage() const
{
    return _document.language;
}

std::optional<Language> EditorPanel::getChosenLanguage() const
{
    return _chosenLanguage;
}

void EditorPanel::setLanguage(std::optional<Language> language)
{
    _chosenLanguage = language;
    _updateLanguage();
}

// The settings follow the language and the modeline, which can change without it.
void EditorPanel::_updateLanguage()
{
    applyLanguage(getLanguage());
    _updateEditorSettings();
}

// GetTextRangeRaw() copies a range from wherever Scintilla holds it. Reading its buffer in place instead would first
// move the gap where it inserts text to the end, which can mean moving most of a large file on every key press.
std::string EditorPanel::_readDetectionExcerpt() const
{
    const auto readRange = [this](int from, int to)
    {
        if(from >= to)
        {
            return std::string();
        }
        const wxCharBuffer range = getEditor()->GetTextRangeRaw(from, to);
        return std::string(range.data(), range.length());
    };

    const int lineCount = getEditor()->GetLineCount();
    return DocumentManager::buildDetectionExcerpt(
        static_cast<std::size_t>(lineCount),
        [this, lineCount, &readRange](std::size_t line, std::size_t maxLength)
        {
            const auto lineNumber = static_cast<int>(line);
            const int start = getEditor()->PositionFromLine(lineNumber);
            const int end = getEditor()->GetLineEndPosition(lineNumber);
            const int next = lineNumber + 1 < lineCount ? getEditor()->PositionFromLine(lineNumber + 1) : end;
            return readRange(start, std::min(end, start + static_cast<int>(maxLength))) + readRange(end, next);
        });
}

// Detects again from the excerpt alone, so a large file costs no more than a small one. A new language restyles the
// text, which waits until Scintilla has finished painting, during which it sends the update.
void EditorPanel::_detectAgainIfChanged()
{
    std::string excerpt = _readDetectionExcerpt();
    if(excerpt == _detectionExcerpt)
    {
        return;
    }
    _detectionExcerpt = std::move(excerpt);
    CallAfter(
        [this]
        {
            DocumentManager::detectModelineAndLanguage(_document, _detectionExcerpt);
            _updateLanguage();
        });
}

void EditorPanel::_sendDocumentChanged(SessionWrite write)
{
    wxCommandEvent event(EVT_DOCUMENT_CHANGED);
    event.SetEventObject(this);
    event.SetInt(static_cast<int>(write));
    ProcessWindowEvent(event);
}

//----------------------------------------------------------------------------------------------------------------------
