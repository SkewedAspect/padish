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

bool DialogUtil::confirm(wxWindow* parent, const wxString& message, const wxString& details,
                         const wxString& confirmLabel, const wxString& declineLabel)
{
    wxMessageDialog dialog(parent, message, "Padish", wxYES_NO | wxNO_DEFAULT | wxICON_WARNING);
    dialog.SetExtendedMessage(details);
    dialog.SetYesNoLabels(confirmLabel, declineLabel);
    return dialog.ShowModal() == wxID_YES;
}

//----------------------------------------------------------------------------------------------------------------------
