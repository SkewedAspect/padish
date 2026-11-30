//----------------------------------------------------------------------------------------------------------------------
// Colour Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <wx/bitmap.h>
#include <wx/brush.h>
#include <wx/dcmemory.h>
#include <wx/image.h>
#include <wx/pen.h>

// Utils
#include "utils/colour.h"

//----------------------------------------------------------------------------------------------------------------------

// On macOS, wxColour's Red(), Green() and Blue() read a system colour in the Generic RGB colour space, while wxWidgets
// draws plain values as sRGB, so the values it returns draw darker than the system colour does: the dark-mode text
// background reads as 23 and draws as 30. Drawing the colour into a one-pixel bitmap lets the system convert it, and
// mix in its transparency, and the pixel holds the values that draw the same.
wxColour ColourUtil::toOpaqueRGB(const wxColour& colour, const wxColour& background)
{
    wxBitmap pixel(1, 1, 24);
    {
        wxMemoryDC dc(pixel);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(background));
        dc.DrawRectangle(0, 0, 1, 1);
        dc.SetBrush(wxBrush(colour));
        dc.DrawRectangle(0, 0, 1, 1);
    }

    // The bitmap can only be read once the memory DC has let go of it.
    const wxImage image = pixel.ConvertToImage();
    return { image.GetRed(0, 0), image.GetGreen(0, 0), image.GetBlue(0, 0) };
}

//----------------------------------------------------------------------------------------------------------------------
