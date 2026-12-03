//----------------------------------------------------------------------------------------------------------------------
// Editor Printout
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <functional>
#include <vector>
#include <wx/cmndata.h>
#include <wx/gdicmn.h>
#include <wx/print.h>
#include <wx/stc/stc.h>
#include <wx/weakref.h>

// Clients
#include "clients/editorPanel.h"

// Models
#include "models/theme.h"

//----------------------------------------------------------------------------------------------------------------------

// A tab's text on paper, in the theme's colours on white, with the tab's font, tab width and line numbers. Long lines
// wrap. Each page has the tab's name above the text and its number below. The page setup must outlive the printout; the
// tab needn't, but once it closes there's nothing left to print.
class EditorPrintout : public wxPrintout
{
public:
    // Asked as printing starts, once the printer's dialog has closed: whether to print only the tab's selection.
    using PrintsSelection = std::function<bool()>;

    EditorPrintout(EditorPanel& panel, const ThemeModel& theme, const wxPageSetupDialogData& pageSetup,
                   PrintsSelection printsSelection);
    ~EditorPrintout() override;

    EditorPrintout(const EditorPrintout&) = delete;
    EditorPrintout& operator=(const EditorPrintout&) = delete;
    EditorPrintout(EditorPrintout&&) = delete;
    EditorPrintout& operator=(EditorPrintout&&) = delete;

    void OnPreparePrinting() override;
    void GetPageInfo(int* minPage, int* maxPage, int* pageFrom, int* pageTo) override;
    bool HasPage(int page) override;
    bool OnPrintPage(int page) override;

private:
    const wxPageSetupDialogData& _pageSetup;
    PrintsSelection _printsSelection;
    wxString _name;

    // Hidden, and sharing the tab's document, so the text and its styling are the tab's but the colours are the
    // printout's. A child of the tab, so it closes with it.
    wxWeakRef<wxStyledTextCtrl> _view;

    int _selectionStart;
    int _selectionEnd;

    // Where each page's text starts, and where the last one's ends.
    std::vector<int> _pageStarts;
    int _end = 0;

    // In the printer's logical units, once printing is prepared.
    wxRect _textRect;
    wxRect _headerRect;
    wxRect _footerRect;

    void _layOutPage();
};

//----------------------------------------------------------------------------------------------------------------------
