//----------------------------------------------------------------------------------------------------------------------
// Native Tab Art
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/aui/auibook.h>
#include <wx/version.h>

#if !wxCHECK_VERSION(3, 3, 0)

//----------------------------------------------------------------------------------------------------------------------

// wxWidgets 3.2's tab art, with its page border fixed for a hidden tab bar. The themed Windows art draws the border a
// tab's height down and insets the page even when the tab bar's height is 0, so with the bar hidden this draws the
// generic border instead. 3.3's flat tab art doesn't need it.
class NativeTabArt : public wxAuiDefaultTabArt
{
public:
    wxAuiTabArt* Clone() override;
    void DrawBorder(wxDC& dc, wxWindow* wnd, const wxRect& rect) override;
    int GetAdditionalBorderSpace(wxWindow* wnd) override;
};

#endif

//----------------------------------------------------------------------------------------------------------------------
