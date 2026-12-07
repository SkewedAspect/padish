//----------------------------------------------------------------------------------------------------------------------
// Print Preview Frame
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <utility>
#include <wx/anybutton.h>
#include <wx/display.h>
#include <wx/settings.h>

// Clients
#include "clients/printPreviewFrame.h"

// Utils
#include "utils/colour.h"
#include "utils/icon.h"
#include "utils/print.h"

// Generated
#include "builtInIcons.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
struct ButtonIcon
{
    int id;
    const char* iconSVG;
};

constexpr std::array BUTTON_ICONS{
    ButtonIcon{ wxID_PREVIEW_PRINT, PRINT_ICON_SVG },
    ButtonIcon{ wxID_PREVIEW_FIRST, ANGLES_LEFT_ICON_SVG },
    ButtonIcon{ wxID_PREVIEW_PREVIOUS, ANGLE_LEFT_ICON_SVG },
    ButtonIcon{ wxID_PREVIEW_NEXT, ANGLE_RIGHT_ICON_SVG },
    ButtonIcon{ wxID_PREVIEW_LAST, ANGLES_RIGHT_ICON_SVG },
    ButtonIcon{ wxID_PREVIEW_ZOOM_OUT, MAGNIFYING_GLASS_MINUS_ICON_SVG },
    ButtonIcon{ wxID_PREVIEW_ZOOM_IN, MAGNIFYING_GLASS_PLUS_ICON_SVG },
    ButtonIcon{ wxID_PREVIEW_CLOSE, XMARK_ICON_SVG },
};

// Under 20 DIPs, so macOS draws each as a push button the height of the Close button, and not a square around a bigger
// picture.
constexpr int ICON_SIZE = 16;
constexpr double ICON_SHARE = 13.0 / ICON_SIZE;
}

//----------------------------------------------------------------------------------------------------------------------

EditorPrintPreview::EditorPrintPreview(wxPrintout* previewPrintout, wxPrintout* printPrintout,
                                       wxPrintDialogData* printDialogData, wxPageSetupDialogData& pageSetup,
                                       wxString name)
    : wxPrintPreview(previewPrintout, printPrintout, printDialogData),
      _pageSetup(pageSetup),
      _name(std::move(name))
{
}

bool EditorPrintPreview::Print(bool interactive)
{
    wxPrintout* printout = GetPrintoutForPrinting();
    if(printout == nullptr)
    {
        return false;
    }
    wxPrinter printer(&GetPrintDialogData());
    return PrintUtil::print(GetFrame(), printer, *printout, _pageSetup, _name, interactive);
}

//----------------------------------------------------------------------------------------------------------------------

PrintPreviewFrame::PrintPreviewFrame(wxPrintPreviewBase* preview, wxWindow* parent, const wxString& title)
    : wxPreviewFrame(preview, parent, title)
{
    Bind(wxEVT_SYS_COLOUR_CHANGED,
         [this](wxSysColourChangedEvent& event)
         {
             event.Skip();
             _showIcons();
         });

    // Close Tab is out of use with the other windows, so its shortcut closes the preview, as Escape does.
    Bind(wxEVT_CHAR_HOOK,
         [this](wxKeyEvent& event)
         {
             if(event.GetModifiers() == wxMOD_CONTROL && event.GetKeyCode() == 'W')
             {
                 Close();
                 return;
             }
             event.Skip();
         });
}

void PrintPreviewFrame::Initialize()
{
    wxPreviewFrame::Initialize();

    wxSize size = GetSize();
    size.DecTo(wxDisplay(GetParent()).GetClientArea().GetSize());
    SetSize(size);
    CentreOnParent();
}

// wxWidgets sizes the window to the buttons after this, so they're the size of padish's icons from the start.
void PrintPreviewFrame::CreateControlBar()
{
    wxPreviewFrame::CreateControlBar();
    _showIcons();

    // GTK themes pad a button with only a picture less than one with a label, so the picture buttons are made as tall
    // as Close, and at least as wide.
    const wxWindow* closeButton = GetControlBar()->FindWindow(wxID_PREVIEW_CLOSE);
    if(closeButton == nullptr)
    {
        return;
    }
    const int height = closeButton->GetBestSize().y;
    for(const ButtonIcon& buttonIcon : BUTTON_ICONS)
    {
        wxWindow* button = GetControlBar()->FindWindow(buttonIcon.id);
        if(button != nullptr && button != closeButton)
        {
            button->SetMinSize(wxSize(std::max(button->GetBestSize().x, height), height));
        }
    }
}

void PrintPreviewFrame::_showIcons()
{
    if(GetControlBar() == nullptr)
    {
        return;
    }

    const wxColour colour = ColourUtil::toOpaqueRGB(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT),
                                                    wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
    for(const auto& [id, iconSVG] : BUTTON_ICONS)
    {
        auto* button = dynamic_cast<wxAnyButton*>(GetControlBar()->FindWindow(id));
        if(button != nullptr)
        {
            button->SetBitmap(IconUtil::fromSVG(iconSVG, colour, ICON_SIZE, ICON_SHARE));
        }
    }
}

//----------------------------------------------------------------------------------------------------------------------
