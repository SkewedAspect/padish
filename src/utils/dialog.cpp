//----------------------------------------------------------------------------------------------------------------------
// Dialog Utilities
//----------------------------------------------------------------------------------------------------------------------

#include <wx/app.h>
#include <wx/msgdlg.h>

// Utils
#include "utils/dialog.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
void showMessage(wxWindow* parent, const wxString& message, const wxString& details, long icon)
{
    wxMessageDialog dialog(parent, message, wxTheApp->GetAppDisplayName(), wxOK | icon);
    dialog.SetExtendedMessage(details);
    dialog.ShowModal();
}
}

//----------------------------------------------------------------------------------------------------------------------

void DialogUtil::showError(wxWindow* parent, const wxString& message, const wxString& details)
{
    showMessage(parent, message, details, wxICON_ERROR);
}

void DialogUtil::showWarning(wxWindow* parent, const wxString& message, const wxString& details)
{
    showMessage(parent, message, details, wxICON_WARNING);
}

bool DialogUtil::confirm(wxWindow* parent, const wxString& message, const wxString& details,
                         const wxString& confirmLabel, const wxString& declineLabel, DefaultAnswer defaultAnswer)
{
    const long defaultStyle = defaultAnswer == DefaultAnswer::DECLINE ? wxNO_DEFAULT : wxYES_DEFAULT;
    wxMessageDialog dialog(parent, message, wxTheApp->GetAppDisplayName(), wxYES_NO | defaultStyle | wxICON_WARNING);
    dialog.SetExtendedMessage(details);
    dialog.SetYesNoLabels(confirmLabel, declineLabel);
    return dialog.ShowModal() == wxID_YES;
}

//----------------------------------------------------------------------------------------------------------------------
