//----------------------------------------------------------------------------------------------------------------------
// Session Keeper
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <map>
#include <new>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <wx/app.h>
#include <wx/filename.h>
#include <wx/log.h>

// Clients
#include "clients/sessionKeeper.h"

// Managers
#include "managers/document.h"
#include "managers/session.h"

// Utils
#include "utils/dialog.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// The wait starts at the first change and later changes don't restart it, so steady typing saves this often.
constexpr int SAVE_DELAY_MS = 5000;

// Typing stalls while the session hashes and writes a text, which only a text this large makes noticeable.
constexpr std::size_t LARGE_TEXT_SIZE = 32UL * 1024 * 1024;

// A large text waits about a second per megabyte between writes, and at most this long.
constexpr std::size_t BYTES_PER_MILLISECOND = 1000;
constexpr std::chrono::milliseconds MAX_WRITE_WAIT{ 300000 };

// What a tab from the session opens with.
struct TabDocuments
{
    // The file as it is now, or an empty document with the tab's path when it couldn't be loaded.
    DocumentLoadResult saved;

    // Why the file couldn't be loaded, as a message's details.
    std::optional<wxString> fileProblem;

    std::optional<std::string> unsavedText;

    // Why the unsaved text is there but couldn't be read, as a message's details.
    std::optional<wxString> textProblem;

    // False when nothing is left to show: a file that's gone with no unsaved text, or an Untitled tab whose unsaved
    // text is gone.
    bool hasDocument = false;
};

// Why a tab from the session couldn't come back, as restore() tells the user.
struct RestoreProblem
{
    wxString message;
    wxString details;
};

// The first tab whose unsaved changes couldn't come back, which keeps the session as it is until the user says, and
// the first tab whose file couldn't, which doesn't.
struct RestoreProblems
{
    std::optional<RestoreProblem> text;
    std::optional<RestoreProblem> file;
};

constexpr const wchar_t* OUT_OF_MEMORY_DETAILS = L"There isn’t enough memory to hold it.";

std::optional<wxString> describeLoadFailure(const DocumentLoadResult& loaded)
{
    if(loaded.outOfMemory)
    {
        return wxString(OUT_OF_MEMORY_DETAILS);
    }
    if(loaded.tooLarge)
    {
        return wxString("Padish can open files with up to 2 GB of text.");
    }
    if(loaded.systemErrorCode)
    {
        return wxSysErrorMsgStr(*loaded.systemErrorCode);
    }
    return std::nullopt;
}

// The texts one save writes, the tabs whose files it keeps instead, what it leaves the keeper knowing it wrote, and
// when the first large text it held back is due.
struct TextBatch
{
    std::map<int, std::string_view> texts;
    std::set<int> unchangedTabIDs;
    std::map<int, WrittenSessionText> written;
    std::optional<std::chrono::milliseconds> wait;
};

std::chrono::milliseconds findWriteWait(std::size_t size)
{
    if(size <= LARGE_TEXT_SIZE)
    {
        return std::chrono::milliseconds(0);
    }
    return std::min(std::chrono::milliseconds(size / BYTES_PER_MILLISECOND), MAX_WRITE_WAIT);
}

// Adds the tab's text to the batch, unless it hasn't changed since its last write, or it's large and was written too
// recently. Those keep their files: the text of a large one held back is up to its wait out of date.
void addText(TextBatch& batch, const std::map<int, WrittenSessionText>& writtenTexts, int tabID,
             const EditorPanel& panel, bool includeUnchanged, std::chrono::steady_clock::time_point now)
{
    const std::uint64_t revision = panel.getTextRevision();
    const auto written = writtenTexts.find(tabID);
    if(!includeUnchanged && written != writtenTexts.end())
    {
        const std::chrono::milliseconds wait = findWriteWait(static_cast<std::size_t>(panel.getEditor()->GetLength()));
        const std::chrono::steady_clock::time_point due = written->second.time + wait;
        const bool isChanged = written->second.revision != revision;
        if(!isChanged || now < due)
        {
            batch.unchangedTabIDs.insert(tabID);
            batch.written[tabID] = written->second;
            if(isChanged)
            {
                const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(due - now);
                batch.wait = std::min(batch.wait.value_or(remaining), remaining);
            }
            return;
        }
    }
    batch.texts[tabID] = panel.getText();
    batch.written[tabID] = WrittenSessionText{ revision, now };
}

TabDocuments loadTabDocuments(const wxString& textFolder, const SessionTabModel& tab)
{
    TabDocuments documents;
    if(tab.unsaved)
    {
        SessionTextLoadResult loaded = SessionManager::loadText(textFolder, tab.tabID);
        if(loaded.systemErrorCode)
        {
            documents.textProblem = wxSysErrorMsgStr(*loaded.systemErrorCode);
        }
        else if(loaded.tooLarge)
        {
            documents.textProblem = L"They’re larger than a tab can hold.";
        }
        else if(!loaded.missing)
        {
            documents.unsavedText = std::move(loaded.text);
        }
    }

    if(!tab.path.empty())
    {
        // A file that hasn't changed is read as the tab last read it, which may be in an encoding chosen for it. A
        // changed one is detected again.
        DocumentModel file;
        file.path = tab.path;
        file.stamp = tab.stamp;
        const bool isUnchanged = tab.stamp && DocumentManager::checkDisk(file).status == DiskStatus::UNCHANGED;
        documents.saved = DocumentManager::load(tab.path, isUnchanged ? tab.encoding : std::nullopt);
        documents.fileProblem = describeLoadFailure(documents.saved);
    }
    const bool isLoaded = !tab.path.empty() && !documents.fileProblem;
    if(!isLoaded)
    {
        documents.saved = DocumentLoadResult{};
        documents.saved.document.path = tab.path;
    }

    // An Untitled tab without unsaved changes was empty, and comes back empty.
    documents.hasDocument = isLoaded || documents.unsavedText || (tab.path.empty() && !tab.unsaved);
    return documents;
}

// Adds the tab to the window, which is made with its first tab, and notes why when the tab can't come back. Returns
// the window.
EditorFrame* addSessionTab(const wxString& textFolder, const SessionWindowModel& window, const SessionTabModel& tab,
                           EditorFrame* frame, RestoreProblems& problems)
{
    const wxString name = tab.path.empty() ? wxString("Untitled") : wxFileName(tab.path).GetFullName();
    const wxString textMessage = wxString::Format(L"Couldn’t restore the unsaved changes to “%s”.", name);
    const RestoreProblem textOutOfMemory{ textMessage, L"There isn’t enough memory to hold them." };
    const wxString fileMessage = wxString::Format(L"Couldn’t reopen “%s”.", name);

    // Only reading the unsaved text can run out here; the file's load reports it instead.
    TabDocuments documents;
    try
    {
        documents = loadTabDocuments(textFolder, tab);
    }
    catch(const std::bad_alloc&)
    {
        problems.text = problems.text.value_or(textOutOfMemory);
        return frame;
    }
    if(documents.textProblem && !problems.text)
    {
        problems.text = RestoreProblem{ textMessage, *documents.textProblem };
    }

    // A tab whose unsaved text came back shows that text whatever became of its file.
    if(documents.fileProblem && !documents.unsavedText && !problems.file)
    {
        problems.file = RestoreProblem{ fileMessage, *documents.fileProblem };
    }
    if(!documents.hasDocument)
    {
        return frame;
    }

    // Top-level windows have no parent to delete them; wxWidgets deletes them itself after they close.
    if(frame == nullptr)
    {
        frame = new EditorFrame(window);
    }
    if(!frame->restoreTab(tab, documents.saved, documents.unsavedText))
    {
        if(documents.unsavedText)
        {
            problems.text = problems.text.value_or(textOutOfMemory);
        }
        else
        {
            problems.file = problems.file.value_or(RestoreProblem{ fileMessage, OUT_OF_MEMORY_DETAILS });
        }
    }
    return frame;
}
}

//----------------------------------------------------------------------------------------------------------------------

SessionKeeper::SessionKeeper(const wxString& folder)
    : _lock(SessionManager::lock(folder)),
      _textFolder(folder + "/session")
{
    // Another padish has the session, such as a build being tested beside the one in use.
    if(_lock == nullptr)
    {
        return;
    }

    // wxFileConfig logs a session file it can't read, which a GUI app shows in a dialog of its own. As with the
    // settings, it mustn't replace $NAME in a path with an environment variable.
    const wxLogNull noLog;
    _config = std::make_unique<wxFileConfig>(wxEmptyString, wxEmptyString, folder + "/session.ini", wxEmptyString,
                                             wxCONFIG_USE_LOCAL_FILE);
    _config->SetExpandEnvVars(false);

    _timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) { save(); });
    _state = State::RESTORING;
}

//----------------------------------------------------------------------------------------------------------------------
// Restoring
//----------------------------------------------------------------------------------------------------------------------

EditorFrame* SessionKeeper::restore(RestoreSession choice)
{
    if(_state != State::RESTORING)
    {
        return nullptr;
    }
    EditorPanel::startTabIDsAbove(SessionManager::findHighestTabID(*_config, _textFolder));

    RestoreProblems problems;
    EditorFrame* front = nullptr;
    for(const SessionWindowModel& window : SessionManager::load(*_config, choice).windows)
    {
        EditorFrame* frame = nullptr;
        for(const SessionTabModel& tab : window.tabs)
        {
            frame = addSessionTab(_textFolder, window, tab, frame, problems);
        }

        // A window whose every tab ran out of memory has nothing to show. Shown from back to front, so the last is in
        // front.
        if(frame != nullptr && frame->listPanels().empty())
        {
            frame->Destroy();
        }
        else if(frame != nullptr)
        {
            frame->showRestoredTab(window.activeTabID);
            frame->Show();
            front = frame;
        }
    }

    if(problems.file)
    {
        DialogUtil::showError(front, problems.file->message, problems.file->details);
    }

    // Saving would delete the text that couldn't be restored, so the session is only kept once the user lets it go. A
    // tab with a file shows the file as it is on disk meanwhile.
    if(problems.text)
    {
        const wxString details = problems.text->details +
                                 L"\n\nDiscard the changes that couldn’t be restored, or keep them for later? " +
                                 L"Until then Padish won’t save your open documents for next time.";
        const bool isDiscarded =
            DialogUtil::confirm(front, problems.text->message, details, "Discard Changes", "Keep for Later");
        if(!isDiscarded)
        {
            _state = State::LEFT_ALONE;
            return front;
        }
    }
    _state = State::KEEPING;
    return front;
}

//----------------------------------------------------------------------------------------------------------------------
// Saving
//----------------------------------------------------------------------------------------------------------------------

void SessionKeeper::saveSoon()
{
    if(_state == State::KEEPING && !_timer.IsRunning())
    {
        _timer.StartOnce(SAVE_DELAY_MS);
    }
}

void SessionKeeper::save()
{
    if(_state != State::KEEPING)
    {
        return;
    }
    _timer.Stop();
    if(_write(false))
    {
        _hasReportedFailure = false;
        return;
    }
    if(_hasReportedFailure)
    {
        return;
    }

    // Set before the dialog, whose event loop can run another save.
    _hasReportedFailure = true;
    const wxString details = wxString(L"Padish keeps trying as you work. Until it can, changes that aren’t saved ") +
                             L"to their files are lost if Padish quits unexpectedly.";
    DialogUtil::showError(nullptr, L"Couldn’t save your open documents for next time.", details);
}

bool SessionKeeper::saveForQuit()
{
    if(_state != State::KEEPING)
    {
        return false;
    }
    _timer.Stop();
    if(!_write(true))
    {
        return false;
    }
    _state = State::QUITTING;
    return true;
}

// A window that has closed stays in wxTopLevelWindows until the next idle event.
bool SessionKeeper::_write(bool includeUnchanged)
{
    SessionModel session;
    TextBatch batch;
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

    // Whether a tab's text is unsaved depends on its file, which can go or come back at any moment, so the texts follow
    // what the tabs' models say. buildSessionWindow() lists the tabs in the window's order.
    const auto addWindow = [this, &session, &batch, includeUnchanged, now](const EditorFrame* frame)
    {
        session.windows.push_back(frame->buildSessionWindow());
        const std::vector<SessionTabModel>& tabs = session.windows.back().tabs;
        const std::vector<EditorPanel*> panels = frame->listPanels();
        for(std::size_t index = 0; index < panels.size(); ++index)
        {
            if(tabs[index].unsaved)
            {
                addText(batch, _writtenTexts, tabs[index].tabID, *panels[index], includeUnchanged, now);
            }
        }
    };

    // The session lists windows from back to front, so the active one goes last.
    const EditorFrame* active = nullptr;
    for(wxWindow* window : wxTopLevelWindows)
    {
        auto* frame = dynamic_cast<EditorFrame*>(window);
        if(frame == nullptr || wxTheApp->IsScheduledForDestruction(frame))
        {
            continue;
        }
        if(frame->IsActive())
        {
            active = frame;
            continue;
        }
        addWindow(frame);
    }
    if(active != nullptr)
    {
        addWindow(active);
    }

    // After a failure, which texts were written is unknown, so the next save sends them all.
    const bool isWritten = SessionManager::save(*_config, _textFolder, session, batch.texts, batch.unchangedTabIDs);
    _writtenTexts = isWritten ? std::move(batch.written) : std::map<int, WrittenSessionText>{};
    if(isWritten && batch.wait)
    {
        _timer.StartOnce(static_cast<int>(batch.wait->count()));
    }
    return isWritten;
}

//----------------------------------------------------------------------------------------------------------------------
