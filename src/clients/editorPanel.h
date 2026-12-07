//----------------------------------------------------------------------------------------------------------------------
// Editor Panel
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <wx/event.h>
#include <wx/stc/stc.h>

// Clients
#include "clients/editorView.h"

// Managers
#include "managers/document.h"

// Models
#include "models/document.h"
#include "models/editorSettings.h"
#include "models/find.h"
#include "models/language.h"
#include "models/session.h"
#include "models/settings.h"
#include "models/theme.h"

//----------------------------------------------------------------------------------------------------------------------

// Sent up to the window after a document is saved under a new path, which is the event's string.
wxDECLARE_EVENT(EVT_DOCUMENT_SAVED_AS, wxCommandEvent);

// When the session must have a change: at once for what decides whether it keeps a tab's text, and soon otherwise.
enum class SessionWrite
{
    SOON,
    NOW,
};

// Sent up to the window when something it shows or the session keeps about the tab's document changes: whether it's
// saved, its path, encoding, line endings, language, settings or stamp. The event's int is a SessionWrite. A tab sends
// it while it's being made too, before the window holds it.
wxDECLARE_EVENT(EVT_DOCUMENT_CHANGED, wxCommandEvent);

// Replace All ran out of memory partway. The replacements it made are one undo step.
struct ReplaceAllOutOfMemory
{
};

// What Replace All's search found, or that there wasn't the memory to replace every match.
using ReplaceAllResult = std::variant<SearchResult, ReplaceAllOutOfMemory>;

// One document in a tab: the text, its file, and saving it. The window keeps the title, tab labels and status bar up to
// date from its events.
class EditorPanel : public EditorView
{
public:
    // A tab restored from the session keeps its ID, and a new one takes the next.
    EditorPanel(wxWindow* parent, const SettingsModel& settings, ThemeModel theme,
                std::optional<int> tabID = std::nullopt);

    // New tabs take IDs above this one. A tab's ID names its text file in the session.
    static void startTabIDsAbove(int tabID);

    int getTabID() const;
    const DocumentModel& getDocument() const;
    wxString getDisplayName() const;
    bool isReusable() const;

    // Changes not saved to the file, or a file that's gone, so the text is only here. Looks at the disk each time.
    bool hasUnsavedText() const;

    // Changed since it was opened or saved.
    bool isModified() const;

    // Scintilla's own buffer, valid until the text changes.
    std::string_view getText() const;

    // Changes whenever the text may have changed. Scintilla reports restyling the same way, so a change doesn't always
    // mean a different text.
    std::uint64_t getTextRevision() const;

    void showDocument(const DocumentLoad::Loaded& loaded);

    // Replaces the text and encoding with the file's as one undo step and marks it saved. Only the part that differs
    // is replaced: Scintilla's undo history keeps both the removed and the inserted text, and the caret and view stay
    // where they are when the change is elsewhere. When it covers them, they stay on the same line numbers.
    void reloadDocument(const DocumentLoad::Loaded& loaded);

    // Gives the document the encoding for its next save, as an undo step of its own, so the tab shows as changed. When
    // the encoding has no character for some of the text, says so, moves the caret there and returns false.
    bool changeEncoding(Encoding encoding);

    // Converts every line break to LF, CRLF or CR as one undo step, and new lines get the same.
    void convertLineEndings(LineEnding lineEnding);

    // LF, CRLF or CR.
    LineEnding getNewLineEnding() const;

    // The file as the user has now seen it, after another program changed or removed it.
    void setStamp(const std::optional<FileStamp>& stamp);

    // Asks whether to reload a file that changed on disk while the tab has unsaved changes.
    bool confirmReload();

    // Says the file was deleted or moved, and that its text is still open.
    void showMissingFile();

    // Says the file had bytes its encoding couldn't read, and moves the caret to the first.
    void showUnreadableBytes(const UnreadableBytes& unreadable);

    SessionTabModel buildSessionTab() const;

    // Shows the saved version, then the unsaved text over it as one undo step, so the tab shows as changed and Undo
    // goes back to the saved version. Then the tab's own settings, zoom, selection and scroll position.
    void restoreTab(const SessionTabModel& tab, const DocumentLoad::Loaded& saved,
                    const std::optional<std::string>& unsavedText);

    // Asks first when another program changed the file since the tab last read or wrote it.
    bool save();
    bool saveAs();

    // Asks about unsaved text. Returns false when the document should stay open.
    bool confirmClose();

    // Searches from the selection and selects the match.
    SearchResult find(const FindOptions& options, FindDirection direction);

    // Replaces the selection when it is a match, then finds the next match.
    SearchResult replace(const FindOptions& options);

    // Replaces every match as one undo action. The result has no match.
    ReplaceAllResult replaceAll(const FindOptions& options);

    // The language chosen from View > Language, or else the detected one.
    Language getLanguage() const;

    // The modeline's language, or else the one the file's name or shebang gives.
    Language getDetectedLanguage() const;

    std::optional<Language> getChosenLanguage() const;

    // The tab keeps a chosen language, even the detected one, through Save As and in the session. Nothing goes back to
    // the detected language.
    void setLanguage(std::optional<Language> language);

    // What this tab sets for itself from the menus, over the settings last applied.
    const EditorOverridesModel& getOverrides() const;
    void setOverrides(const EditorOverridesModel& overrides);

    // Takes the settings, which the tab keeps to resolve its own again whenever its language or choices change.
    void applySettings(const SettingsModel& settings);

    // What the tab uses: its own choices over its modeline, its language's settings and the defaults.
    EditorSettingsModel getEditorSettings() const;

private:
    int _tabID;
    DocumentModel _document;
    EditorOverridesModel _overrides;

    // The settings last applied, resolved again for a new language.
    SettingsModel _settings;

    std::optional<Language> _chosenLanguage;

    // Since the document was loaded, a conversion or a reload has replaced line endings, so undo and redo can bring
    // others back.
    bool _hasReplacedLineEndings = false;
    std::uint64_t _textRevision = 0;

    // The lines the language and modeline were last detected from.
    std::string _detectionExcerpt;

    void _updateLanguage();
    std::string _readDetectionExcerpt() const;
    void _detectAgainIfChanged();
    void _updateEditorSettings();
    TextChange _replaceChangedText(std::string_view text);
    void _detectLineEnding();
    void _updateEOLMode();
    void _addEncodingUndoAction(Encoding before);
    bool _saveTo(const wxString& path, Encoding encoding);
    void _finishSave(DocumentModel document);
    void _select(std::size_t start, std::size_t end);
    bool _confirmSaveAsUTF8(const UnencodableCharacter& unencodable);
    bool _confirmSaveOverChange();
    void _sendDocumentChanged(SessionWrite write);
};

//----------------------------------------------------------------------------------------------------------------------
