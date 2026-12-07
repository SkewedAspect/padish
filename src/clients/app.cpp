//----------------------------------------------------------------------------------------------------------------------
// Application
//----------------------------------------------------------------------------------------------------------------------

#include <clocale>
#include <memory>
#include <variant>
#include <vector>
#include <wx/aboutdlg.h>
#include <wx/app.h>
#include <wx/cmndata.h>
#include <wx/config.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/printdlg.h>
#include <wx/weakref.h>

// Clients
#include "clients/editorFrame.h"
#include "clients/sessionKeeper.h"
#include "clients/settingsWindow.h"

// Managers
#include "managers/settings.h"
#include "managers/update.h"

// Resource Access
#include "resource-access/settings.h"

// Utils
#include "utils/app.h"
#include "utils/dialog.h"
#include "utils/font.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// From the paper's edges, on every side.
constexpr int PAGE_MARGIN_MM = 15;

std::unique_ptr<wxPageSetupDialogData> buildPageSetup()
{
    auto pageSetup = std::make_unique<wxPageSetupDialogData>();
    pageSetup->SetMarginTopLeft(wxPoint(PAGE_MARGIN_MM, PAGE_MARGIN_MM));
    pageSetup->SetMarginBottomRight(wxPoint(PAGE_MARGIN_MM, PAGE_MARGIN_MM));
    return pageSetup;
}
}

// wxIMPLEMENT_APP_NO_MAIN generates a wxGetApp() that returns this class; inside an anonymous namespace that function
// would be unused and fail the build.
// NOLINTNEXTLINE(misc-use-internal-linkage)
class PadishApp : public wxApp
{
public:
    bool OnInit() override
    {
        // wxWidgets takes the app name from the executable, which is Padish in the Mac bundle, and builds the settings
        // folder's path from it. Once the name is set, wxWidgets also stops capitalising it for the menus.
        SetAppName("padish");
        SetAppDisplayName("Padish");
        AppUtil::disableWindowTabbing(*this);
        FontUtil::addBundledFonts();

        // wxFileName::ResolveLink() decodes symlink targets with the C library's character locale, which is ASCII until
        // set. An app launched from Finder has no LANG to set it from, and wxGTK stops GTK from setting it. File names
        // are UTF-8 on macOS, and on Linux by convention. C.UTF-8 is a locale name both macOS and glibc accept.
        std::setlocale(LC_CTYPE, "C.UTF-8");

        // wxWidgets' default settings file on macOS is ~/Library/Preferences/padish Preferences, a Classic Mac OS name
        // in a folder macOS keeps for preference lists named by bundle ID. wxWidgets creates the folder when it first
        // saves, and takes ownership of the config, deleting it when the app exits.
        const wxString dataFolder = AppUtil::getDataFolder();
        const wxFileName settingsPath(dataFolder, "settings.ini");
        wxConfigBase::Set(std::make_unique<SettingsResourceAccess>(settingsPath.GetFullPath()).release());

        // Before the first window, which would otherwise show the system's appearance first.
        const bool canChooseAppearance =
            AppUtil::applyAppearance(*this, SettingsManager::load(*wxConfig::Get()).appearance);
        _settingsWindow = std::make_unique<SettingsWindow>(canChooseAppearance);
        _pageSetup = buildPageSetup();

        // On macOS, wxWidgets' Quit menu item ends the app without closing any window, and quitting from the Dock or
        // logging out asks only the first window. Asking every window gives each one its unsaved-changes prompt.
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { _closeAllWindows(); }, wxID_EXIT);
        Bind(wxEVT_QUERY_END_SESSION,
             [this](wxCloseEvent& event)
             {
                 if(!_closeAllWindows())
                 {
                     event.Veto();
                 }
             });

        Bind(
            wxEVT_MENU,
            [this](wxCommandEvent&)
            {
                EditorFrame* frame = _findFrontFrame();
                if(frame != nullptr)
                {
                    _settingsWindow->open(*frame);
                }
            },
            wxID_PREFERENCES);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { _showAbout(); }, wxID_ABOUT);

        // The editor windows enable these and leave the rest to the app, which keeps the page set up for them all.
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { _setUpPage(); }, wxID_PRINT_SETUP);
        Bind(
            wxEVT_MENU,
            [this](wxCommandEvent&)
            {
                EditorFrame* frame = _findFrontFrame();
                if(frame != nullptr)
                {
                    frame->print(*_pageSetup);
                }
            },
            wxID_PRINT);
        Bind(
            wxEVT_MENU,
            [this](wxCommandEvent&)
            {
                EditorFrame* frame = _findFrontFrame();
                if(frame != nullptr)
                {
                    frame->showPrintPreview(*_pageSetup);
                }
            },
            wxID_PREVIEW);

        // The editor windows send these up as their documents change.
        _sessionKeeper = std::make_unique<SessionKeeper>(dataFolder);
        Bind(EVT_SAVE_SESSION, [this](wxCommandEvent&) { _sessionKeeper->save(); });
        Bind(EVT_SAVE_SESSION_FOR_QUIT, [this](wxCommandEvent& event) { event.SetInt(_saveSessionForQuit() ? 1 : 0); });
        Bind(EVT_SAVE_SESSION_SOON, [this](wxCommandEvent&) { _sessionKeeper->saveSoon(); });

        _updates = std::make_unique<UpdateManager>(dataFolder, *wxConfig::Get(), [this](const UpdateStatusModel& status)
                                                   { _onUpdateStatusChanged(status); });
        Bind(EVT_CHECK_FOR_UPDATES,
             [this](wxCommandEvent& event)
             {
                 auto* frame = dynamic_cast<EditorFrame*>(event.GetEventObject());
                 if(frame != nullptr)
                 {
                     _checkForUpdates(*frame);
                 }
             });

        // Restarting goes through quitting, so unsaved documents wait in the session as they do for Quit, and a window
        // kept open keeps padish running.
        Bind(EVT_RESTART_TO_UPDATE,
             [this](wxCommandEvent& event)
             {
                 if(!_updates->canApplyUpdate())
                 {
                     DialogUtil::showError(dynamic_cast<wxWindow*>(event.GetEventObject()),
                                           L"Padish can’t update while another copy of it is running.",
                                           "Close the other Padish windows, then choose Restart again.");
                     return;
                 }
                 _restarting = true;
                 if(!_closeAllWindows())
                 {
                     _restarting = false;
                 }
             });

        EditorFrame* frame = _sessionKeeper->restore(SettingsManager::load(*wxConfig::Get()).restoreSession);
        if(frame == nullptr)
        {
            // Top-level windows have no parent to delete them; wxWidgets deletes them itself after they close.
            frame = new EditorFrame();
            frame->Show();
        }

        for(int index = 1; index < argc; ++index)
        {
            frame->openFile(argv[index]);
        }
        return true;
    }

    int OnExit() override
    {
        // The session's config writes its file again as it goes, and logs when it can't.
        const wxLogNull noLog;
        _sessionKeeper.reset();

        // Velopack's updater waits for padish to end, then applies the downloaded update, unless another copy of padish
        // is running.
        _updates->applyUpdate(_restarting);
        _updates.reset();
        return wxApp::OnExit();
    }

#ifdef __WXOSX__
    // Files opened from Finder, with Open With, or by dropping them on padish's icon. At launch these arrive after
    // OnInit(), so the first file goes into the empty window it made.
    void MacOpenFiles(const wxArrayString& paths) override
    {
        EditorFrame* frame = _findFrontFrame();
        if(frame == nullptr)
        {
            // Top-level windows have no parent to delete them; wxWidgets deletes them itself after they close.
            frame = new EditorFrame();
            frame->Show();
        }

        for(const wxString& path : paths)
        {
            frame->openFile(path);
        }
    }
#endif

private:
    // Created in OnInit(), once padish knows whether the system lets it choose an appearance.
    std::unique_ptr<SettingsWindow> _settingsWindow;

    // The paper, orientation, margins and printer, kept until padish quits. Created in OnInit(), once wxWidgets has
    // its list of paper sizes.
    std::unique_ptr<wxPageSetupDialogData> _pageSetup;

    // Created in OnInit(), once wxWidgets can make its timer.
    std::unique_ptr<SessionKeeper> _sessionKeeper;
    std::unique_ptr<UpdateManager> _updates;

    // The window showing a check the user asked for, and then the update it finds.
    wxWeakRef<EditorFrame> _updateFrame;

    // Set by Restart in the update notice, for OnExit().
    bool _restarting = false;

    void _checkForUpdates(EditorFrame& frame)
    {
        _updateFrame = &frame;
        _updates->checkForUpdates();
        frame.showUpdateStatus(_updates->getStatus());
    }

    // An automatic check stays out of sight until it has an update ready.
    void _onUpdateStatusChanged(const UpdateStatusModel& status)
    {
        if(std::holds_alternative<UpdateStatus::Ready>(status))
        {
            EditorFrame* frame = _updateFrame != nullptr ? _updateFrame.get() : _findFrontFrame();
            if(frame != nullptr)
            {
                frame->showUpdateStatus(status);
            }
            return;
        }

        if(_updateFrame != nullptr)
        {
            _updateFrame->refreshUpdateStatus(status);
        }

        // The check the user asked for is over, so later automatic ones stay out of sight.
        if(std::holds_alternative<UpdateStatus::UpToDate>(status) ||
           std::holds_alternative<UpdateStatus::Failed>(status))
        {
            _updateFrame = nullptr;
        }
    }

    // Unless Restore Session is No Documents, unsaved changes wait in the session instead of being asked about, and the
    // windows close without asking. False when they have to ask.
    bool _saveSessionForQuit()
    {
        const RestoreSession choice = SettingsManager::load(*wxConfig::Get()).restoreSession;
        return choice != RestoreSession::NO_DOCUMENTS && _sessionKeeper->saveForQuit();
    }

    // Stops at the first window the user keeps open. Returns false if any window stayed open.
    bool _closeAllWindows()
    {
        if(_saveSessionForQuit())
        {
            for(EditorFrame* frame = _findOpenFrame(); frame != nullptr; frame = _findOpenFrame())
            {
                frame->Close(true);
            }
            return true;
        }

        // An unsaved-changes prompt runs a modal event loop, which can delete windows closed before it, find dialogs
        // included. So the list is searched again for each window instead of copied once.
        for(EditorFrame* frame = _findOpenFrame(); frame != nullptr; frame = _findOpenFrame())
        {
            if(!frame->Close())
            {
                return false;
            }
        }
        return true;
    }

    void _setUpPage()
    {
        wxPageSetupDialog dialog(_findFrontFrame(), _pageSetup.get());
        if(dialog.ShowModal() == wxID_OK)
        {
            *_pageSetup = dialog.GetPageSetupDialogData();
        }
    }

    // macOS's own About panel shows only a name, version, copyright and description, the description in a scrolling
    // view, and wxWidgets uses it only for info with nothing more. So there the licences are the description, and the
    // project's page is in the Help menu alone. Elsewhere a licence gets a view of its own: GTK's About box has a
    // License button, and wxWidgets' own dialog, which Windows gets, a collapsible pane. Both show the page as a link.
    void _showAbout() const
    {
        wxAboutDialogInfo info;
        info.SetName(GetAppDisplayName());
        info.SetVersion(AppUtil::getVersion());
        info.SetCopyright(AppUtil::getCopyright());
#ifdef __WXOSX__
        info.SetDescription(AppUtil::getLicences());
#else
        info.SetLicence(AppUtil::getLicences());
        info.SetWebSite(AppUtil::getHomepage());
#endif
        wxAboutBox(info, _findFrontFrame());
    }

    // A frame that already closed stays in wxTopLevelWindows until the next idle event.
    EditorFrame* _findOpenFrame() const
    {
        for(wxWindow* window : wxTopLevelWindows)
        {
            auto* frame = dynamic_cast<EditorFrame*>(window);
            if(frame != nullptr && !IsScheduledForDestruction(frame))
            {
                return frame;
            }
        }
        return nullptr;
    }

    // The window the user is working in: the active one, or the one whose find dialog is active. When neither, as
    // under macOS's About panel or with padish in the background, the one active most recently.
    static EditorFrame* _findFrontFrame()
    {
        const std::vector<EditorFrame*> frames = EditorFrame::listFramesByActivation();
        for(EditorFrame* frame : frames)
        {
            if(frame->isInFront())
            {
                return frame;
            }
        }
        return frames.empty() ? nullptr : frames.front();
    }
};

wxIMPLEMENT_APP_NO_MAIN(PadishApp);

// What wxIMPLEMENT_APP would define, with Velopack's hooks first: its installer and updater start padish to run them,
// before any window or lock exists.
#ifdef __WXMSW__
extern "C" int WINAPI WinMain(HINSTANCE instance, HINSTANCE previousInstance, wxCmdLineArgType commandLine,
                              int showCommand)
{
    UpdateManager::runStartupHooks();
    wxDISABLE_DEBUG_SUPPORT();
    return wxEntry(instance, previousInstance, commandLine, showCommand);
}
#else
int main(int argc, char** argv)
{
    UpdateManager::runStartupHooks();
    wxDISABLE_DEBUG_SUPPORT();
    return wxEntry(argc, argv);
}
#endif

//----------------------------------------------------------------------------------------------------------------------
