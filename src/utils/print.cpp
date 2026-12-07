//----------------------------------------------------------------------------------------------------------------------
// Print Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <limits>

// Utils
#include "utils/dialog.h"
#include "utils/print.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// After wxPrinter::Print() returns false: whether printing failed, rather than being cancelled. wxWidgets' Mac printer
// returns from a cancelled dialog without setting its last error, so an earlier print's error is still there. A
// printout gets its DC only once the dialog has been accepted.
bool hasFailed([[maybe_unused]] const wxPrintout& printout)
{
    if(wxPrinter::GetLastError() != wxPRINTER_ERROR)
    {
        return false;
    }
#ifdef __WXOSX__
    return printout.GetDC() != nullptr;
#else
    return true;
#endif
}
}

//----------------------------------------------------------------------------------------------------------------------

// wxWidgets shows macOS's print panel with the highest page as the last of a range to print, 9999 when nothing set it,
// which chooses "Range from 1 to 9999" over All Pages. The largest int is what macOS keeps for all pages, so the panel
// chooses All Pages; wxWidgets replaces it with the real page count after the panel closes.
wxPrintDialogData PrintUtil::buildPrintDialogData(const wxPageSetupDialogData& pageSetup)
{
    wxPrintDialogData printDialogData(pageSetup.GetPrintData());
#ifdef __WXOSX__
    printDialogData.SetMaxPage(std::numeric_limits<int>::max());
#endif
    return printDialogData;
}

bool PrintUtil::print(wxWindow* parent, wxPrinter& printer, wxPrintout& printout, wxPageSetupDialogData& pageSetup,
                      const wxString& name, bool interactive)
{
    if(printer.Print(parent, &printout, interactive))
    {
        pageSetup.SetPrintData(printer.GetPrintDialogData().GetPrintData());
        return true;
    }
    if(hasFailed(printout))
    {
        DialogUtil::showError(parent, wxString::Format(L"Couldn’t print “%s”.", name),
                              L"The system couldn’t start printing.");
    }
    return false;
}

//----------------------------------------------------------------------------------------------------------------------
