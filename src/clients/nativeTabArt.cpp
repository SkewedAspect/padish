//----------------------------------------------------------------------------------------------------------------------
// Native Tab Art
//----------------------------------------------------------------------------------------------------------------------

#include <wx/aui/auibook.h>

// Clients
#include "clients/nativeTabArt.h"

#if !wxCHECK_VERSION(3, 3, 0)

//----------------------------------------------------------------------------------------------------------------------

namespace
{

bool isTabBarHidden(wxWindow* notebook)
{
    const auto* auiNotebook = dynamic_cast<wxAuiNotebook*>(notebook);
    return auiNotebook != nullptr && auiNotebook->GetTabCtrlHeight() == 0;
}

} // namespace

//----------------------------------------------------------------------------------------------------------------------

wxAuiTabArt* NativeTabArt::Clone()
{
    return new NativeTabArt(*this);
}

// wxAuiManager passes the notebook itself.
void NativeTabArt::DrawBorder(wxDC& dc, wxWindow* wnd, const wxRect& rect)
{
    if(isTabBarHidden(wnd))
    {
        wxAuiGenericTabArt::DrawBorder(dc, wnd, rect);
        return;
    }
    wxAuiDefaultTabArt::DrawBorder(dc, wnd, rect);
}

// The notebook passes one of its pages, which are its children.
int NativeTabArt::GetAdditionalBorderSpace(wxWindow* wnd)
{
    if(isTabBarHidden(wnd->GetParent()))
    {
        return wxAuiGenericTabArt::GetAdditionalBorderSpace(wnd);
    }
    return wxAuiDefaultTabArt::GetAdditionalBorderSpace(wnd);
}

#endif

//----------------------------------------------------------------------------------------------------------------------
