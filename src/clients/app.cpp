//----------------------------------------------------------------------------------------------------------------------
// Application
//----------------------------------------------------------------------------------------------------------------------

#include <clocale>
#include <memory>
#include <variant>
#include <vector>
#include <wx/aboutdlg.h>
#include <wx/config.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/printdlg.h>

// Clients
#include "clients/app.h"
#include "clients/appInfo.h"
#include "clients/appSettings.h"
#include "clients/sessionKeeper.h"
#include "clients/settingsWindow.h"
#include "clients/windowRegistry.h"

// Managers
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

EditorFrame* findOpenFrame()
{
    const std::vector<EditorFrame*> frames = WindowRegistry::listFrames();
    return frames.empty() ? nullptr : frames.front();
}
}

//----------------------------------------------------------------------------------------------------------------------

PadishApp::PadishApp() = default;

PadishApp::~PadishApp() = default;

bool PadishApp::OnInit()
{
    // wxWidgets reports a file or config it can't read or write to its log, which a GUI app shows in a dialog of its
    // own, and logging can change the system's error code before padish reads it. padish tells the user what went
    // wrong itself, so the log is off. This turns it off for the main thread, and padish's other thread only runs
    // Velopack.
    wxLog::EnableLogging(false);

    // wxWidgets takes the app name from the executable, which is Padish in the Mac bundle, and builds the settings
    // folder's path from it. Once the name is set, wxWidgets also stops capitalising it for the menus.
    SetAppName("padish");
    SetAppDisplayName("Padish");
    AppUtil::disableWindowTabbing(*this);
    FontUtil::addBundledFonts();

    // wxFileName::ResolveLink() decodes symlink targets with the C library's character locale, which is ASCII until
    // set. An app launched from Finder has no LANG to set it from, and wxGTK stops GTK from setting it. File names are
    // UTF-8 on macOS, and on Linux by convention. C.UTF-8 is a locale name both macOS and glibc accept.
    std::setlocale(LC_CTYPE, "C.UTF-8");

    // wxWidgets' default settings file on macOS is ~/Library/Preferences/padish Preferences, a Classic Mac OS name in a
    // folder macOS keeps for preference lists named by bundle ID. wxWidgets creates the folder when it first saves.
    const wxString dataFolder = AppInfo::getDataFolder();
    const wxFileName settingsPath(dataFolder, "settings.ini");
    wxConfigBase::Set(std::make_unique<SettingsResourceAccess>(settingsPath.GetFullPath()).release());

    // Before the first window, which would otherwise show the system's appearance first.
    const bool canChooseAppearance = AppUtil::applyAppearance(*this, AppSettings::load().appearance);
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
            EditorFrame* frame = WindowRegistry::findFrontFrame();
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
            EditorFrame* frame = WindowRegistry::findFrontFrame();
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
            EditorFrame* frame = WindowRegistry::findFrontFrame();
            if(frame != nullptr)
            {
                frame->showPrintPreview(*_pageSetup);
            }
        },
        wxID_PREVIEW);

    // The editor windows send these up as their documents change.
    _sessionKeeper = std::make_unique<SessionKeeper>(AppInfo::getSessionFolder());
    Bind(EVT_SAVE_SESSION, [this](wxCommandEvent&) { _sessionKeeper->save(); });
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

    // Restarting goes through quitting, so unsaved documents wait in the session as they do for Quit, and a window kept
    // open keeps padish running.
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

    EditorFrame* frame = _sessionKeeper->restore(AppSettings::load().restoreSession);
    if(frame == nullptr)
    {
        frame = new EditorFrame();
        frame->Show();
    }

    for(int index = 1; index < argc; ++index)
    {
        frame->openFile(argv[index]);
    }
    return true;
}

int PadishApp::OnExit()
{
    _sessionKeeper.reset();

    // Velopack's updater waits for padish to end, then applies the downloaded update, unless another copy of padish is
    // running.
    _updates->applyUpdate(_restarting);
    _updates.reset();
    return wxApp::OnExit();
}

#ifdef __WXOSX__
void PadishApp::MacOpenFiles(const wxArrayString& paths)
{
    EditorFrame* frame = WindowRegistry::findFrontFrame();
    if(frame == nullptr)
    {
        frame = new EditorFrame();
        frame->Show();
    }

    for(const wxString& path : paths)
    {
        frame->openFile(path);
    }
}
#endif

bool PadishApp::saveSessionForQuit()
{
    const RestoreSession choice = AppSettings::load().restoreSession;
    return choice != RestoreSession::NO_DOCUMENTS && _sessionKeeper->saveForQuit();
}

void PadishApp::_checkForUpdates(EditorFrame& frame)
{
    _updateFrame = &frame;
    _updates->checkForUpdates();
    frame.showUpdateStatus(_updates->getStatus());
}

// An automatic check stays out of sight until it has an update ready.
void PadishApp::_onUpdateStatusChanged(const UpdateStatusModel& status)
{
    if(std::holds_alternative<UpdateStatus::Ready>(status))
    {
        EditorFrame* frame = _updateFrame != nullptr ? _updateFrame.get() : WindowRegistry::findFrontFrame();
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
    if(std::holds_alternative<UpdateStatus::UpToDate>(status) || std::holds_alternative<UpdateStatus::Failed>(status))
    {
        _updateFrame = nullptr;
    }
}

// Stops at the first window the user keeps open. Returns false if any window stayed open.
bool PadishApp::_closeAllWindows()
{
    if(saveSessionForQuit())
    {
        for(EditorFrame* frame = findOpenFrame(); frame != nullptr; frame = findOpenFrame())
        {
            frame->Close(true);
        }
        return true;
    }

    // An unsaved-changes prompt runs a modal event loop, which can delete windows closed before it, find dialogs
    // included. So the list is searched again for each window instead of copied once.
    for(EditorFrame* frame = findOpenFrame(); frame != nullptr; frame = findOpenFrame())
    {
        if(!frame->Close())
        {
            return false;
        }
    }
    return true;
}

void PadishApp::_setUpPage()
{
    wxPageSetupDialog dialog(WindowRegistry::findFrontFrame(), _pageSetup.get());
    if(dialog.ShowModal() == wxID_OK)
    {
        *_pageSetup = dialog.GetPageSetupDialogData();
    }
}

// macOS's own About panel shows only a name, version, copyright and description, the description in a scrolling view,
// and wxWidgets uses it only for info with nothing more. So there the licences are the description, and the project's
// page is in the Help menu alone. Elsewhere a licence gets a view of its own: GTK's About box has a License button, and
// wxWidgets' own dialog, which Windows gets, a collapsible pane. Both show the page as a link.
void PadishApp::_showAbout() const
{
    wxAboutDialogInfo info;
    info.SetName(GetAppDisplayName());
    info.SetVersion(AppInfo::getVersion());
    info.SetCopyright(AppInfo::getCopyright());
#ifdef __WXOSX__
    info.SetDescription(AppInfo::getLicences());
#else
    info.SetLicence(AppInfo::getLicences());
    info.SetWebSite(AppInfo::getHomepage());
#endif
    wxAboutBox(info, WindowRegistry::findFrontFrame());
}

//----------------------------------------------------------------------------------------------------------------------

wxIMPLEMENT_APP_NO_MAIN(PadishApp);

// What wxIMPLEMENT_APP would define, with Velopack's hooks first: its installer and updater start padish to run them,
// before any window or lock exists. On Windows, the DLL search is limited before either.
#ifdef __WXMSW__
extern "C" int WINAPI WinMain(HINSTANCE instance, HINSTANCE previousInstance, wxCmdLineArgType commandLine,
                              int showCommand)
{
    AppUtil::limitLibrarySearch();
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
