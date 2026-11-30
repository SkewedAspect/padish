//----------------------------------------------------------------------------------------------------------------------
// App Icon
//----------------------------------------------------------------------------------------------------------------------

#include <initializer_list>
#include <wx/bmpbndl.h>

// Clients
#include "clients/appIcon.h"

// Generated
#include "appIconSVG.h"

//----------------------------------------------------------------------------------------------------------------------

wxIconBundle AppIcon::load()
{
    const wxBitmapBundle svg = wxBitmapBundle::FromSVG(APP_ICON_SVG, sizeof(APP_ICON_SVG), wxSize(32, 32));

    wxIconBundle icons;
    for(const int size : { 16, 24, 32, 48, 64, 128, 256 })
    {
        icons.AddIcon(svg.GetIcon(wxSize(size, size)));
    }
    return icons;
}

//----------------------------------------------------------------------------------------------------------------------
