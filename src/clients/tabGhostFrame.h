//----------------------------------------------------------------------------------------------------------------------
// Tab Ghost Frame
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/aui/auibook.h>
#include <wx/bitmap.h>
#include <wx/frame.h>

//----------------------------------------------------------------------------------------------------------------------

// A translucent picture of a tab that follows the pointer while the tab is dragged. It's a child of the notebook's
// window.
class TabGhostFrame : public wxFrame
{
public:
    TabGhostFrame(wxAuiNotebook* notebook, size_t page);

    // Places the ghost just below and to the right of the pointer, never under it: when a tab is dropped,
    // wxAuiNotebook looks for a tab bar under the pointer, and would find the ghost instead.
    void follow(const wxPoint& pointer);

private:
    wxBitmap _image;
};

//----------------------------------------------------------------------------------------------------------------------
