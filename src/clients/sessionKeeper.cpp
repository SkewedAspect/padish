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
#include <variant>
#include <vector>
#include <wx/log.h>

// Clients
#include "clients/documentLabels.h"
#include "clients/documentMessages.h"
#include "clients/sessionKeeper.h"
#include "clients/windowRegistry.h"

// Managers
#include "managers/document.h"
#include "managers/session.h"

// Utils
#include "utils/dialog.h"
#include "utils/overloaded.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// The wait starts at the first change and later changes don't restart it, so steady typing saves this often.
constexpr int SAVE_DELAY_MS = 5000;

// What a tab from the session opens with, and why it couldn't open with the rest, as a message's details.
struct TabDocuments
{
    // The file as it is now, or an empty document with the tab's path when it couldn't be loaded.
    DocumentLoad::Loaded saved;
    std::optional<wxString> fileProblem;

    std::optional<std::string> unsavedText;

    // Set when the unsaved text is there but couldn't be read.
    std::optional<wxString> textProblem;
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

// The texts one save writes, the tabs whose files it keeps instead, what it leaves the keeper knowing it wrote, and
// when the first large text it held back is due.
struct TextBatch
{
    std::map<int, std::string_view> texts;
    std::set<int> unchangedTabIDs;
    std::map<int, WrittenSessionText> written;
    std::optional<std::chrono::milliseconds> wait;
};

// Adds the tab's text to the batch, unless it hasn't changed since its last write, or it's large and was written too
// recently. Those keep their files: the text of a large one held back is up to its wait out of date.
void addText(TextBatch& batch, const std::map<int, WrittenSessionText>& writtenTexts, int tabID,
             const EditorPanel& panel, bool includeUnchanged, std::chrono::steady_clock::time_point now)
{
    const std::uint64_t revision = panel.getTextRevision();
    const auto written = writtenTexts.find(tabID);
    if(!includeUnchanged && written != writtenTexts.end())
    {
        const std::optional<std::chrono::steady_clock::time_point> due = SessionManager::findTextDue(
            written->second, revision, static_cast<std::size_t>(panel.getEditor()->GetLength()));
        if(!due || now < *due)
        {
            batch.unchangedTabIDs.insert(tabID);
            batch.written[tabID] = written->second;
            if(due)
            {
                const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(*due - now);
                batch.wait = std::min(batch.wait.value_or(remaining), remaining);
            }
            return;
        }
    }
    batch.texts[tabID] = panel.getText();
    batch.written[tabID] = WrittenSessionText{ revision, now };
}

TabDocuments describeTabDocuments(SessionTabDocuments loaded, const wxString& path)
{
    TabDocuments documents;
    documents.saved.document.path = path;
    if(loaded.unsavedText)
    {
        std::visit(
            Overloaded{
                [&documents](SessionTextLoad::Loaded& text) { documents.unsavedText = std::move(text.text); },

                // The tab comes back as its file is.
                [](const SessionTextLoad::Missing&) { },

                [&documents](const SessionTextLoad::Failed& failed)
                { documents.textProblem = wxSysErrorMsgStr(failed.systemErrorCode); },
                [&documents](const SessionTextLoad::TooLarge&)
                { documents.textProblem = L"They’re larger than a tab can hold."; },
                [&documents](const SessionTextLoad::NotAFile&)
                { documents.textProblem = L"Padish’s copy of them is a device or a pipe rather than a file."; },
            },
            *loaded.unsavedText);
    }
    if(loaded.file)
    {
        if(auto* file = std::get_if<DocumentLoad::Loaded>(&*loaded.file))
        {
            documents.saved = std::move(*file);
        }
        else
        {
            documents.fileProblem = DocumentMessages::describeLoadFailure(*loaded.file);
        }
    }
    return documents;
}

// Adds the tab to the window, which is made with its first tab, and notes why when the tab can't come back. Returns
// the window.
EditorFrame* addSessionTab(const wxString& textFolder, const SessionWindowModel& window, const SessionTabModel& tab,
                           EditorFrame* frame, RestoreProblems& problems)
{
    const wxString name = DocumentLabels::formatFileName(tab.path);
    const wxString textMessage = wxString::Format(L"Couldn’t restore the unsaved changes to “%s”.", name);
    const RestoreProblem textOutOfMemory{ textMessage, L"There isn’t enough memory to hold them." };
    const wxString fileMessage = wxString::Format(L"Couldn’t reopen “%s”.", name);

    // Only reading the unsaved text can run out here; the file's load reports it instead.
    SessionTabDocuments loaded;
    try
    {
        loaded = SessionManager::loadTabDocuments(textFolder, tab);
    }
    catch(const std::bad_alloc&)
    {
        problems.text = problems.text.value_or(textOutOfMemory);
        return frame;
    }
    const bool hasDocument = SessionManager::hasDocument(loaded);
    TabDocuments documents = describeTabDocuments(std::move(loaded), tab.path);
    if(documents.textProblem && !problems.text)
    {
        problems.text = RestoreProblem{ textMessage, *documents.textProblem };
    }

    // A tab whose unsaved text came back shows that text whatever became of its file.
    if(documents.fileProblem && !documents.unsavedText && !problems.file)
    {
        problems.file = RestoreProblem{ fileMessage, *documents.fileProblem };
    }
    if(!hasDocument)
    {
        return frame;
    }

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
            problems.file =
                problems.file.value_or(RestoreProblem{ fileMessage, DocumentMessages::OUT_OF_MEMORY_DETAILS });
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

    _config = std::make_unique<wxFileConfig>(wxEmptyString, wxEmptyString, folder + "/session.ini", wxEmptyString,
                                             wxCONFIG_USE_LOCAL_FILE);

    // As with the settings, a path holding $NAME mustn't have it replaced with an environment variable, and the file
    // is this user's alone.
    _config->SetExpandEnvVars(false);
    _config->SetUmask(0077);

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
        const bool isDiscarded = DialogUtil::confirm(front, problems.text->message, details, "Discard Changes",
                                                     "Keep for Later", DialogUtil::DefaultAnswer::DECLINE);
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
    const wxString details =
        wxString(L"Padish keeps trying as you work.") +
        L" Until it can, changes that aren’t saved to their files are lost if Padish quits unexpectedly.";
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
    for(EditorFrame* frame : WindowRegistry::listFrames())
    {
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
