//----------------------------------------------------------------------------------------------------------------------
// Tab Ghost Frame
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <wx/dc.h>
#include <wx/dcclient.h>
#include <wx/dcmemory.h>
#include <wx/utils.h>

// Clients
#include "clients/tabGhostFrame.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{

// Draws the tab as the tab bar does, selected and with its close button, on a piece of the bar's background. The tab
// bar draws with copies of the notebook's art provider, so they share its flags and fonts.
wxBitmap drawTab(wxAuiNotebook* notebook, size_t index)
{
    wxAuiTabArt* art = notebook->GetArtProvider();

#if wxCHECK_VERSION(3, 3, 0)
    wxAuiTabContainerButton closeButton;
    closeButton.id = wxAUI_BUTTON_CLOSE;
    closeButton.curState = wxAUI_BUTTON_STATE_NORMAL;
    closeButton.location = wxRIGHT;

    wxAuiNotebookPage page;
    page.caption = notebook->GetPageText(index);
    page.active = true;
    page.buttons.push_back(closeButton);

    wxInfoDC measuringDC(notebook);
    const wxSize tabSize = art->GetPageTabSize(measuringDC, notebook, page);

    // The tab bar gives each tab the bar's full height, and the generic style draws its tabs against the bottom of it.
    const wxRect rect(0, 0, tabSize.GetWidth(), std::max(tabSize.GetHeight(), notebook->GetTabCtrlHeight()));

    wxBitmap image;
    image.CreateWithLogicalSize(rect.GetSize(), notebook->GetDPIScaleFactor());
    {
        wxMemoryDC dc(image);
        art->DrawBackground(dc, notebook, rect);
        art->DrawPageTab(dc, notebook, page, rect);
    }
#else
    // wxWidgets 3.2's tab art takes the close button's state instead of reading the page's buttons, and reports where
    // it drew through the out parameters.
    wxAuiNotebookPage page;
    page.caption = notebook->GetPageText(index);
    page.active = true;

    wxClientDC measuringDC(notebook);
    int extent = 0;
    const wxSize tabSize =
        art->GetTabSize(measuringDC, notebook, page.caption, page.bitmap, true, wxAUI_BUTTON_STATE_NORMAL, &extent);

    const wxRect rect(0, 0, tabSize.GetWidth(), std::max(tabSize.GetHeight(), notebook->GetTabCtrlHeight()));

    // 3.2 has no CreateWithLogicalSize(). With the content scale factor, which is 1 on Windows, where logical pixels
    // are physical ones, the DIP size is the logical size.
    wxBitmap image;
    image.CreateWithDIPSize(rect.GetSize(), notebook->GetContentScaleFactor());
    {
        wxMemoryDC dc(image);
        art->DrawBackground(dc, notebook, rect);
        wxRect tabRect;
        wxRect buttonRect;
        art->DrawTab(dc, notebook, page, rect, wxAUI_BUTTON_STATE_NORMAL, &tabRect, &buttonRect, &extent);
    }
#endif
    return image;
}

} // namespace

//----------------------------------------------------------------------------------------------------------------------

// wxBORDER_NONE is a constant of a plain enum, which is signed, so the styles are combined as unsigned bits.
TabGhostFrame::TabGhostFrame(wxAuiNotebook* notebook, size_t page)
    : wxFrame(wxGetTopLevelParent(notebook), wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
              static_cast<long>(static_cast<unsigned int>(wxBORDER_NONE) | wxFRAME_NO_TASKBAR | wxFRAME_TOOL_WINDOW |
                                wxSTAY_ON_TOP)),
      _image(drawTab(notebook, page))
{
    SetClientSize(_image.GetLogicalSize());
    SetTransparent(200);

    Bind(wxEVT_PAINT,
         [this](wxPaintEvent&)
         {
             wxPaintDC dc(this);
             dc.DrawBitmap(_image, 0, 0);
         });

    // wxAuiNotebook sends no public event when a drag is cancelled, so the ghost also hides itself once the mouse
    // button is up.
    Bind(wxEVT_IDLE,
         [this](wxIdleEvent& event)
         {
             if(IsShown() && !wxGetMouseState().LeftIsDown())
             {
                 Hide();
             }
             event.Skip();
         });
}

void TabGhostFrame::follow(const wxPoint& pointer)
{
    Move(pointer + FromDIP(wxPoint(8, 8)));
    if(!IsShown())
    {
        ShowWithoutActivating();
    }
}

//----------------------------------------------------------------------------------------------------------------------
