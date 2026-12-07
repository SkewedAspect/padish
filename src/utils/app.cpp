//----------------------------------------------------------------------------------------------------------------------
// App Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <wx/stdpaths.h>
#include <wx/toplevel.h>
#include <wx/utils.h>
#include <wx/version.h>

#ifdef __WXOSX__
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#ifdef __WXMSW__
#include <wx/msw/wrapwin.h>
#endif

// Utils
#include "utils/app.h"
#include "utils/url.h"

// Generated
#include "about.h"

//----------------------------------------------------------------------------------------------------------------------

// wxWidgets 3.3 turns tabbing off in its app delegate's applicationWillFinishLaunching:, which AppKit doesn't call for
// padish, so tabbing stays on (wxWidgets issue #26938).
void AppUtil::disableWindowTabbing([[maybe_unused]] wxApp& app)
{
#ifdef __WXOSX__
    app.OSXEnableAutomaticTabbing(false);
#endif
}

#ifdef __WXOSX__
namespace
{
// NSEventTypeKeyDown.
constexpr unsigned long KEY_DOWN_EVENT = 10;

// NSUpArrowFunctionKey to NSModeSwitchFunctionKey.
constexpr wxUniChar::value_type FIRST_FUNCTION_KEY = 0xF700;
constexpr wxUniChar::value_type LAST_FUNCTION_KEY = 0xF747;

// wxWidgets' Appearance::System gives the app, by name, the appearance in use at the time, so padish would stay light
// or dark when the system changes. AppKit follows the system only when the app has no appearance of its own, which is
// [NSApp setAppearance:nil].
void followSystemAppearance()
{
    // objc_msgSend has to be cast to the method's own signature before it's called.
    using SendToClass = id (*)(Class, SEL);
    using SendObject = void (*)(id, SEL, id);
    reinterpret_cast<SendObject>(objc_msgSend)(
        reinterpret_cast<SendToClass>(objc_msgSend)(objc_getClass("NSApplication"),
                                                    sel_registerName("sharedApplication")),
        sel_registerName("setAppearance:"), nil);
}
}
#endif

bool AppUtil::applyAppearance([[maybe_unused]] wxApp& app, [[maybe_unused]] AppAppearance appearance)
{
#if wxCHECK_VERSION(3, 3, 0)
#ifdef __WXOSX__
    if(appearance == AppAppearance::SYSTEM)
    {
        followSystemAppearance();
        return true;
    }
#endif

    wxApp::Appearance choice = wxApp::Appearance::System;
    switch(appearance)
    {
        case AppAppearance::SYSTEM:
            choice = wxApp::Appearance::System;
            break;
        case AppAppearance::LIGHT:
            choice = wxApp::Appearance::Light;
            break;
        case AppAppearance::DARK:
            choice = wxApp::Appearance::Dark;
            break;
    }
    const bool applied = app.SetAppearance(choice) == wxApp::AppearanceResult::Ok;

#ifdef __WXMSW__
    // wxWidgets tells only the app's top window. macOS and GTK tell every window themselves.
    for(wxWindow* window : wxTopLevelWindows)
    {
        if(applied && window != app.GetTopWindow())
        {
            ::SendMessage(window->GetHWND(), WM_SYSCOLORCHANGE, 0, 0);
        }
    }
#endif
    return applied;
#else
    return false;
#endif
}

wxString AppUtil::readPrivateUseKeyText()
{
#ifdef __WXOSX__
    using SendToClass = id (*)(Class, SEL);
    using SendForObject = id (*)(id, SEL);
    using SendForNumber = unsigned long (*)(id, SEL);
    using SendForUTF8 = const char* (*)(id, SEL);

    id app = reinterpret_cast<SendToClass>(objc_msgSend)(objc_getClass("NSApplication"),
                                                         sel_registerName("sharedApplication"));
    id event = reinterpret_cast<SendForObject>(objc_msgSend)(app, sel_registerName("currentEvent"));
    if(event == nil || reinterpret_cast<SendForNumber>(objc_msgSend)(event, sel_registerName("type")) != KEY_DOWN_EVENT)
    {
        return {};
    }
    id characters = reinterpret_cast<SendForObject>(objc_msgSend)(event, sel_registerName("characters"));
    if(characters == nil)
    {
        return {};
    }

    wxString text =
        wxString::FromUTF8(reinterpret_cast<SendForUTF8>(objc_msgSend)(characters, sel_registerName("UTF8String")));
    for(const wxUniChar character : text)
    {
        if(character.GetValue() >= FIRST_FUNCTION_KEY && character.GetValue() <= LAST_FUNCTION_KEY)
        {
            return {};
        }
    }
    return text;
#else
    return {};
#endif
}

void AppUtil::closeKeyWindow()
{
#ifdef __WXOSX__
    using SendToClass = id (*)(Class, SEL);
    using SendForObject = id (*)(id, SEL);
    using SendWithObject = void (*)(id, SEL, id);

    id app = reinterpret_cast<SendToClass>(objc_msgSend)(objc_getClass("NSApplication"),
                                                         sel_registerName("sharedApplication"));
    id window = reinterpret_cast<SendForObject>(objc_msgSend)(app, sel_registerName("keyWindow"));
    if(window != nil)
    {
        reinterpret_cast<SendWithObject>(objc_msgSend)(window, sel_registerName("performClose:"), nil);
    }
#endif
}

wxString AppUtil::getDataFolder()
{
#ifdef __WXGTK__
    // wxWidgets' Unix data folder is ~/.padish whatever the file layout. Linux apps keep theirs in XDG_CONFIG_HOME
    // (~/.config unless set), which is wxWidgets' config folder in the XDG layout.
    wxStandardPaths& paths = wxStandardPaths::Get();
    paths.SetFileLayout(wxStandardPaths::FileLayout_XDG);
    return paths.GetUserConfigDir() + "/padish";
#else
    return wxStandardPaths::Get().GetUserDataDir();
#endif
}

wxString AppUtil::getVersion()
{
    return wxString::FromUTF8(PADISH_VERSION);
}

wxString AppUtil::getCopyright()
{
    return wxString::FromUTF8(PADISH_COPYRIGHT);
}

wxString AppUtil::getHomepage()
{
    return wxString::FromUTF8(PADISH_HOMEPAGE);
}

// version and system are the IDs of fields in .github/ISSUE_TEMPLATE/bug.yml.
wxString AppUtil::getBugReportUrl()
{
    const wxString system = wxGetOsDescription() + ", " + wxGetCpuArchitectureName() + ", " + wxVERSION_STRING;
    return getHomepage() + "/issues/new?template=bug.yml&version=" + UrlUtil::encodeQueryValue(getVersion()) +
           "&system=" + UrlUtil::encodeQueryValue(system);
}

wxString AppUtil::getLicences()
{
    return wxString::FromUTF8(PADISH_LICENCES);
}

//----------------------------------------------------------------------------------------------------------------------
