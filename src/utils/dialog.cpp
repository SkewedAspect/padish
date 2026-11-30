//----------------------------------------------------------------------------------------------------------------------
// Dialog Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <wx/msgdlg.h>

// Utils
#include "utils/dialog.h"

//----------------------------------------------------------------------------------------------------------------------

void DialogUtil::showError(wxWindow* parent, const wxString& message, const wxString& details)
{
    wxMessageDialog dialog(parent, message, "Padish", wxOK | wxICON_ERROR);
    dialog.SetExtendedMessage(details);
    dialog.ShowModal();
}

//----------------------------------------------------------------------------------------------------------------------
