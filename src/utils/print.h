//----------------------------------------------------------------------------------------------------------------------
// Print Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/cmndata.h>
#include <wx/print.h>
#include <wx/string.h>
#include <wx/window.h>

//----------------------------------------------------------------------------------------------------------------------

namespace PrintUtil
{
// The print data the page setup chose, for wxPrinter and wxPrintPreview.
wxPrintDialogData buildPrintDialogData(const wxPageSetupDialogData& pageSetup);

// Prints after the printer's dialog when interactive, as wxPrinter::Print() does. On success the page setup keeps the
// printer and paper chosen. A failure is reported, naming the document, and a cancel isn't.
bool print(wxWindow* parent, wxPrinter& printer, wxPrintout& printout, wxPageSetupDialogData& pageSetup,
           const wxString& name, bool interactive);
}

//----------------------------------------------------------------------------------------------------------------------
