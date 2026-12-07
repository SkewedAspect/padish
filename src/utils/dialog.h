//----------------------------------------------------------------------------------------------------------------------
// Dialog Utilities
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/string.h>
#include <wx/window.h>

//----------------------------------------------------------------------------------------------------------------------

// Message boxes captioned with the app's display name.
namespace DialogUtil
{
// The answer Return gives.
enum class DefaultAnswer
{
    CONFIRM,
    DECLINE,
};

void showError(wxWindow* parent, const wxString& message, const wxString& details);

// For what the user should know that didn't fail, such as a file another program deleted.
void showWarning(wxWindow* parent, const wxString& message, const wxString& details);

// Asks a question whose two buttons say what each answer does. A first answer that can't be undone has DECLINE as the
// default, so it takes a deliberate choice. True for the first.
bool confirm(wxWindow* parent, const wxString& message, const wxString& details, const wxString& confirmLabel,
             const wxString& declineLabel, DefaultAnswer defaultAnswer);
}

//----------------------------------------------------------------------------------------------------------------------
