//----------------------------------------------------------------------------------------------------------------------
// App Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <wx/toplevel.h>

#ifdef __WXOSX__
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#ifdef __WXMSW__
#include <wx/msw/wrapwin.h>
#endif

// Utils
#include "utils/app.h"

//----------------------------------------------------------------------------------------------------------------------

#ifdef __WXOSX__
namespace
{
// NSEventTypeKeyDown.
constexpr unsigned long KEY_DOWN_EVENT = 10;

// NSUpArrowFunctionKey to NSModeSwitchFunctionKey.
constexpr wxUniChar::value_type FIRST_FUNCTION_KEY = 0xF700;
constexpr wxUniChar::value_type LAST_FUNCTION_KEY = 0xF747;

// objc_msgSend has to be cast to the method's own signature before it's called, so each signature sent below gets its
// own function: [receiver selector] for one that returns an object, a number or UTF-8, and [receiver selector:argument]
// for one that takes an object and returns nothing.
id sendForObject(id receiver, const char* selector)
{
    using Send = id (*)(id, SEL);
    return reinterpret_cast<Send>(objc_msgSend)(receiver, sel_registerName(selector));
}

unsigned long sendForNumber(id receiver, const char* selector)
{
    using Send = unsigned long (*)(id, SEL);
    return reinterpret_cast<Send>(objc_msgSend)(receiver, sel_registerName(selector));
}

const char* sendForUTF8(id receiver, const char* selector)
{
    using Send = const char* (*)(id, SEL);
    return reinterpret_cast<Send>(objc_msgSend)(receiver, sel_registerName(selector));
}

void sendWithObject(id receiver, const char* selector, id argument)
{
    using Send = void (*)(id, SEL, id);
    reinterpret_cast<Send>(objc_msgSend)(receiver, sel_registerName(selector), argument);
}

// NSApp. A class is an object to send to as well, which objc's headers type apart from id.
id getSharedApplication()
{
    using Send = id (*)(Class, SEL);
    return reinterpret_cast<Send>(objc_msgSend)(objc_getClass("NSApplication"), sel_registerName("sharedApplication"));
}

// wxWidgets' Appearance::System gives the app, by name, the appearance in use at the time, so padish would stay light
// or dark when the system changes. AppKit follows the system only when the app has no appearance of its own, which is
// [NSApp setAppearance:nil].
void followSystemAppearance()
{
    sendWithObject(getSharedApplication(), "setAppearance:", nil);
}
}
#endif

//----------------------------------------------------------------------------------------------------------------------

// wxWidgets 3.3 turns tabbing off in its app delegate's applicationWillFinishLaunching:, which AppKit doesn't call for
// padish, so tabbing stays on (wxWidgets issue #26938).
void AppUtil::disableWindowTabbing([[maybe_unused]] wxApp& app)
{
#ifdef __WXOSX__
    app.OSXEnableAutomaticTabbing(false);
#endif
}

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

// Windows looks for a DLL loaded by name in its own folders first, then in the current folder. wxWidgets loads
// shcore.dll by name, which Windows 7 and XP don't have, so a shcore.dll beside the document would run as padish.
// SetDllDirectoryW(L"") takes only the current folder out of the search, so DLLs that other software loads into padish,
// such as shell extensions in the file dialogs, still find theirs. XP before SP1 doesn't have it, so it's looked up.
void AppUtil::limitLibrarySearch()
{
#ifdef __WXMSW__
    const HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    const FARPROC address = kernel == nullptr ? nullptr : GetProcAddress(kernel, "SetDllDirectoryW");
    if(address != nullptr)
    {
        // GetProcAddress() returns every function as the same type, so it's cast to its own. Going through void (*)()
        // tells the compiler the cast between function types is meant.
        using SetDllDirectory = BOOL(WINAPI*)(LPCWSTR);
        reinterpret_cast<SetDllDirectory>(reinterpret_cast<void (*)()>(address))(L"");
    }
#endif
}

wxString AppUtil::readPrivateUseKeyText()
{
#ifdef __WXOSX__
    id event = sendForObject(getSharedApplication(), "currentEvent");
    if(event == nil || sendForNumber(event, "type") != KEY_DOWN_EVENT)
    {
        return {};
    }
    id characters = sendForObject(event, "characters");
    if(characters == nil)
    {
        return {};
    }

    wxString text = wxString::FromUTF8(sendForUTF8(characters, "UTF8String"));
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
    id window = sendForObject(getSharedApplication(), "keyWindow");
    if(window != nil)
    {
        sendWithObject(window, "performClose:", nil);
    }
#endif
}

//----------------------------------------------------------------------------------------------------------------------
