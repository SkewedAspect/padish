//----------------------------------------------------------------------------------------------------------------------
// Dialog Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/string.h>
#include <wx/window.h>

//----------------------------------------------------------------------------------------------------------------------

namespace DialogUtil
{
void showError(wxWindow* parent, const wxString& message, const wxString& details);

// Asks a question whose two buttons say what each answer does. The second is the default, so a first answer that can't
// be undone takes a deliberate choice. True for the first.
bool confirm(wxWindow* parent, const wxString& message, const wxString& details, const wxString& confirmLabel,
             const wxString& declineLabel);
}

//----------------------------------------------------------------------------------------------------------------------
