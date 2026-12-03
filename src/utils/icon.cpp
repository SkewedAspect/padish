//----------------------------------------------------------------------------------------------------------------------
// Icon Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <cstddef>
#include <wx/arrstr.h>
#include <wx/string.h>

// Utils
#include "utils/icon.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// Widens an SVG's viewBox into a square around its middle, so the picture takes the given share of the image's side,
// centred. Without a viewBox of four numbers the SVG is left as it is.
void padViewBox(wxString& svg, double share)
{
    const wxString key = "viewBox=\"";
    const int keyStart = svg.Find(key);
    if(keyStart == wxNOT_FOUND)
    {
        return;
    }
    const std::size_t valueStart = static_cast<std::size_t>(keyStart) + key.length();
    const std::size_t valueEnd = svg.find('"', valueStart);
    if(valueEnd == wxString::npos)
    {
        return;
    }

    const wxArrayString numbers = wxSplit(svg.substr(valueStart, valueEnd - valueStart), ' ');
    std::array<double, 4> box{};
    if(numbers.size() != box.size())
    {
        return;
    }
    for(std::size_t index = 0; index < box.size(); ++index)
    {
        if(!numbers[index].ToCDouble(&box.at(index)))
        {
            return;
        }
    }

    const auto [left, top, width, height] = box;
    const double side = std::max(width, height) / share;
    svg.replace(valueStart, valueEnd - valueStart,
                wxString::FromCDouble(left + ((width - side) / 2)) + " " +
                    wxString::FromCDouble(top + ((height - side) / 2)) + " " + wxString::FromCDouble(side) + " " +
                    wxString::FromCDouble(side));
}
}

//----------------------------------------------------------------------------------------------------------------------

// currentColor is the text colour of the HTML around an SVG, which a bitmap doesn't have. wxWidgets 3.3 writes a
// see-through colour with its alpha in eight digits, so the colour goes in as six and the alpha as an opacity.
wxBitmapBundle IconUtil::fromSVG(const char* iconSVG, const wxColour& colour, int side, double share)
{
    const wxColour opaque(colour.Red(), colour.Green(), colour.Blue());
    wxString fill = wxString::Format(R"(fill="%s")", opaque.GetAsString(wxC2S_HTML_SYNTAX));
    if(colour.Alpha() != wxALPHA_OPAQUE)
    {
        fill += wxString::Format(R"( fill-opacity="%s")", wxString::FromCDouble(colour.Alpha() / 255.0));
    }

    wxString svg = wxString::FromUTF8(iconSVG);
    svg.Replace(R"(fill="currentColor")", fill);
    padViewBox(svg, share);
    return wxBitmapBundle::FromSVG(svg.utf8_str().data(), wxSize(side, side));
}

//----------------------------------------------------------------------------------------------------------------------
