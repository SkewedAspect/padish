//----------------------------------------------------------------------------------------------------------------------
// Session Keeper
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <map>
#include <new>
#include <optional>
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

// What a tab from the session opens with.
struct TabDocuments
{
    // The file as it is now, or an empty document with the tab's path when it couldn't be loaded.
    DocumentLoadResult saved;

    std::optional<std::string> unsavedText;

    // False when nothing is left to show: a file that's gone with no unsaved text, or an Untitled tab whose unsaved
    // text is gone.
    bool hasDocument = false;

    // errno when the unsaved text is there but couldn't be read.
    std::optional<unsigned long> unreadableError;
};

// Why a tab from the session couldn't come back, as restore() tells the user.
struct RestoreProblem
{
    wxString message;
    wxString details;
};

// The first tab whose unsaved changes couldn't come back, which keeps the session as it is, and the first tab whose
// file couldn't, which doesn't.
struct RestoreProblems
{
    std::optional<RestoreProblem> text;
    std::optional<RestoreProblem> file;
};

TabDocuments loadTabDocuments(const wxString& textFolder, const SessionTabModel& tab)
{
    TabDocuments documents;
    if(tab.unsaved)
    {
        SessionTextLoadResult loaded = SessionManager::loadText(textFolder, tab.tabID);
        documents.unreadableError = loaded.systemErrorCode;
        if(!loaded.missing && !loaded.systemErrorCode)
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
    }
    const bool isLoaded = !tab.path.empty() && !documents.saved.systemErrorCode && !documents.saved.tooLarge &&
                          !documents.saved.outOfMemory;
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
    const RestoreProblem fileOutOfMemory{ fileMessage, L"There isn’t enough memory to hold it." };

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
    if(documents.unreadableError && !problems.text)
    {
        problems.text = RestoreProblem{ textMessage, wxSysErrorMsgStr(*documents.unreadableError) };
    }
    if(documents.saved.outOfMemory && !documents.unsavedText)
    {
        problems.file = problems.file.value_or(fileOutOfMemory);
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
            problems.file = problems.file.value_or(fileOutOfMemory);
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

    // Saving now would delete the text that couldn't be restored.
    if(problems.text)
    {
        _state = State::LEFT_ALONE;
        DialogUtil::showError(front, problems.text->message,
                              problems.text->details +
                                  L" Padish won’t save your open documents for next time until it starts again.");
        return front;
    }
    if(problems.file)
    {
        DialogUtil::showError(front, problems.file->message, problems.file->details);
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
    if(_write())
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
    if(!_write())
    {
        return false;
    }
    _state = State::QUITTING;
    return true;
}

// A window that has closed stays in wxTopLevelWindows until the next idle event.
bool SessionKeeper::_write()
{
    SessionModel session;
    std::map<int, std::string_view> texts;

    // Whether a tab's text is unsaved depends on its file, which can go or come back at any moment, so the texts follow
    // what the tabs' models say. buildSessionWindow() lists the tabs in the window's order.
    const auto addWindow = [&session, &texts](const EditorFrame* frame)
    {
        session.windows.push_back(frame->buildSessionWindow());
        const std::vector<SessionTabModel>& tabs = session.windows.back().tabs;
        const std::vector<EditorPanel*> panels = frame->listPanels();
        for(std::size_t index = 0; index < panels.size(); ++index)
        {
            if(tabs[index].unsaved)
            {
                texts[tabs[index].tabID] = panels[index]->getText();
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
    return SessionManager::save(*_config, _textFolder, session, texts);
}

//----------------------------------------------------------------------------------------------------------------------
