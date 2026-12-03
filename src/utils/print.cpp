//----------------------------------------------------------------------------------------------------------------------
// Print Utilities
//----------------------------------------------------------------------------------------------------------------------

// Utils
#include "utils/print.h"

//----------------------------------------------------------------------------------------------------------------------

// wxWidgets' Mac printer returns from a cancelled dialog without setting its last error, so an earlier print's error is
// still there. A printout gets its DC only once the dialog has been accepted.
bool PrintUtil::hasFailed([[maybe_unused]] const wxPrintout& printout)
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

//----------------------------------------------------------------------------------------------------------------------
