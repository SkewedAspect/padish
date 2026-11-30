//----------------------------------------------------------------------------------------------------------------------
// Find Dialog
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <functional>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/dialog.h>
#include <wx/sizer.h>
#include <wx/textctrl.h>

// Models
#include "models/find.h"

//----------------------------------------------------------------------------------------------------------------------

enum class FindAction
{
    NEXT,
    PREVIOUS,
    REPLACE,
    REPLACE_ALL,
};

// Finds and replaces in the window's active tab, staying open while the user edits. Closing it hides it, so it keeps
// its text for the next time.
class FindDialog : public wxDialog
{
public:
    FindDialog(wxWindow* parent, std::function<void(FindAction)> onAction);

    FindOptions getOptions() const;

    // Shows the dialog in front, with or without the Replace field and buttons, and selects the Find text.
    void open(bool showReplace);

private:
    wxTextCtrl* _findText;
    wxTextCtrl* _replaceText;
    wxBoxSizer* _replaceRow;
    wxCheckBox* _matchCase;
    wxCheckBox* _wholeWords;
    wxCheckBox* _regularExpression;
    wxButton* _replaceButton;
    wxButton* _replaceAllButton;
    wxButton* _previousButton;
    wxButton* _nextButton;
    std::function<void(FindAction)> _onAction;

    wxButton* _buildButton(const wxString& label, FindAction action);
    void _updateButtons();
};

//----------------------------------------------------------------------------------------------------------------------
